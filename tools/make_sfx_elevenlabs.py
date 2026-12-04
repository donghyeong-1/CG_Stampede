# -*- coding: utf-8 -*-
"""ElevenLabs 효과음 생성 API로 게임 효과음을 만들어 assets/sounds/<이름>.wav에 저장한다.

쓰는 법 (저장소 폴더에서):
    python tools/make_sfx_elevenlabs.py --list            # 만들 소리 목록과 예상 크레딧만 출력
    python tools/make_sfx_elevenlabs.py --check           # 키가 통하는지, 남은 한도 확인(소리는 만들지 않는다)
    python tools/make_sfx_elevenlabs.py                   # 아직 없는 소리만 만든다
    python tools/make_sfx_elevenlabs.py --only hoof_1 fork  # 고른 소리만 다시 만든다
    python tools/make_sfx_elevenlabs.py --force           # 전부 다시 만든다

API 키: 저장소 폴더의 .env 파일(커밋하지 않는다. .gitignore에 있다)에
    ELEVENLABS_API_KEY=...
한 줄을 적는다. .env가 없으면 환경 변수 ELEVENLABS_API_KEY를 쓴다.

결과: 16비트 PCM 모노 22,050Hz WAV. 앞뒤의 무음을 잘라 내고 최대 진폭을 맞춘다.
받은 원본은 assets/sounds/source/에 둔다(다시 손볼 때 쓴다).
요청문에는 소리의 모양만 적는다(프로젝트나 사람 이름을 넣지 않는다).
"""
import argparse
import io
import os
import sys

import numpy as np
import requests
import soundfile as sf

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "assets", "sounds")
SOURCE_DIR = os.path.join(OUT_DIR, "source")
API_URL = "https://api.elevenlabs.io/v1/sound-generation"
SUBSCRIPTION_URL = "https://api.elevenlabs.io/v1/user/subscription"
MODEL_ID = "eleven_text_to_sound_v2"
OUTPUT_FORMAT = "wav_22050"   # 받는 형식(실패하면 mp3로 다시 받는다).
TARGET_RATE = 22050           # 게임의 섞개가 쓰는 표본율.
TARGET_PEAK = 0.89            # 최대 진폭(약 -1dB). 소리마다 크기 균형은 게임 쪽 표에서 잡는다.
CREDITS_PER_SECOND = 40       # 길이를 정해 요청할 때의 비용(문서 기준).

# (이름, 길이(초), 요청문, 반복 여부). 길이는 API의 최소 0.5초 이상.
SOUNDS = [
    # 이미 있던 소리(코드 합성)를 대신할 것.
    ("start", 0.8, "Cheerful short two-note wooden xylophone start jingle, bright, cartoon game", False),
    ("jump", 0.5, "Cartoon jump whoosh, quick upward swish, light and bouncy, no voice", False),
    ("land", 0.5, "Soft thump of a small animal landing on a furry back, short low thud, cartoon", False),
    ("leap", 0.8, "Springy cartoon leap boing with airy whoosh, gazelle jumping over a gap", False),
    ("charge", 0.9, "Heavy bison charge, deep rumbling hoof burst and snort, short and powerful, cartoon", False),
    ("rock_break", 1.0, "Large rock smashing and crumbling into pieces, heavy crunchy impact, stylized game sound", False),
    ("log_break", 0.7, "Wooden log cracking and splintering apart, dry crunchy snap, stylized game sound", False),
    ("hurt", 0.6, "Cartoon bonk hit with a short descending slide whistle, comical ouch impact, no voice", False),
    ("clear", 1.6, "Happy victory jingle on marimba and bells, four rising notes, cute cartoon game win", False),
    ("fail", 1.4, "Sad descending three-note trombone wah, gentle cartoon game over, short", False),
    ("pause", 0.5, "Single soft wooden click, menu pause tick", False),
    ("spray", 1.0, "Elephant trunk water spray, strong hissing jet of water putting out fire, steam sizzle", False),
    ("splash", 0.7, "Big water splash, heavy animal plunging into a river, cartoon", False),
    # 새 소리.
    ("hoof_1", 0.5, "Single hoof step on dry dirt, one short soft clop, close and dry", False),
    ("hoof_2", 0.5, "Single hoof step on dry dirt, one short clop, slightly lower pitch, close and dry", False),
    ("hoof_3", 0.5, "Single hoof step on hard packed earth, one short crisp clop, close and dry", False),
    ("fork", 0.6, "Quick whoosh turn with a bright wooden tick, choosing a path, cartoon game", False),
    ("rescue", 0.9, "Cute happy rising chime with a tiny squeaky baby animal giggle, sparkly, cartoon", False),
    ("baby_cry", 1.0, "Tiny baby animal whimpering and crying softly, cute squeaky sobs, cartoon, short", False),
    ("oncoming", 0.9, "Urgent short warning horn blast twice with rumbling hooves approaching, cartoon alert", False),
    ("trick_start", 0.5, "Playful spinning whoosh, acrobatic flip swish, light cartoon", False),
    ("trick_done", 0.8, "Sparkly ta-da flourish, short bright cartoon success sting with a tiny cheer", False),
    ("score", 0.5, "Short bright coin-like ding, single pleasant bell ping, game score", False),
    ("menu_move", 0.5, "Tiny soft wooden tap, menu cursor move tick, dry", False),
    ("menu_select", 0.5, "Wooden sign knock with a soft bright ping, menu confirm, cartoon", False),
    ("menu_locked", 0.5, "Dull wooden rattle of a locked latch, short muted clunk, menu denied", False),
    ("lap", 1.0, "Bright rising three-note marimba flourish with a whoosh, new lap begins, cartoon game", False),
    ("new_record", 1.5, "Triumphant short fanfare with bells and sparkle, new high score, cute cartoon game", False),
    ("fire_out", 0.9, "Fire being extinguished, sharp hiss and sizzle fading into steam, short", False),
    ("river_cross", 0.9, "Animal climbing out of water onto the bank, dripping splash and wet shake, short cartoon", False),
    ("leap_land", 0.6, "Light springy landing after a long jump, soft double hoof tap on dirt with a tiny bounce, cartoon", False),
    ("countdown", 0.5, "Single short wooden block tick, clear countdown beep, dry", False),
    # 아기 9종의 울음·기쁜 소리와 하마의 능력.
    ("baby_gazelle_cry", 0.9, "Cute cartoon baby gazelle crying, soft high bleating, short, no words", False),
    ("baby_gazelle_happy", 0.7, "Cute cartoon baby gazelle, happy little bleat with a hop, short, no words", False),
    ("baby_bison_cry", 0.9, "Cute cartoon baby bison calf crying, low wobbly mooing whimper, short, no words", False),
    ("baby_bison_happy", 0.7, "Cute cartoon baby bison calf, cheerful short calf moo, short, no words", False),
    ("baby_elephant_cry", 0.9, "Cute cartoon baby elephant crying, tiny sad trumpet whimper, short, no words", False),
    ("baby_elephant_happy", 0.7, "Cute cartoon baby elephant, joyful tiny trumpet toot, short, no words", False),
    ("baby_hippo_cry", 0.9, "Cute cartoon baby hippo crying, small grunting snuffly sobs, short, no words", False),
    ("baby_hippo_happy", 0.7, "Cute cartoon baby hippo, happy bubbly grunt giggle, short, no words", False),
    ("baby_lion_cry", 0.9, "Cute cartoon lion cub crying, sad squeaky mewing, short, no words", False),
    ("baby_lion_happy", 0.7, "Cute cartoon lion cub, playful tiny roar with a purr, short, no words", False),
    ("baby_zebra_cry", 0.9, "Cute cartoon baby zebra foal crying, thin whinnying sobs, short, no words", False),
    ("baby_zebra_happy", 0.7, "Cute cartoon baby zebra foal, bright happy little whinny, short, no words", False),
    ("baby_giraffe_cry", 0.9, "Cute cartoon baby giraffe crying, soft humming whimper, short, no words", False),
    ("baby_giraffe_happy", 0.7, "Cute cartoon baby giraffe, gentle happy hum with a chirp, short, no words", False),
    ("baby_rhino_cry", 0.9, "Cute cartoon baby rhino crying, squeaky nasal whining, short, no words", False),
    ("baby_rhino_happy", 0.7, "Cute cartoon baby rhino, happy squeaky snort, short, no words", False),
    ("baby_meerkat_cry", 0.9, "Cute cartoon baby meerkat crying, rapid tiny chittering sobs, short, no words", False),
    ("baby_meerkat_happy", 0.7, "Cute cartoon baby meerkat, excited happy chirping chatter, short, no words", False),
    ("hippo_rush", 0.9, "Heavy hippo surging forward through shallow water, deep grunt and powerful churning splash, cartoon", False),
    ("ambience", 8.0, "Dry canyon wind with distant crackling wildfire, steady calm background ambience, no music, no voices", True),
]


def read_key():
    """저장소의 .env를 먼저 보고, 없으면 환경 변수를 쓴다. 키는 화면에 찍지 않는다."""
    env_path = os.path.join(ROOT, ".env")
    if os.path.isfile(env_path):
        with io.open(env_path, encoding="utf-8-sig") as file:
            for line in file:
                line = line.strip()
                if line.startswith("ELEVENLABS_API_KEY="):
                    value = line.split("=", 1)[1].strip().strip('"').strip("'")
                    if value:
                        return value, ".env"
    value = os.environ.get("ELEVENLABS_API_KEY", "").strip()
    return value, "환경 변수" if value else ""


def request_sound(key, text, seconds, loop, output_format):
    """소리 하나를 요청해 받은 바이트를 돌려준다. 실패하면 (None, 이유)."""
    body = {"text": text, "duration_seconds": seconds, "prompt_influence": 0.5, "model_id": MODEL_ID}
    if loop:
        body["loop"] = True
    response = requests.post(API_URL, params={"output_format": output_format}, json=body,
                             headers={"xi-api-key": key}, timeout=120)
    if response.status_code != 200:
        return None, "HTTP %d: %s" % (response.status_code, response.text[:300])
    return response.content, ""


def to_game_wav(raw, loop):
    """받은 소리를 모노 22,050Hz 16비트로 바꾸고, 무음을 자르고, 크기를 맞춘다."""
    data, rate = sf.read(io.BytesIO(raw), dtype="float32", always_2d=True)
    mono = data.mean(axis=1)
    if rate != TARGET_RATE:  # 표본율이 다르면 선형 보간으로 맞춘다.
        count = int(round(len(mono) * TARGET_RATE / float(rate)))
        mono = np.interp(np.linspace(0.0, len(mono) - 1.0, count), np.arange(len(mono)), mono).astype("float32")
    peak = float(np.max(np.abs(mono))) if len(mono) else 0.0
    if peak <= 1e-5:
        return None
    if not loop:  # 반복음은 이음매가 어긋나므로 자르지 않는다.
        loud = np.where(np.abs(mono) > peak * 0.02)[0]
        first = max(int(loud[0]) - 110, 0)                      # 시작 앞 5ms는 남긴다.
        last = min(int(loud[-1]) + 1100, len(mono))             # 끝 뒤 50ms는 남긴다.
        mono = mono[first:last]
        fade = min(220, len(mono) // 4)                         # 끝 10ms를 줄여 딱 소리를 막는다.
        if fade > 0:
            mono[-fade:] *= np.linspace(1.0, 0.0, fade, dtype="float32")
            mono[:min(44, len(mono))] *= np.linspace(0.0, 1.0, min(44, len(mono)), dtype="float32")
    mono = mono * (TARGET_PEAK / float(np.max(np.abs(mono))))
    return mono


def main():
    parser = argparse.ArgumentParser(description="ElevenLabs로 게임 효과음을 만든다.")
    parser.add_argument("--list", action="store_true", help="목록과 예상 크레딧만 출력")
    parser.add_argument("--check", action="store_true", help="키와 남은 한도만 확인")
    parser.add_argument("--force", action="store_true", help="이미 있는 파일도 다시 만든다")
    parser.add_argument("--only", nargs="*", default=[], help="이 이름들만 만든다")
    args = parser.parse_args()

    wanted = [s for s in SOUNDS if not args.only or s[0] in args.only]
    unknown = [name for name in args.only if name not in [s[0] for s in SOUNDS]]
    if unknown:
        print("모르는 이름:", ", ".join(unknown))
        return 2
    todo = [s for s in wanted if args.force or args.only or not os.path.isfile(os.path.join(OUT_DIR, s[0] + ".wav"))]
    seconds = sum(s[1] for s in todo)
    print("만들 소리 %d개, 합계 %.1f초, 예상 %d 크레딧" % (len(todo), seconds, int(round(seconds * CREDITS_PER_SECOND))))
    if args.list:
        for name, length, text, loop in todo:
            print("  %-12s %4.1f초%s  %s" % (name, length, " 반복" if loop else "", text))
        return 0

    key, where = read_key()
    if not key:
        print("API 키가 없다. 저장소 폴더의 .env에 ELEVENLABS_API_KEY=... 를 적는다(.env.example 참고).")
        return 2
    print("API 키: %s에서 읽음(끝 네 글자 …%s)" % (where, key[-4:]))

    if args.check:
        response = requests.get(SUBSCRIPTION_URL, headers={"xi-api-key": key}, timeout=60)
        if response.status_code != 200:
            print("확인 실패 HTTP %d: %s" % (response.status_code, response.text[:300]))
            return 1
        info = response.json()
        used, limit = info.get("character_count"), info.get("character_limit")
        print("요금제 %s, 상태 %s, 사용 %s / 한도 %s" % (info.get("tier"), info.get("status"), used, limit))
        return 0

    os.makedirs(SOURCE_DIR, exist_ok=True)
    failed = 0
    for name, length, text, loop in todo:
        raw, why = request_sound(key, text, length, loop, OUTPUT_FORMAT)
        extension = "wav"
        if raw is None:  # 요금제에 따라 WAV가 막혀 있으면 mp3로 받는다.
            raw, why2 = request_sound(key, text, length, loop, "mp3_44100_128")
            extension = "mp3"
            if raw is None:
                print("  실패 %s: %s / %s" % (name, why, why2))
                failed += 1
                continue
        with open(os.path.join(SOURCE_DIR, name + "." + extension), "wb") as file:
            file.write(raw)
        mono = to_game_wav(raw, loop)
        if mono is None:
            print("  실패 %s: 받은 소리가 무음이다" % name)
            failed += 1
            continue
        sf.write(os.path.join(OUT_DIR, name + ".wav"), mono, TARGET_RATE, subtype="PCM_16")
        print("  %-12s %.2f초 (%s로 받음)" % (name, len(mono) / float(TARGET_RATE), extension))
    print("끝. 실패 %d개" % failed)
    return failed


if __name__ == "__main__":
    sys.exit(main())
