# -*- coding: utf-8 -*-
"""ElevenLabs로 배경 음악을 만들어 assets/sounds/music_<이름>.wav에 저장한다.

쓰는 법 (저장소 폴더에서):
    python tools/make_music_elevenlabs.py --list              # 만들 곡 목록
    python tools/make_music_elevenlabs.py                     # 아직 없는 곡만 만든다
    python tools/make_music_elevenlabs.py --only menu         # 고른 곡만 다시 만든다
    python tools/make_music_elevenlabs.py --engine sfx        # 음악 API 대신 효과음 API의 반복 재생(loop)으로 만든다

API 키는 tools/make_sfx_elevenlabs.py와 같이 저장소의 .env(커밋하지 않는다)에서 읽는다.

엔진 두 가지:
    music: POST /v1/music (음악 생성. 유료 요금제에서만 API로 쓸 수 있다)
    sfx:   POST /v1/sound-generation 에 loop=true (최대 30초의 반복 음악. 음악 API를 못 쓸 때의 대안)

결과: 16비트 PCM 모노 22,050Hz WAV. 끝과 처음을 겹쳐 섞어(크로스페이드) 이음매 없이 반복되게 한다.
받은 원본은 assets/sounds/source/에 둔다. 요청문에는 곡의 분위기만 적는다(가수·곡 이름, 프로젝트·사람 이름을 넣지 않는다).
"""
import argparse
import io
import os
import sys

import numpy as np
import requests
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_sfx_elevenlabs import OUT_DIR, SOURCE_DIR, TARGET_RATE, read_key  # noqa: E402

MUSIC_URL = "https://api.elevenlabs.io/v1/music"
SFX_URL = "https://api.elevenlabs.io/v1/sound-generation"
MUSIC_MODEL = "music_v2_5"
TARGET_PEAK = 0.80       # 효과음(0.89)보다 조금 낮게. 실제 크기는 게임의 섞개가 정한다.
CROSSFADE_SECONDS = 1.5  # 끝과 처음을 이만큼 겹쳐 섞는다.

# (이름, 길이(초), 요청문)
TRACKS = [
    ("menu", 40, "Warm playful instrumental theme for a cute animal adventure game menu. Marimba melody, ukulele, soft hand "
                 "percussion and shakers, gentle savanna feeling, medium tempo around 100 bpm, cheerful and cozy, no vocals."),
    ("stage1", 45, "Energetic instrumental chase music for cartoon animals stampeding through a hot red canyon. Driving hand drums "
                   "and marimba riff, acoustic guitar strums, adventurous and urgent but fun, around 132 bpm, no vocals."),
    ("stage2", 45, "Tense instrumental night chase music through a smoldering forest. Low tom drums, kalimba ostinato, dark pulsing "
                   "bass, mysterious and urgent with a playful cartoon edge, around 128 bpm, no vocals."),
    ("stage3", 45, "Hopeful instrumental dawn chase music along a river. Bright marimba and wooden flute melody, flowing hand "
                   "percussion, uplifting and adventurous, around 126 bpm, no vocals."),
    # 둘째 부분(A가 끝나면 B로 넘어갔다가 다시 A로). 같은 편성과 빠르기에 가락만 바꾼다.
    ("stage1_b", 45, "Second section of an energetic instrumental chase theme for cartoon animals in a hot red canyon. Same driving hand "
                     "drums and acoustic guitar at around 132 bpm, now with a bright call-and-response marimba melody and a short "
                     "drum fill, adventurous and fun, no vocals."),
    ("stage2_b", 45, "Second section of a tense instrumental night chase theme in a smoldering forest. Same low tom drums and dark "
                     "pulsing bass at around 128 bpm, now with a higher kalimba melody and soft shaker build, mysterious, no vocals."),
    ("stage3_b", 45, "Second section of a hopeful instrumental dawn chase theme along a river. Same flowing hand percussion at around "
                     "126 bpm, now with a soaring wooden flute melody answered by marimba, uplifting, no vocals."),
    ("menu_b", 40, "Second section of a warm playful instrumental menu theme for a cute animal adventure game. Same ukulele and soft "
                   "hand percussion at around 100 bpm, now with a gentle whistled melody and marimba harmony, cozy, no vocals."),
    # 셋째·넷째 부분(A → B → C → D → A …로 이어 한 바퀴가 약 100초가 되게 한다).
    ("stage1_c", 45, "Bridge section of an energetic instrumental canyon chase theme. Hand drums drop to a lighter groove at around 132 bpm, "
                     "plucked acoustic guitar riff and soft marimba echoes, building tension, adventurous, no vocals."),
    ("stage1_d", 45, "Climax section of an energetic instrumental canyon chase theme. Full driving hand drums and stomps at around 132 bpm, "
                     "bold marimba and guitar melody in unison, triumphant and fast, no vocals."),
    ("stage2_c", 45, "Bridge section of a tense instrumental night chase theme in a smoldering forest. Sparse low toms and soft shaker at "
                     "around 128 bpm, eerie kalimba arpeggio and deep bass drone, suspenseful, no vocals."),
    ("stage2_d", 45, "Climax section of a tense instrumental night chase theme in a smoldering forest. Pounding tom drums and pulsing bass at "
                     "around 128 bpm, urgent kalimba melody with a dramatic rise, no vocals."),
    ("stage3_c", 45, "Bridge section of a hopeful instrumental dawn chase theme along a river. Light flowing hand percussion at around 126 bpm, "
                     "gentle marimba arpeggio and airy flute notes, calm before the finale, no vocals."),
    ("stage3_d", 45, "Climax section of a hopeful instrumental dawn chase theme along a river. Bright full percussion at around 126 bpm, "
                     "soaring wooden flute and marimba melody, joyful and victorious, no vocals."),
    # 기록 모드(끝없이 달리는 판): 부분이 갈수록 빨라지는 느낌으로.
    ("record", 45, "Fast instrumental endless runner music for cartoon animals racing through a canyon. Tight driving hand drums and "
                   "claps at around 140 bpm, catchy marimba hook, energetic and fun, no vocals."),
    ("record_b", 45, "Second section of a fast instrumental endless runner theme. Same tight hand drums and claps at around 140 bpm, "
                     "now with a bouncing bass line and answering xylophone melody, playful, no vocals."),
    ("record_c", 45, "Third section of a fast instrumental endless runner theme. Drums at around 140 bpm with rolling toms, staccato "
                     "guitar riff and rising marimba runs, building excitement, no vocals."),
    ("record_d", 45, "Final section of a fast instrumental endless runner theme. Full intense drums and stomps at around 140 bpm, "
                     "bold marimba and whistle melody, exhilarating peak, no vocals."),
]


def request_music(key, text, seconds):
    body = {"prompt": text, "music_length_ms": int(seconds * 1000), "model_id": MUSIC_MODEL, "force_instrumental": True}
    response = requests.post(MUSIC_URL, params={"output_format": "mp3_44100_128"}, json=body,
                             headers={"xi-api-key": key}, timeout=600)
    if response.status_code != 200:
        return None, "HTTP %d: %s" % (response.status_code, response.text[:400])
    return response.content, "mp3"


def request_loop(key, text, seconds):
    body = {"text": text + " Seamless loop.", "duration_seconds": min(float(seconds), 30.0), "prompt_influence": 0.5, "loop": True}
    response = requests.post(SFX_URL, params={"output_format": "wav_22050"}, json=body,
                             headers={"xi-api-key": key}, timeout=600)
    if response.status_code != 200:
        return None, "HTTP %d: %s" % (response.status_code, response.text[:400])
    return response.content, "wav"


def to_loop_wav(raw, already_loops):
    """모노 22,050Hz로 바꾸고, 반복용으로 끝과 처음을 겹쳐 섞은 뒤 크기를 맞춘다."""
    data, rate = sf.read(io.BytesIO(raw), dtype="float32", always_2d=True)
    mono = data.mean(axis=1)
    if rate != TARGET_RATE:
        count = int(round(len(mono) * TARGET_RATE / float(rate)))
        mono = np.interp(np.linspace(0.0, len(mono) - 1.0, count), np.arange(len(mono)), mono).astype("float32")
    peak = float(np.max(np.abs(mono))) if len(mono) else 0.0
    if peak <= 1e-5:
        return None
    if not already_loops:
        loud = np.where(np.abs(mono) > peak * 0.02)[0]
        mono = mono[int(loud[0]):int(loud[-1]) + 1]            # 앞뒤 무음을 잘라 낸다.
    # 반복용으로 받은 소리도 이음매에서 딱 소리가 날 수 있어 아주 짧게(0.04초) 겹쳐 섞는다.
    fade = int((0.04 if already_loops else CROSSFADE_SECONDS) * TARGET_RATE)
    fade = min(fade, len(mono) // 4)
    if fade > 0:                                               # 끝 fade 구간을 처음 fade 구간에 겹쳐 섞고, 끝은 잘라 낸다.
        t = np.linspace(0.0, 1.0, fade, dtype="float32")
        head = mono[:fade] * np.sin(t * np.pi / 2.0) + mono[-fade:] * np.cos(t * np.pi / 2.0)  # 세기가 일정한 섞기.
        mono = np.concatenate([head, mono[fade:-fade]])
    return (mono * (TARGET_PEAK / float(np.max(np.abs(mono))))).astype("float32")


def main():
    parser = argparse.ArgumentParser(description="ElevenLabs로 배경 음악을 만든다.")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--only", nargs="*", default=[])
    parser.add_argument("--engine", choices=["music", "sfx"], default="music")
    parser.add_argument("--reprocess", action="store_true", help="새로 받지 않고 source/의 원본을 다시 손본다")
    parser.add_argument("--seconds", type=float, default=0.0, help="곡 길이를 이 값으로 바꾼다(sfx 엔진은 최대 30초)")
    args = parser.parse_args()

    names = [t[0] for t in TRACKS]
    unknown = [n for n in args.only if n not in names]
    if unknown:
        print("모르는 이름:", ", ".join(unknown))
        return 2
    todo = [t for t in TRACKS if (not args.only or t[0] in args.only)
            and (args.force or args.only or not os.path.isfile(os.path.join(OUT_DIR, "music_" + t[0] + ".wav")))]
    print("만들 곡 %d개, 합계 %d초 (엔진: %s)" % (len(todo), sum(t[1] for t in todo), args.engine))
    if args.list:
        for name, seconds, text in todo:
            print("  %-8s %3d초  %s" % (name, seconds, text))
        return 0
    key, where = read_key()
    if not key:
        print("API 키가 없다. 저장소 폴더의 .env에 ELEVENLABS_API_KEY=... 를 적는다.")
        return 2
    print("API 키: %s에서 읽음(끝 네 글자 …%s)" % (where, key[-4:]))

    os.makedirs(SOURCE_DIR, exist_ok=True)
    failed = 0
    for name, seconds, text in todo:
        seconds = args.seconds if args.seconds > 0.0 else seconds
        if args.reprocess:
            kind = "mp3" if args.engine == "music" else "wav"
            source = os.path.join(SOURCE_DIR, "music_%s.%s" % (name, kind))
            raw = open(source, "rb").read() if os.path.isfile(source) else None
            if raw is None:
                kind = "원본이 없다"
        else:
            raw, kind = (request_music if args.engine == "music" else request_loop)(key, text, seconds)
        if raw is None:
            print("  실패 %s: %s" % (name, kind))
            failed += 1
            continue
        if not args.reprocess:
            with open(os.path.join(SOURCE_DIR, "music_%s.%s" % (name, kind)), "wb") as file:
                file.write(raw)
        mono = to_loop_wav(raw, args.engine == "sfx")
        if mono is None:
            print("  실패 %s: 받은 소리가 무음이다" % name)
            failed += 1
            continue
        sf.write(os.path.join(OUT_DIR, "music_" + name + ".wav"), mono, TARGET_RATE, subtype="PCM_16")
        print("  %-8s %.1f초" % (name, len(mono) / float(TARGET_RATE)))
    print("끝. 실패 %d개" % failed)
    return failed


if __name__ == "__main__":
    sys.exit(main())
