# -*- coding: utf-8 -*-
"""STAMPEDE 플레이 영상 만들기(V8).

게임의 영상 캡처 모드(Stampede.exe --capture)로 구간을 차례로 찍고, 정한 시간 창만 잘라 이어 붙인 뒤(구간 사이는 0.25초씩
어둡게 했다가 넘기고 소리는 0.2초씩 줄였다 키운다), 제목 카드와 끝 카드를 붙여 자막 없는 본편을 만든다. 자막은 따로 입힌다.

    python tools/make_demo_video.py             # 전부: capture → assemble → subs → review → 임시 파일 지우기
    python tools/make_demo_video.py capture     # 구간 찍기만(build/video/work/)
    python tools/make_demo_video.py assemble    # 찍은 구간으로 자막 없는 본편(build/video/STAMPEDE_demo_nosub.mp4)
    python tools/make_demo_video.py subs        # 자막만 다시 입히기(docs/video/subtitles.srt → build/video/STAMPEDE_demo.mp4, 1~2분)
    python tools/make_demo_video.py review      # 검토용 자료(docs/video/subtitle_review_sheet.md, docs/video/frames/NN.jpg)
    python tools/make_demo_video.py check       # 최종 파일의 길이·해상도·프레임률·소리 트랙, 10초마다 한 장(build/video/check/)
    python tools/make_demo_video.py clean       # 임시 파일(build/video/work/) 지우기

필요한 것: bin/Release/Stampede.exe(빌드), Python 패키지 imageio-ffmpeg(ffmpeg 실행 파일, libx264·aac·libass 포함), Pillow, numpy.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import wave

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, "bin", "Release", "Stampede.exe")
OUT = os.path.join(ROOT, "build", "video")
WORK = os.path.join(OUT, "work")
NOSUB = os.path.join(OUT, "STAMPEDE_demo_nosub.mp4")
FINAL = os.path.join(OUT, "STAMPEDE_demo.mp4")
SRT = os.path.join(ROOT, "docs", "video", "subtitles.srt")
REVIEW = os.path.join(ROOT, "docs", "video", "subtitle_review_sheet.md")
FRAMES = os.path.join(ROOT, "docs", "video", "frames")
FONT = os.path.join(ROOT, "assets", "fonts", "Jua-Regular.ttf")

FPS = 30
RATE = 22050                 # 게임 섞개의 표본율.
SAMPLES_PER_FRAME = RATE // FPS  # 735
WIDTH, HEIGHT = 1280, 720
VIDEO_FADE = 0.25            # 구간 앞뒤를 어둡게 하는 시간(초).
AUDIO_FADE = 0.2             # 구간 앞뒤에서 소리를 줄였다 키우는 시간(초).
GAME_MUSIC_SCALE = 0.22 * 0.8  # 게임 안 음악 크기(MUSIC_GAIN × MASTER). 카드의 음악을 게임과 같은 크기로.

# 찍을 실행(이름: 옵션, 끝 시각). 모두 --capture로 찍는다(고정 dt, 소리는 섞개가 직접 WAV로).
RUNS = {
    "title": (["--screen", "title-some", "--autoplay", "--stage", "1"], 10.5),
    "tut": (["--autoplay", "--stage", "t"], 19.0),
    "s1": (["--autoplay", "--stage", "1", "--path", "hard"], 88.0),
    "s2": (["--autoplay", "--stage", "2", "--path", "C"], 31.0),  # C: 첫 갈림길 가운데로 가서 바위에 부딪힌다.
    "failfork": (["--screen", "fail-fork", "--stage", "2"], 5.0),
    "s3": (["--autoplay", "--stage", "3", "--path", "hard"], 17.0),
    "unlock": (["--screen", "result-rabbit-unlock"], 6.5),
    "rabbit": (["--autoplay", "--stage", "t", "--character", "rabbit"], 15.0),
    "rec": (["--autoplay", "--record", "7", "--tricks"], 104.0),
    "rectrick": (["--screen", "record-trick"], 5.5),
    "recres": (["--screen", "record-result"], 6.0),
    "pause": (["--screen", "pause-volume-demo", "--stage", "1"], 8.0),
    "titleall": (["--screen", "title-all"], 7.5),
}

# 영상 순서: (실행 이름 또는 카드, 시작 초, 끝 초, 자막 자리, 보여 주는 기능). 자막 자리 top은 화면 아래에 메뉴·인물이 있는 구간(타이틀·선택).
SEGMENTS = [
    ("card:title", 0.0, 3.0, "bottom", "제목 카드: 게임 이름, 과목, 팀원"),
    ("title", 0.0, 10.1, "top", "타이틀(아기 넷 구함) → 스테이지 선택(스테이지 카드 → 캐릭터 판)"),
    ("tut", 4.6, 18.6, "bottom", "훈련장: 토끼 안내자, 안내 종이, 좌우 이동, 갈아타기"),
    ("s1", 0.0, 43.0, "bottom", "스테이지 1: 카운트다운 → 통나무·갈아타기·도약·돌진 → 갈림길 → 험한 길·아기 구조"),
    ("s2", 5.5, 14.5, "bottom", "스테이지 2(밤): 불길 안내, 코끼리 물 뿌리기"),
    ("s2", 21.0, 30.5, "bottom", "갈림길 가운데 바위에 부딪혀 체력이 줄고 복귀"),
    ("failfork", 0.3, 4.8, "bottom", "실패 화면의 토끼 한마디"),
    ("s3", 6.5, 16.5, "bottom", "스테이지 3(새벽): 하마로 강 건너기"),
    ("s1", 81.3, 87.3, "bottom", "결과 화면: 구한 아기 얼굴"),
    ("unlock", 0.3, 6.3, "bottom", "아홉 마리를 다 구해 토끼가 열림"),
    ("rabbit", 4.6, 14.6, "bottom", "토끼로 플레이, 안내자는 원숭이"),
    ("rec", 4.5, 18.5, "bottom", "기록 모드: 점수 판, 묘기 안내"),
    ("rec", 26.5, 31.0, "bottom", "봇의 덤블링(Q)"),
    ("rectrick", 0.3, 5.3, "bottom", "춤(E)과 점수"),
    ("rec", 97.5, 103.5, "bottom", "새 바퀴"),
    ("recres", 0.3, 5.8, "bottom", "기록 결과"),
    ("pause", 0.0, 7.6, "bottom", "일시정지 메뉴와 소리 크기"),
    ("titleall", 0.3, 7.3, "top", "아홉 마리를 다 구한 타이틀"),
    ("card:end", 0.0, 4.0, "bottom", "끝 카드: 학번과 이름"),
]

TITLE_LINES = ["STAMPEDE", "협곡 탈출", "2026-2 컴퓨터그래픽스 최종 프로젝트", "2023180031 장수현     2023184005 김동형"]
END_LINES = ["STAMPEDE", "2023180031 장수현", "2023184005 김동형", "감사합니다"]


def ffmpeg_exe():
    import imageio_ffmpeg
    return imageio_ffmpeg.get_ffmpeg_exe()


def run(cmd, **kw):
    result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", **kw)
    if result.returncode != 0:
        print(result.stdout[-2000:])
        print(result.stderr[-2000:])
        raise SystemExit("실패: " + " ".join(cmd[:4]) + " …")
    return result


# ── 1. 찍기 ──
def capture():
    os.makedirs(WORK, exist_ok=True)
    env = dict(os.environ, STAMPEDE_FFMPEG=ffmpeg_exe())
    for name, (args, exit_after) in RUNS.items():
        base = os.path.join(WORK, name)
        cmd = [EXE] + args + ["--capture", base, str(FPS), "--exit-after", str(exit_after)]
        result = run(cmd, env=env, cwd=ROOT)
        with open(base + ".log", "w", encoding="utf-8") as f:
            f.write(result.stdout)
        lines = [l for l in result.stdout.splitlines() if l.startswith(("fork", "lap", "result", "CAPTURE"))]
        print(f"[찍기] {name}: " + " | ".join(lines))


# ── 2. 이어 붙이기 ──
def read_wav(path):
    with wave.open(path, "rb") as w:
        assert w.getframerate() == RATE and w.getsampwidth() == 2 and w.getnchannels() == 1, path
        return np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0


def write_wav(path, samples):
    data = np.clip(np.round(samples * 32767.0), -32768, 32767).astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def fade_audio(samples):
    n = min(int(AUDIO_FADE * RATE), len(samples) // 2)
    ramp = np.linspace(0.0, 1.0, n, dtype=np.float32)
    samples = samples.copy()
    samples[:n] *= ramp
    samples[len(samples) - n:] *= ramp[::-1]
    return samples


def font(size):
    return ImageFont.truetype(FONT, size)


def card_background():
    """타이틀 구간의 한 장면을 흐리게·어둡게 해 카드 바탕으로 쓴다(없으면 짙은 나무색)."""
    path = os.path.join(WORK, "card_bg.png")
    source = os.path.join(WORK, "title.mp4")
    if os.path.exists(source):
        run([ffmpeg_exe(), "-loglevel", "error", "-y", "-ss", "2.5", "-i", source, "-frames:v", "1", path])
        image = Image.open(path).convert("RGB").filter(ImageFilter.GaussianBlur(9))
        return Image.blend(image, Image.new("RGB", image.size, (24, 14, 8)), 0.55)
    return Image.new("RGB", (WIDTH, HEIGHT), (40, 24, 14))


def draw_centered(draw, y, text, size, fill, stroke=3):
    f = font(size)
    width = draw.textlength(text, font=f)
    draw.text(((WIDTH - width) / 2, y), text, font=f, fill=fill, stroke_width=stroke, stroke_fill=(20, 12, 6))


def make_card(kind, path):
    image = card_background().resize((WIDTH, HEIGHT))
    draw = ImageDraw.Draw(image)
    if kind == "title":
        draw_centered(draw, 170, TITLE_LINES[0], 120, (255, 190, 90), 5)
        draw_centered(draw, 310, TITLE_LINES[1], 54, (255, 240, 220))
        draw_centered(draw, 440, TITLE_LINES[2], 40, (255, 240, 220))
        draw_centered(draw, 500, TITLE_LINES[3], 36, (230, 215, 195))
    else:
        draw_centered(draw, 150, END_LINES[0], 110, (255, 190, 90), 5)
        draw_centered(draw, 310, END_LINES[1], 40, (255, 240, 220))   # 학번과 이름
        draw_centered(draw, 368, END_LINES[2], 40, (255, 240, 220))
        draw_centered(draw, 480, END_LINES[3], 48, (255, 240, 220))
    image.save(path)


def card_audio(kind, seconds):
    """제목 카드: 메뉴 곡 앞부분이 0.6초에 걸쳐 커진다. 끝 카드: 메뉴 곡이 끝까지 천천히 줄어든다(게임 안과 같은 크기)."""
    music = read_wav(os.path.join(ROOT, "assets", "sounds", "music_menu.wav")) * GAME_MUSIC_SCALE
    count = int(round(seconds * FPS)) * SAMPLES_PER_FRAME
    start = 0 if kind == "title" else 8 * RATE
    clip = music[start:start + count].copy()
    if kind == "title":
        n = int(0.6 * RATE)
        clip[:n] *= np.linspace(0.0, 1.0, n, dtype=np.float32)
        return fade_audio(clip)
    clip *= np.linspace(1.0, 0.0, len(clip), dtype=np.float32) ** 1.5
    n = int(AUDIO_FADE * RATE)
    clip[:n] *= np.linspace(0.0, 1.0, n, dtype=np.float32)
    return clip


def encode_clip(index, name, start, end):
    """시간 창 하나를 잘라 앞뒤를 어둡게 한 화면 조각(소리 없음, 같은 설정이라 나중에 그대로 이어 붙인다)."""
    path = os.path.join(WORK, f"clip{index:02d}.mp4")
    frames = int(round((end - start) * FPS))
    duration = frames / FPS
    fades = f"fade=t=in:st=0:d={VIDEO_FADE},fade=t=out:st={duration - VIDEO_FADE:.4f}:d={VIDEO_FADE}"
    if name.startswith("card:"):
        png = os.path.join(WORK, f"card_{name[5:]}.png")
        make_card(name[5:], png)
        cmd = [ffmpeg_exe(), "-loglevel", "error", "-y", "-loop", "1", "-framerate", str(FPS), "-i", png, "-frames:v", str(frames),
               "-vf", fades + ",format=yuv420p"]
    else:
        first = int(round(start * FPS))
        cmd = [ffmpeg_exe(), "-loglevel", "error", "-y", "-i", os.path.join(WORK, name + ".mp4"),
               "-vf", f"trim=start_frame={first}:end_frame={first + frames},setpts=PTS-STARTPTS,{fades}", "-an"]
    cmd += ["-r", str(FPS), "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-pix_fmt", "yuv420p", path]
    run(cmd)
    if name.startswith("card:"):
        audio = card_audio(name[5:], duration)
    else:
        first = int(round(start * FPS)) * SAMPLES_PER_FRAME
        audio = read_wav(os.path.join(WORK, name + ".wav"))[first:first + frames * SAMPLES_PER_FRAME]
        if len(audio) < frames * SAMPLES_PER_FRAME:
            raise SystemExit(f"{name}: 소리가 {start}~{end}초 창보다 짧다(찍은 길이를 늘린다)")
        audio = fade_audio(audio)
    return path, frames, audio


def assemble():
    clips, sounds, timeline, t = [], [], [], 0.0
    for index, (name, start, end, place, note) in enumerate(SEGMENTS):
        path, frames, audio = encode_clip(index, name, start, end)
        clips.append(path)
        sounds.append(audio)
        timeline.append({"index": index, "name": name, "from": start, "to": end, "start": round(t, 3),
                         "end": round(t + frames / FPS, 3), "place": place, "note": note})
        t += frames / FPS
        print(f"[잇기] {index:02d} {name:9s} {start:6.1f}~{end:6.1f}초 → 영상 {timeline[-1]['start']:7.2f}~{timeline[-1]['end']:7.2f}초")
    with open(os.path.join(OUT, "timeline.json"), "w", encoding="utf-8") as f:
        json.dump(timeline, f, ensure_ascii=False, indent=1)
    write_events(timeline)

    audio = np.concatenate(sounds)
    peak = float(np.max(np.abs(audio)))
    print(f"[소리] 길이 {len(audio) / RATE:.2f}초, 최대 진폭 {peak:.3f}" + ("  넘침!" if peak >= 1.0 else " (1.0 미만)"))
    if peak >= 1.0:
        raise SystemExit("소리가 1.0을 넘는다")
    report_silence(audio)
    wav = os.path.join(WORK, "audio.wav")
    write_wav(wav, audio)

    listing = os.path.join(WORK, "clips.txt")
    with open(listing, "w", encoding="utf-8") as f:
        for path in clips:
            f.write(f"file '{os.path.basename(path)}'\n")
    joined = os.path.join(WORK, "video.mp4")
    run([ffmpeg_exe(), "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", listing, "-c", "copy", joined], cwd=WORK)
    run([ffmpeg_exe(), "-loglevel", "error", "-y", "-i", joined, "-i", wav, "-map", "0:v", "-map", "1:a", "-c:v", "copy",
         "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-ac", "2", "-shortest", "-movflags", "+faststart", NOSUB])
    print(f"[잇기] {NOSUB} ({os.path.getsize(NOSUB) / 1e6:.1f}MB, {t:.2f}초)")


def write_events(timeline):
    """찍을 때 게임이 출력한 사건 시각(event/fork/lap)을 영상 시각으로 옮겨 build/video/events.txt에 쓴다(자막 시각 맞추기용)."""
    rows = []
    for segment in timeline:
        if segment["name"].startswith("card:"):
            continue
        log = os.path.join(WORK, segment["name"] + ".log")
        if not os.path.exists(log):
            continue
        for line in open(log, encoding="utf-8"):
            match = re.match(r"(event (\S+)|fork \d+ turn -?\d+|lap \d+) at ([0-9.]+)s", line)
            if not match:
                continue
            local = float(match.group(3))
            if segment["from"] <= local < segment["to"]:
                rows.append(f"{segment['start'] + local - segment['from']:7.2f}  {segment['name']:9s} {match.group(1)}")
    with open(os.path.join(OUT, "events.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(rows) + "\n")


def report_silence(audio):
    """1초마다 RMS를 재서 거의 소리가 없는 구간(-50dBFS 아래)을 알린다(일시정지의 '끔' 단계 등은 일부러 조용하다)."""
    quiet = []
    for second in range(int(len(audio) / RATE)):
        block = audio[second * RATE:(second + 1) * RATE]
        rms = float(np.sqrt(np.mean(block ** 2)))
        if rms < 10 ** (-50 / 20):
            quiet.append(second)
    print("[소리] 거의 무음인 초: " + (", ".join(map(str, quiet)) if quiet else "없음"))


# ── 3. 자막 ──
def parse_time(text):
    h, m, rest = text.split(":")
    s, ms = rest.split(",")
    return int(h) * 3600 + int(m) * 60 + int(s) + int(ms) / 1000.0


def read_srt():
    with open(SRT, encoding="utf-8-sig") as f:
        blocks = re.split(r"\n\s*\n", f.read().strip())
    items = []
    for block in blocks:
        lines = block.strip().splitlines()
        start, end = [parse_time(x.strip()) for x in lines[1].split("-->")]
        items.append({"number": int(lines[0]), "start": start, "end": end, "lines": lines[2:]})
    return items


def check_srt(items):
    """규칙: 한 줄 22자 안쪽, 한두 줄, 2초 이상, 겹치지 않음, 영상 길이 안."""
    problems = []
    with open(os.path.join(OUT, "timeline.json"), encoding="utf-8") as f:
        length = json.load(f)[-1]["end"]
    for i, item in enumerate(items):
        if not 1 <= len(item["lines"]) <= 2:
            problems.append(f"{item['number']}: 줄 수 {len(item['lines'])}")
        for line in item["lines"]:
            if len(line) > 22:
                problems.append(f"{item['number']}: {len(line)}자 '{line}'")
        if item["end"] - item["start"] < 2.0:
            problems.append(f"{item['number']}: {item['end'] - item['start']:.2f}초")
        if i > 0 and item["start"] < items[i - 1]["end"]:
            problems.append(f"{item['number']}: 앞 자막과 겹침")
        if item["end"] > length:
            problems.append(f"{item['number']}: 영상 끝({length:.2f}초)을 넘음")
    return problems


def ass_time(seconds):
    cs = int(round(seconds * 100))
    return f"{cs // 360000}:{cs // 6000 % 60:02d}:{cs // 100 % 60:02d}.{cs % 100:02d}"


def place_at(timeline, seconds):
    for segment in timeline:
        if segment["start"] <= seconds < segment["end"]:
            return segment["place"]
    return "bottom"


def subs():
    items = read_srt()
    problems = check_srt(items)
    for p in problems:
        print("[자막] 규칙 위반 " + p)
    if problems:
        raise SystemExit("자막 규칙 위반")
    with open(os.path.join(OUT, "timeline.json"), encoding="utf-8") as f:
        timeline = json.load(f)
    # 흰 글자, 짙은 테두리 3px + 그림자 1px, 아래 가운데(MarginV 30). 위쪽 자리는 {\an8}로 위 가운데(MarginV 30).
    header = """[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
WrapStyle: 2
ScaledBorderAndShadow: yes

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Default,Jua,36,&H00FFFFFF,&H00FFFFFF,&H00181410,&H80000000,0,0,0,0,100,100,0,0,1,3.2,1.2,2,40,40,30,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
    events = []
    for item in items:
        # 위쪽 자리(타이틀·선택): 왼쪽 위의 제목 판·토끼 말풍선을 비키도록 x 520 ~ 1250 사이의 가운데에 둔다.
        top = place_at(timeline, (item["start"] + item["end"]) / 2) == "top"
        tag, margins = ("{\\an8}", "520,30,26") if top else ("", "0,0,0")
        events.append(f"Dialogue: 0,{ass_time(item['start'])},{ass_time(item['end'])},Default,,{margins},,{tag}" + "\\N".join(item["lines"]))
    ass = os.path.join(OUT, "subtitles.ass")
    with open(ass, "w", encoding="utf-8") as f:
        f.write(header + "\n".join(events) + "\n")
    # 경로에 드라이브 콜론이 들어가지 않게 저장소 폴더에서 상대 경로로 부른다.
    run([ffmpeg_exe(), "-loglevel", "error", "-y", "-i", os.path.relpath(NOSUB, ROOT),
         "-vf", "ass=build/video/subtitles.ass:fontsdir=assets/fonts", "-c:v", "libx264", "-preset", "medium", "-crf", "18",
         "-pix_fmt", "yuv420p", "-c:a", "copy", "-movflags", "+faststart", os.path.relpath(FINAL, ROOT)], cwd=ROOT)
    print(f"[자막] {len(items)}개 → {FINAL} ({os.path.getsize(FINAL) / 1e6:.1f}MB)")


# ── 4. 검토용 자료 ──
def stamp(seconds):
    return f"{int(seconds // 60)}:{seconds % 60:05.2f}"


def review():
    items = read_srt()
    os.makedirs(FRAMES, exist_ok=True)
    for old in os.listdir(FRAMES):
        os.remove(os.path.join(FRAMES, old))
    with open(os.path.join(OUT, "timeline.json"), encoding="utf-8") as f:
        timeline = json.load(f)
    rows = []
    for item in items:
        middle = (item["start"] + item["end"]) / 2
        name = f"{item['number']:02d}.jpg"
        run([ffmpeg_exe(), "-loglevel", "error", "-y", "-ss", f"{middle:.3f}", "-i", FINAL, "-frames:v", "1", "-vf", "scale=640:-1",
             "-q:v", "5", os.path.join(FRAMES, name)])
        segment = next((s for s in timeline if s["start"] <= middle < s["end"]), None)
        where = segment["name"] if segment else ""
        text = "<br>".join(item["lines"])
        rows.append(f"| {item['number']} | {stamp(item['start'])} ~ {stamp(item['end'])} | {where} | {text} | ![{item['number']}](frames/{name}) |")
    total = timeline[-1]["end"]
    parts = "\n".join(f"| {stamp(seg['start'])} ~ {stamp(seg['end'])} | {seg['name']} ({seg['from']:.1f}~{seg['to']:.1f}초) | {seg['note']} |"
                      for seg in timeline)
    body = f"""# 플레이 영상 자막 검토표

- 영상: `build/video/STAMPEDE_demo.mp4`(저장소에 넣지 않는다), 길이 {stamp(total)}, 1280×720, 30fps
- 자막 원본: `docs/video/subtitles.srt`(UTF-8). 그림은 자막이 떠 있는 시간의 가운데 장면(자막이 입혀진 화면)이다.
- 고칠 문장을 번호와 함께 알려 주면 SRT만 고쳐 `python tools/make_demo_video.py subs`로 다시 입힌다.
- 규칙: 평서형 존댓말, 한 줄 22자 안쪽, 한두 줄, 화면에 2초 이상. 게임 속 낱말(갈아타기, 능력, 갈림길, 험한 길, 아기 동물, 기록 모드, 묘기)을 그대로 쓴다.
- 구간 이름: title 타이틀·선택, tut 훈련장, s1·s2·s3 스테이지, failfork 실패 화면, unlock 토끼 열림, rabbit 토끼 플레이, rec 기록 모드, rectrick 춤, recres 기록 결과, pause 일시정지, titleall 다 구한 타이틀, card 제목·끝 카드

## 구간

| 영상 시각 | 찍은 실행(그 실행의 시각) | 보여 주는 기능 |
|---|---|---|
""" + parts + """

## 자막

| 번호 | 시각 | 구간 | 자막 | 화면 |
|---|---|---|---|---|
""" + "\n".join(rows) + "\n"
    with open(REVIEW, "w", encoding="utf-8") as f:
        f.write(body)
    size = sum(os.path.getsize(os.path.join(FRAMES, n)) for n in os.listdir(FRAMES))
    print(f"[검토] {REVIEW}, 그림 {len(items)}장 {size / 1e6:.2f}MB")


# ── 5. 확인 ──
def check():
    # ffmpeg -i만 주면 출력 파일이 없다는 오류로 끝나지만 머리 정보(길이·스트림)는 stderr에 나온다.
    probe = subprocess.run([ffmpeg_exe(), "-hide_banner", "-i", FINAL], capture_output=True, text=True, encoding="utf-8", errors="replace")
    for line in probe.stderr.splitlines():
        if "Duration" in line or "Stream" in line:
            print("[확인] " + line.strip())
    folder = os.path.join(OUT, "check")
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    run([ffmpeg_exe(), "-loglevel", "error", "-y", "-i", FINAL, "-vf", "fps=1/10", "-q:v", "4", os.path.join(folder, "t%03d.jpg")])
    print(f"[확인] 10초마다 한 장: {folder} ({len(os.listdir(folder))}장)")


def clean():
    shutil.rmtree(WORK, ignore_errors=True)
    print(f"[정리] {WORK} 지움")


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    step = sys.argv[1] if len(sys.argv) > 1 else "all"
    os.makedirs(OUT, exist_ok=True)
    steps = {"capture": capture, "assemble": assemble, "subs": subs, "review": review, "check": check, "clean": clean}
    if step == "all":
        for name in ["capture", "assemble", "subs", "review", "check", "clean"]:
            steps[name]()
    elif step in steps:
        steps[step]()
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
