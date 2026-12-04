"""UI 그림(나무판·종이·밧줄·작은 그림)을 만든다. 실행: python tools/make_ui_textures.py

만드는 파일(assets/textures/ui/, 모두 알파가 있는 32비트 PNG — stb_image가 읽는다):
 - plank_light.png, plank_dark.png   버튼·꼬리표용 널빤지 한 장(512×128). 결·옹이·모서리 깎임.
 - board_light.png, board_dark.png   간판·패널용 널빤지 여러 장을 이은 판(512×320). 이음매 틈.
 - paper.png                         튜토리얼 안내 종이(512×320). 찢긴 가장자리, 얼룩.
 - rope.png                          꼰 밧줄(512×32). 가로로 늘여 쓰고, 세로는 90° 돌려 쓴다.
 - chain.png                         잠긴 판에 두르는 사슬(512×48).
 - heart.png, heart_empty.png        체력
 - paw.png                           선택 표시 발자국, nail.png 못 머리
 - flag.png, hourglass.png           출구, 능력 재사용 대기
 - key.png                           키 그림 바탕(글자는 게임이 위에 쓴다)
 - monkey.png                        진행 길 위 원숭이 표시
 - icon_crack.png, icon_rock.png, icon_fire.png, icon_river.png   장애물 그림
 - arrow.png                         손으로 칠한 오른쪽 화살표
 - animal_gazelle/bison/elephant/hippo.png   동물 옆모습(짙은 갈색 외곽선). HUD 초상·꼬리표·스테이지 판·인트로가 함께 쓴다
 - rabbit.png, rabbit_oops.png       안내하는 토끼 얼굴(보통 / 실패 화면의 "아이고")
 - monkey_guide.png, monkey_oops.png 안내하는 원숭이 얼굴(보통 / 실패 화면의 "아이고")
 - speech_tail.png                   말풍선 꼬리(종이 색, 토끼 쪽을 가리킨다)
 - bubble.png                        둥근 말풍선 몸통(9등분 확장 대응, 일정한 테두리 두께)
 - baby_<동물>_cry/smile.png         아기 동물 9종 × 우는 얼굴·웃는 얼굴(18장, 128×128)
 - check.png, mouse.png              맞는 동물 확인 표시, 마우스(왼쪽 버튼을 칠함)
 - dot.png, ring.png                 훈련 단계 표시(지난 단계 / 남은 단계)
 - aim_ring.png, aim_ring_thin.png   조준 원(흰 고리 + 안팎의 짙은 갈색 가는 선. 게임이 크림색으로 물들이고 투명도를 바꾼다)
 - shade_v.png, shade_h.png          화면 가장자리를 옅게 어둡게 하는 부드러운 띠(세로·가로, 256단계)
 - sign_danger.png                   갈림길 험한 쪽 표지: 노란 세모 + 붉은 테두리 안에 달려드는 들소 옆모습(글자 없음, 256×256)
 - sign_safe.png                     갈림길 쉬운 쪽 표지: 둥근 네모 안에 해·완만한 언덕·굽은 길·새싹(글자 없음, 256×256)
 - speaker.png                       소리 크기 판의 스피커(글자 없음. 크기 막대는 게임이 그린다)

모든 그림은 코드로 그린다(외부 이미지 없음). 작은 그림은 4배 크기로 그린 뒤 줄여 가장자리를 부드럽게 한다.
색은 게임 월드에서 가져온다: 나무 갈색, 크림색, 짙은 갈색 먹, 불씨 주황, 바랜 잎 초록, 그을린 빨강.
"""
import math
import os
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "textures", "ui")

INK = (62, 36, 20)        # 짙은 갈색 먹
CREAM = (244, 229, 196)   # 크림색
EMBER = (236, 132, 40)    # 불씨 주황
EMBER_LIGHT = (250, 190, 80)
LEAF = (132, 166, 78)     # 바랜 잎 초록
SCORCH = (176, 58, 36)    # 그을린 빨강


def noise_1d(n, scale, rng):
    """부드러운 1차원 잡음(선형 보간한 난수 격자)."""
    points = rng.random(int(n / scale) + 3)
    x = np.arange(n) / scale
    i = x.astype(int)
    f = x - i
    f = f * f * (3 - 2 * f)
    return points[i] * (1 - f) + points[i + 1] * f


def noise_2d(h, w, sy, sx, rng):
    """부드러운 2차원 값 잡음(가로·세로 축척을 따로 지정해 나무 섬유 결을 만든다)."""
    gy = int(h / sy) + 3
    gx = int(w / sx) + 3
    grid = rng.random((gy, gx))
    y = np.arange(h) / sy
    x = np.arange(w) / sx
    yi = y.astype(int)
    xi = x.astype(int)
    fy = y - yi
    fx = x - xi
    fy = (fy * fy * (3 - 2 * fy))[:, None]
    fx = (fx * fx * (3 - 2 * fx))[None, :]
    top = grid[yi[:, None], xi[None, :]] * (1 - fx) + grid[yi[:, None], xi[None, :] + 1] * fx
    bot = grid[yi[:, None] + 1, xi[None, :]] * (1 - fx) + grid[yi[:, None] + 1, xi[None, :] + 1] * fx
    return top * (1 - fy) + bot * fy


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / max(edge1 - edge0, 1e-6), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def edge_weight_mask(h, w, x_margin=0.16, y_margin=0.20):
    """가운데 글자 영역은 0(잔잔함), 가장자리·못 주변은 1(결과 닳은 자국 강조)인 부드러운 마스크."""
    u = np.linspace(0.0, 1.0, w)[None, :]
    v = np.linspace(0.0, 1.0, h)[:, None]
    wx = 1.0 - smoothstep(0.0, x_margin, np.minimum(u, 1.0 - u))
    wy = 1.0 - smoothstep(0.0, y_margin, np.minimum(v, 1.0 - v))
    return np.clip(np.maximum(wx, wy * 0.85), 0.0, 1.0)


def wood(width, height, base, rng, ring_scale=1.0, edge_mask=None):
    """나무결: 가운데 글자 띠는 잔잔하고 고르게, 가장자리와 못 주변에 결과 닳은 자국을 모은다."""
    y = np.arange(height)[:, None].astype(float)
    x = np.arange(width)[None, :].astype(float)
    if edge_mask is None:
        edge_mask = edge_weight_mask(height, width)
    # 길쭉한 나무 섬유(가로 70~140px, 세로 4~10px) + 완만한 결 흐름.
    fiber_coarse = noise_2d(height, width, 10.0, 110.0, rng) - 0.5
    fiber_fine = noise_2d(height, width, 3.5, 42.0, rng) - 0.5
    wobble = noise_1d(width, 95, rng)[None, :] * 5.0 + noise_1d(width, 32, rng)[None, :] * 1.5
    rings = np.sin((y + wobble) * 0.28 * ring_scale + np.sin(x / 140.0 + y / 55.0) * 0.8)
    # 가운데(edge_mask=0)는 명암 차를 크게 줄여 글자가 판에 칠해진 듯 또렷하게, 가장자리는 결이 살아나게.
    grain_amp = 0.24 + 0.76 * edge_mask
    grain = (0.045 * rings + 0.095 * fiber_coarse + 0.055 * fiber_fine) * grain_amp
    # 가장자리 닳은 자국(마모와 얕은 긁힘): 테두리 바깥쪽에만 은은하게 어둡고 거칠게.
    wear_noise = noise_2d(height, width, 6.0, 26.0, rng)
    wear = edge_mask * (0.045 + 0.055 * (wear_noise - 0.35))
    micro = (rng.random((height, width)) - 0.5) * (0.018 + 0.024 * edge_mask)
    shade = 0.99 + grain - wear + micro
    img = np.zeros((height, width, 4), dtype=float)
    for c in range(3):
        img[:, :, c] = base[c] * shade
    img[:, :, 3] = 255
    return img


def add_knot(img, cx, cy, rx, ry, rng, strength=1.0):
    """옹이: 짙은 타원 둘레에 동심 결(가장자리·못 주변에 배치해 글자와 겹치지 않게)."""
    h, w = img.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    d = np.sqrt(((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2)
    ring = (np.sin(d * 8.5) * 0.5 + 0.5) * np.clip(1.6 - d, 0, 1) * 0.14 * strength
    core = np.clip(1.0 - d * 1.55, 0, 1) * 0.36 * strength
    for c in range(3):
        img[:, :, c] *= 1.0 - ring - core


def add_nail_wear(img, points, radius=24.0):
    """못이 박히는 자리 주변의 눌림·미세한 어두움(가운데 글자 띠에는 영향 없음)."""
    h, w = img.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    for cx, cy in points:
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / radius
        mark = np.clip(1.0 - d, 0.0, 1.0) ** 2 * 0.13
        for c in range(3):
            img[:, :, c] *= 1.0 - mark


def bevel(img, top=3, bottom=6, side=4):
    """판의 위쪽 모서리는 밝게, 아래·옆 모서리는 어둡게(두께가 보이게)."""
    h, w = img.shape[:2]
    for i in range(top):
        img[i, :, :3] *= 1.14 - i * 0.035
    for i in range(bottom):
        img[h - 1 - i, :, :3] *= 0.62 + i * 0.06
    for i in range(side):
        img[:, i, :3] *= 0.72 + i * 0.065
        img[:, w - 1 - i, :3] *= 0.72 + i * 0.065


def rough_alpha(img, rng, corner=10, jag=3):
    """모서리를 비스듬히 깎고 끝을 조금 들쭉날쭉하게 해 손으로 자른 판처럼 만든다."""
    h, w = img.shape[:2]
    left = noise_1d(h, 9, rng) * jag
    right = noise_1d(h, 9, rng) * jag
    for yy in range(h):
        cut = max(0, corner - yy, corner - (h - 1 - yy))
        a = int(left[yy] + cut)
        b = int(right[yy] + cut)
        img[yy, :a, 3] = 0
        if b > 0:
            img[yy, w - b:, 3] = 0


def save(img, name):
    arr = np.clip(img, 0, 255).astype(np.uint8)
    Image.fromarray(arr, "RGBA").save(os.path.join(OUT_DIR, name))
    return arr


def plank(name, base, seed):
    rng = np.random.default_rng(seed)
    mask = edge_weight_mask(128, 512, x_margin=0.17, y_margin=0.22)
    img = wood(512, 128, base, rng, ring_scale=0.95, edge_mask=mask)
    # 옹이와 닳은 자국은 좌우 끝(못 주변)·모서리로 모아 가운데 글자 띠를 깨끗이 유지한다.
    add_knot(img, 54 + rng.random() * 18, 92 + rng.random() * 16, 15, 7, rng, strength=0.85)
    add_knot(img, 442 + rng.random() * 20, 24 + rng.random() * 16, 13, 6, rng, strength=0.80)
    add_nail_wear(img, [(34, 64), (478, 64)], radius=26.0)
    bevel(img, top=4, bottom=8, side=5)
    rough_alpha(img, rng, corner=9, jag=4)
    return save(img, name)


def board(name, base, seed):
    rng = np.random.default_rng(seed)
    h, w, rows = 320, 512, 4
    img = np.zeros((h, w, 4))
    row_h = h // rows
    full_mask = edge_weight_mask(h, w, x_margin=0.14, y_margin=0.14)
    for r in range(rows):
        # 판자 4장 사이의 명암 차를 줄여 큰 판 전체가 한 덩어리로 차분하게 읽히도록 한다.
        tint = 0.97 + rng.random() * 0.06
        row_mask = full_mask[r * row_h:(r + 1) * row_h]
        part = wood(w, row_h, [c * tint for c in base], rng, ring_scale=0.85 + rng.random() * 0.25, edge_mask=row_mask)
        # 옹이는 좌우 가장자리(x < 72 또는 x > 440)에만 배치한다.
        if r % 2 == 0:
            add_knot(part, 44 + rng.random() * 26, row_h * (0.28 + rng.random() * 0.44), 13, 6, rng, strength=0.8)
        else:
            add_knot(part, 442 + rng.random() * 26, row_h * (0.28 + rng.random() * 0.44), 13, 6, rng, strength=0.8)
        # 안쪽 이음매 틈은 가늘고 부드럽게(글자를 방해하지 않으면서 널빤지 이음매 느낌만 살린다).
        if r > 0:
            part[0, :, :3] *= 0.80
            part[1, :, :3] *= 0.94
            part[2, :, :3] *= 1.04
        if r < rows - 1:
            part[row_h - 1, :, :3] *= 0.72
            part[row_h - 2, :, :3] *= 0.88
        img[r * row_h:(r + 1) * row_h] = part
    # 네 귀퉁이 못 주변 눌림 + 바깥 테두리 베벨.
    add_nail_wear(img, [(34, 34), (w - 34, 34), (34, h - 34), (w - 34, h - 34)], radius=30.0)
    bevel(img, top=4, bottom=6, side=6)
    rough_alpha(img, rng, corner=12, jag=5)
    return save(img, name)


def paper(name, seed):
    rng = np.random.default_rng(seed)
    h, w = 320, 512
    y, x = np.mgrid[0:h, 0:w]
    edge_mask = edge_weight_mask(h, w, x_margin=0.14, y_margin=0.16)
    # 가운데는 고운 양피지 크림색으로 균일하게, 가장자리로 갈수록 섬유와 바랜 자국이 모인다.
    fiber_fine = (noise_2d(h, w, 5.0, 22.0, rng) - 0.5) * (0.022 + 0.055 * edge_mask)
    grain = (rng.random((h, w)) - 0.5) * (0.016 + 0.028 * edge_mask)
    edge = np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y)).astype(float)
    darken = np.clip(1.0 - edge / 38.0, 0.0, 1.0) ** 1.4 * 0.14
    img = np.zeros((h, w, 4))
    for c in range(3):
        img[:, :, c] = CREAM[c] * (0.985 + fiber_fine + grain - darken)
    # 그을린 얼룩은 글자가 없는 네 모서리·가장자리 근처에만 둔다.
    edge_stains = [(52, 42, 34), (w - 58, 38, 30), (66, h - 36, 32), (w - 48, h - 42, 36)]
    for cx, cy, r in edge_stains:
        cx += (rng.random() - 0.5) * 20
        cy += (rng.random() - 0.5) * 16
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / r
        stain = np.clip(1.0 - d, 0.0, 1.0) ** 2 * 0.11
        img[:, :, 0] *= 1.0 - stain
        img[:, :, 1] *= 1.0 - stain * 1.35
        img[:, :, 2] *= 1.0 - stain * 1.85
    # 위쪽 못 두 개 주변 미세 눌림.
    add_nail_wear(img, [(w * 0.09, 24), (w * 0.91, 24)], radius=20.0)
    img[:, :, 3] = 255
    # 찢긴 가장자리: 기존과 같은 여백·치수로 둘레를 들쭉날쭉하게 깎는다.
    top = noise_1d(w, 7, rng) * 7 + rng.random(w) * 2
    bottom = noise_1d(w, 7, rng) * 7 + rng.random(w) * 2
    left = noise_1d(h, 7, rng) * 7 + rng.random(h) * 2
    right = noise_1d(h, 7, rng) * 7 + rng.random(h) * 2
    mask = (y >= top[None, :].repeat(h, 0)) & (y <= h - 1 - bottom[None, :].repeat(h, 0)) & \
           (x >= left[:, None].repeat(w, 1)) & (x <= w - 1 - right[:, None].repeat(w, 1))
    img[:, :, 3] = np.where(mask, 255, 0)
    return save(img, name)


def rope(name, seed):
    """꼰 밧줄: 비스듬한 가닥 줄무늬, 위아래는 둥글게 어둡다."""
    rng = np.random.default_rng(seed)
    h, w = 32, 512
    y, x = np.mgrid[0:h, 0:w].astype(float)
    t = (y - h / 2) / (h / 2 - 3)
    inside = np.abs(t) <= 1
    strand = np.sin((x + y * 1.3) * 0.42) * 0.5 + 0.5
    round_shade = np.sqrt(np.clip(1 - t * t, 0, 1))
    base = np.array([176, 140, 92], float)
    img = np.zeros((h, w, 4))
    shade = (0.55 + 0.35 * strand) * (0.55 + 0.45 * round_shade) * (0.95 + rng.random((h, w)) * 0.08)
    for c in range(3):
        img[:, :, c] = base[c] * shade
    img[:, :, 3] = np.where(inside, 255, 0)
    save(img, name)


def chain(name):
    w, h, s = 512, 48, 4
    im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    link = 44 * s
    for i in range(-1, w * s // link + 2):
        x0 = i * link
        if i % 2 == 0:
            d.rounded_rectangle([x0, 8 * s, x0 + link + 14 * s, 40 * s], radius=14 * s, outline=(70, 66, 62, 255), width=7 * s)
            d.rounded_rectangle([x0 + 2 * s, 10 * s, x0 + link + 12 * s, 38 * s], radius=12 * s, outline=(128, 120, 110, 255), width=3 * s)
        else:
            d.rounded_rectangle([x0, 19 * s, x0 + link + 14 * s, 29 * s], radius=5 * s, fill=(88, 82, 76, 255))
            d.line([x0 + 6 * s, 22 * s, x0 + link + 8 * s, 22 * s], fill=(140, 130, 118, 255), width=2 * s)
    im.resize((w, h), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def icon(name, draw_fn, size=128):
    s = 4
    im = Image.new("RGBA", (size * s, size * s), (0, 0, 0, 0))
    draw_fn(ImageDraw.Draw(im), size * s, im)
    im.resize((size, size), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def wobbly_polygon(points, rng, amount):
    return [(px + (rng.random() - 0.5) * amount, py + (rng.random() - 0.5) * amount) for px, py in points]


def heart_points(S, scale=1.0):
    pts = []
    for i in range(80):
        t = i / 80 * 2 * math.pi
        x = 16 * math.sin(t) ** 3
        y = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
        pts.append((S / 2 + x * S * 0.028 * scale, S * 0.52 + y * S * 0.028 * scale))
    return pts


def draw_heart(filled):
    def fn(d, S, im):
        d.polygon(heart_points(S, 1.0), fill=INK + (255 if filled else 120,))
        if filled:
            d.polygon(heart_points(S, 0.8), fill=SCORCH + (255,))
            d.ellipse([S * 0.3, S * 0.3, S * 0.42, S * 0.42], fill=(236, 140, 110, 255))
        else:
            d.polygon(heart_points(S, 0.75), fill=(120, 90, 66, 160))
    return fn


def draw_paw(d, S, im):
    c = INK + (255,)
    d.ellipse([S * 0.28, S * 0.45, S * 0.72, S * 0.86], fill=c)
    for cx, cy in [(0.22, 0.38), (0.4, 0.2), (0.6, 0.2), (0.78, 0.38)]:
        d.ellipse([S * (cx - 0.09), S * (cy - 0.11), S * (cx + 0.09), S * (cy + 0.11)], fill=c)


def draw_nail(d, S, im):
    d.ellipse([S * 0.18, S * 0.18, S * 0.82, S * 0.82], fill=(58, 52, 48, 255))
    d.ellipse([S * 0.26, S * 0.24, S * 0.74, S * 0.72], fill=(120, 112, 104, 255))
    d.ellipse([S * 0.32, S * 0.3, S * 0.5, S * 0.46], fill=(196, 188, 176, 255))


def draw_flag(d, S, im):
    d.rectangle([S * 0.22, S * 0.1, S * 0.3, S * 0.92], fill=INK + (255,))
    d.polygon([(S * 0.3, S * 0.12), (S * 0.84, S * 0.24), (S * 0.66, S * 0.36), (S * 0.86, S * 0.5), (S * 0.3, S * 0.52)],
              fill=LEAF + (255,), outline=INK + (255,))
    d.line([(S * 0.3, S * 0.12), (S * 0.84, S * 0.24), (S * 0.66, S * 0.36), (S * 0.86, S * 0.5), (S * 0.3, S * 0.52)],
           fill=INK + (255,), width=int(S * 0.04))


def draw_hourglass(d, S, im):
    c = INK + (255,)
    d.rectangle([S * 0.2, S * 0.1, S * 0.8, S * 0.18], fill=c)
    d.rectangle([S * 0.2, S * 0.82, S * 0.8, S * 0.9], fill=c)
    d.polygon([(S * 0.28, S * 0.18), (S * 0.72, S * 0.18), (S * 0.54, S * 0.5), (S * 0.72, S * 0.82), (S * 0.28, S * 0.82),
               (S * 0.46, S * 0.5)], fill=(230, 214, 178, 255), outline=c, width=int(S * 0.04))
    d.polygon([(S * 0.36, S * 0.26), (S * 0.64, S * 0.26), (S * 0.5, S * 0.46)], fill=EMBER + (255,))
    d.polygon([(S * 0.36, S * 0.8), (S * 0.64, S * 0.8), (S * 0.5, S * 0.66)], fill=EMBER + (255,))


def draw_key(d, S, im):
    d.rounded_rectangle([S * 0.06, S * 0.12, S * 0.94, S * 0.96], radius=S * 0.16, fill=(120, 88, 58, 255))
    d.rounded_rectangle([S * 0.06, S * 0.04, S * 0.94, S * 0.86], radius=S * 0.16, fill=INK + (255,))
    d.rounded_rectangle([S * 0.11, S * 0.08, S * 0.89, S * 0.8], radius=S * 0.13, fill=CREAM + (255,))


def draw_monkey(d, S, im):
    d.ellipse([S * 0.04, S * 0.3, S * 0.3, S * 0.56], fill=(132, 84, 46, 255))
    d.ellipse([S * 0.7, S * 0.3, S * 0.96, S * 0.56], fill=(132, 84, 46, 255))
    d.ellipse([S * 0.14, S * 0.12, S * 0.86, S * 0.9], fill=(132, 84, 46, 255))
    d.ellipse([S * 0.26, S * 0.38, S * 0.74, S * 0.86], fill=(232, 196, 150, 255))
    d.ellipse([S * 0.33, S * 0.42, S * 0.43, S * 0.54], fill=INK + (255,))
    d.ellipse([S * 0.57, S * 0.42, S * 0.67, S * 0.54], fill=INK + (255,))
    d.arc([S * 0.38, S * 0.56, S * 0.62, S * 0.76], 20, 160, fill=INK + (255,), width=int(S * 0.04))


def draw_crack(d, S, im):
    """갈라진 땅: 흙덩이 둘 사이에 아래로 벌어진 짙은 틈, 틈 바닥에 불빛."""
    soil = (176, 122, 72, 255)
    top = (206, 158, 100, 255)
    left = [(S * 0.03, S * 0.36), (S * 0.42, S * 0.34), (S * 0.46, S * 0.44), (S * 0.4, S * 0.52), (S * 0.45, S * 0.62),
            (S * 0.36, S * 0.88), (S * 0.03, S * 0.88)]
    right = [(S * 0.58, S * 0.34), (S * 0.97, S * 0.36), (S * 0.97, S * 0.88), (S * 0.62, S * 0.88), (S * 0.55, S * 0.66),
             (S * 0.6, S * 0.52), (S * 0.54, S * 0.43)]
    d.polygon([(S * 0.36, S * 0.4), (S * 0.64, S * 0.4), (S * 0.66, S * 0.9), (S * 0.34, S * 0.9)], fill=(30, 16, 10, 255))
    d.polygon([(S * 0.42, S * 0.78), (S * 0.58, S * 0.78), (S * 0.62, S * 0.9), (S * 0.38, S * 0.9)], fill=EMBER + (255,))
    for poly in (left, right):
        d.polygon(poly, fill=soil, outline=INK + (255,), width=int(S * 0.035))
    d.rectangle([S * 0.05, S * 0.37, S * 0.4, S * 0.43], fill=top)
    d.rectangle([S * 0.6, S * 0.37, S * 0.95, S * 0.43], fill=top)
    for x, y in [(0.15, 0.6), (0.25, 0.75), (0.78, 0.62), (0.86, 0.78)]:
        d.ellipse([S * (x - 0.03), S * (y - 0.02), S * (x + 0.03), S * (y + 0.02)], fill=(140, 94, 56, 255))


def draw_rock(d, S, im):
    d.polygon([(S * 0.1, S * 0.86), (S * 0.16, S * 0.48), (S * 0.34, S * 0.26), (S * 0.6, S * 0.2), (S * 0.82, S * 0.4),
               (S * 0.92, S * 0.86)], fill=(126, 116, 108, 255), outline=INK + (255,), width=int(S * 0.05))
    d.line([(S * 0.36, S * 0.44), (S * 0.5, S * 0.6), (S * 0.46, S * 0.8)], fill=INK + (255,), width=int(S * 0.04))
    d.polygon([(S * 0.36, S * 0.3), (S * 0.6, S * 0.25), (S * 0.5, S * 0.38)], fill=(178, 168, 156, 255))


def draw_fire(d, S, im):
    outer = [(S * 0.5, S * 0.04), (S * 0.66, S * 0.3), (S * 0.8, S * 0.22), (S * 0.86, S * 0.56), (S * 0.74, S * 0.88),
             (S * 0.26, S * 0.88), (S * 0.14, S * 0.58), (S * 0.24, S * 0.32), (S * 0.36, S * 0.42)]
    d.polygon(outer, fill=SCORCH + (255,), outline=INK + (255,), width=int(S * 0.04))
    inner = [(S * 0.5, S * 0.3), (S * 0.62, S * 0.52), (S * 0.66, S * 0.84), (S * 0.34, S * 0.84), (S * 0.38, S * 0.54)]
    d.polygon(inner, fill=EMBER + (255,))
    d.polygon([(S * 0.5, S * 0.56), (S * 0.58, S * 0.84), (S * 0.42, S * 0.84)], fill=EMBER_LIGHT + (255,))


def draw_river(d, S, im):
    d.rounded_rectangle([S * 0.04, S * 0.22, S * 0.96, S * 0.82], radius=S * 0.1, fill=(70, 120, 150, 255),
                        outline=INK + (255,), width=int(S * 0.04))
    for k, yy in enumerate([0.38, 0.52, 0.66]):
        pts = [(S * (0.12 + i * 0.04), S * (yy + 0.04 * math.sin(i * 1.3 + k))) for i in range(20)]
        d.line(pts, fill=(196, 222, 232, 255), width=int(S * 0.035))


def draw_arrow(d, S, im):
    rng = random.Random(3)
    pts = wobbly_polygon([(S * 0.08, S * 0.42), (S * 0.56, S * 0.4), (S * 0.54, S * 0.2), (S * 0.92, S * 0.5),
                          (S * 0.54, S * 0.8), (S * 0.56, S * 0.6), (S * 0.08, S * 0.58)], rng, S * 0.03)
    d.polygon(pts, fill=INK + (255,))


def outlined(name, paint, size=128):
    """색칠한 모양의 알파를 넓혀(MaxFilter) 짙은 갈색 외곽선을 만들고 그 위에 색을 얹는다."""
    s4 = 4
    S = size * s4
    fill = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    paint(ImageDraw.Draw(fill), S)
    alpha = fill.split()[3]
    grown = alpha.filter(ImageFilter.MaxFilter(int(S * 0.035) | 1))
    out = Image.new("RGBA", (S, S), INK + (0,))
    out.putalpha(grown)
    out.alpha_composite(fill)
    out.resize((size, size), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def leg(d, S, x, y0, y1, w, color):
    d.rounded_rectangle([S * x, S * y0, S * (x + w), S * y1], radius=S * w * 0.4, fill=color)


def paint_gazelle(d, S):
    body, dark, belly = (214, 160, 96, 255), (168, 118, 66, 255), (242, 230, 206, 255)
    for x in (0.27, 0.34, 0.6, 0.67):
        leg(d, S, x, 0.52, 0.93, 0.035, dark)
    d.ellipse([S * 0.2, S * 0.36, S * 0.74, S * 0.62], fill=body)
    d.ellipse([S * 0.28, S * 0.5, S * 0.66, S * 0.62], fill=belly)
    d.polygon([(S * 0.6, S * 0.44), (S * 0.68, S * 0.18), (S * 0.77, S * 0.2), (S * 0.72, S * 0.48)], fill=body)
    d.ellipse([S * 0.66, S * 0.13, S * 0.86, S * 0.27], fill=body)
    d.ellipse([S * 0.8, S * 0.18, S * 0.9, S * 0.26], fill=dark)
    d.line([(S * 0.72, S * 0.15), (S * 0.66, S * 0.05), (S * 0.6, S * 0.0)], fill=(70, 46, 28, 255), width=int(S * 0.025), joint="curve")
    d.line([(S * 0.77, S * 0.14), (S * 0.73, S * 0.04), (S * 0.68, S * 0.0)], fill=(70, 46, 28, 255), width=int(S * 0.025), joint="curve")
    d.polygon([(S * 0.2, S * 0.42), (S * 0.12, S * 0.36), (S * 0.16, S * 0.48)], fill=dark)


def paint_bison(d, S):
    body, shag, head = (110, 70, 42, 255), (74, 46, 28, 255), (62, 40, 26, 255)
    for x in (0.18, 0.3, 0.58, 0.68):
        leg(d, S, x, 0.66, 0.92, 0.08, shag)
    d.ellipse([S * 0.08, S * 0.36, S * 0.74, S * 0.76], fill=body)
    d.ellipse([S * 0.36, S * 0.16, S * 0.74, S * 0.62], fill=shag)
    d.ellipse([S * 0.64, S * 0.42, S * 0.92, S * 0.7], fill=head)
    d.polygon([(S * 0.7, S * 0.64), (S * 0.86, S * 0.64), (S * 0.8, S * 0.82)], fill=shag)
    d.arc([S * 0.66, S * 0.32, S * 0.8, S * 0.5], 180, 300, fill=(236, 226, 200, 255), width=int(S * 0.03))
    d.ellipse([S * 0.8, S * 0.5, S * 0.84, S * 0.54], fill=(230, 210, 170, 255))
    d.polygon([(S * 0.08, S * 0.46), (S * 0.02, S * 0.56), (S * 0.08, S * 0.58)], fill=shag)


def paint_elephant(d, S):
    body, dark = (158, 158, 164, 255), (124, 124, 132, 255)
    for x in (0.14, 0.28, 0.5, 0.62):
        leg(d, S, x, 0.62, 0.94, 0.11, dark)
    d.ellipse([S * 0.06, S * 0.24, S * 0.72, S * 0.74], fill=body)
    d.ellipse([S * 0.56, S * 0.18, S * 0.86, S * 0.54], fill=body)
    d.line([(S * 0.8, S * 0.44), (S * 0.86, S * 0.64), (S * 0.85, S * 0.84), (S * 0.92, S * 0.9)], fill=body, width=int(S * 0.08),
           joint="curve")
    d.ellipse([S * 0.48, S * 0.2, S * 0.7, S * 0.6], fill=dark)
    d.line([(S * 0.74, S * 0.5), (S * 0.86, S * 0.56)], fill=(246, 240, 224, 255), width=int(S * 0.035))
    d.ellipse([S * 0.72, S * 0.3, S * 0.76, S * 0.34], fill=INK + (255,))


def paint_hippo(d, S):
    """하마(그림 칸의 90%에 그려 외곽선이 잘리지 않게 한다): 통통하고 낮은 몸, 아주 짧은 다리, 크게 벌린 네모난 입과 이빨, 작은 귀, 눈·콧구멍 혹."""
    body, dark, mouth, tooth = (152, 120, 162, 255), (114, 86, 126, 255), (150, 52, 58, 255), (248, 242, 226, 255)
    for x in (0.08, 0.2, 0.42, 0.52):
        leg(d, S, 0.04 + x * 0.9, 0.688, 0.814, 0.090, dark)
    d.ellipse([S * 0.040, S * 0.364, S * 0.634, S * 0.760], fill=body)
    # 벌린 입: 위턱(크고 네모남)과 아래턱 사이를 짙은 입속으로 채운 쐐기.
    d.polygon([(S * 0.544, S * 0.490), (S * 0.931, S * 0.328), (S * 0.931, S * 0.706), (S * 0.544, S * 0.634)], fill=mouth)
    d.polygon([(S * 0.490, S * 0.310), (S * 0.850, S * 0.184), (S * 0.940, S * 0.220), (S * 0.940, S * 0.364), (S * 0.544, S * 0.526), (S * 0.490, S * 0.490)],
              fill=body)
    d.polygon([(S * 0.526, S * 0.616), (S * 0.922, S * 0.688), (S * 0.922, S * 0.796), (S * 0.544, S * 0.778)], fill=dark)
    for x, y0, y1 in [(0.66, 0.46, 0.53), (0.86, 0.36, 0.44)]:   # 위 이빨(아래로)
        d.rectangle([S * (0.04 + x * 0.9), S * (0.04 + y0 * 0.9), S * (0.04 + (x + 0.05) * 0.9), S * (0.04 + y1 * 0.9)], fill=tooth)
    for x, y0, y1 in [(0.7, 0.62, 0.69), (0.88, 0.65, 0.72)]:    # 아래 이빨(위로)
        d.rectangle([S * (0.04 + x * 0.9), S * (0.04 + y0 * 0.9), S * (0.04 + (x + 0.05) * 0.9), S * (0.04 + y1 * 0.9)], fill=tooth)
    d.ellipse([S * 0.490, S * 0.202, S * 0.562, S * 0.292], fill=dark)            # 작은 귀
    d.ellipse([S * 0.562, S * 0.184, S * 0.670, S * 0.310], fill=body)             # 눈 혹
    d.ellipse([S * 0.598, S * 0.220, S * 0.643, S * 0.265], fill=INK + (255,))
    d.ellipse([S * 0.814, S * 0.157, S * 0.913, S * 0.247], fill=body)           # 콧구멍 혹
    d.ellipse([S * 0.850, S * 0.184, S * 0.886, S * 0.220], fill=dark)


def paint_rabbit(oops):
    """토끼 얼굴(앞모습). 보통: 웃는 눈. oops(아이고): 질끈 감은 눈(> <), 벌린 입, 한쪽 귀가 꺾이고 땀방울."""
    def paint(d, S):
        fur, inner, pink = (238, 230, 216, 255), (226, 168, 168, 255), (222, 120, 128, 255)
        ink = INK + (255,)
        # 귀: 보통은 둘 다 서고, 아이고는 오른쪽 귀가 바깥으로 꺾인다.
        d.ellipse([S * 0.26, S * 0.02, S * 0.42, S * 0.5], fill=fur)
        d.ellipse([S * 0.3, S * 0.08, S * 0.38, S * 0.44], fill=inner)
        if oops:
            d.polygon([(S * 0.58, S * 0.4), (S * 0.62, S * 0.2), (S * 0.9, S * 0.08), (S * 0.96, S * 0.16), (S * 0.72, S * 0.3), (S * 0.72, S * 0.42)],
                      fill=fur)
            d.polygon([(S * 0.64, S * 0.3), (S * 0.66, S * 0.22), (S * 0.88, S * 0.13), (S * 0.7, S * 0.27)], fill=inner)
        else:
            d.ellipse([S * 0.58, S * 0.02, S * 0.74, S * 0.5], fill=fur)
            d.ellipse([S * 0.62, S * 0.08, S * 0.7, S * 0.44], fill=inner)
        d.ellipse([S * 0.16, S * 0.34, S * 0.84, S * 0.96], fill=fur)
        d.ellipse([S * 0.22, S * 0.66, S * 0.36, S * 0.76], fill=(240, 176, 168, 255))   # 볼
        d.ellipse([S * 0.64, S * 0.66, S * 0.78, S * 0.76], fill=(240, 176, 168, 255))
        w = int(S * 0.035)
        if oops:
            for cx, sign in ((0.37, 1), (0.63, -1)):   # > <
                d.line([(S * (cx - 0.05 * sign), S * 0.52), (S * (cx + 0.04 * sign), S * 0.57), (S * (cx - 0.05 * sign), S * 0.62)], fill=ink, width=w,
                       joint="curve")
            d.ellipse([S * 0.44, S * 0.7, S * 0.56, S * 0.84], fill=(120, 44, 40, 255))     # 벌린 입
            d.polygon([(S * 0.84, S * 0.4), (S * 0.8, S * 0.5), (S * 0.84, S * 0.54), (S * 0.88, S * 0.5)], fill=(120, 170, 210, 255))  # 땀
        else:
            d.ellipse([S * 0.33, S * 0.52, S * 0.42, S * 0.62], fill=ink)
            d.ellipse([S * 0.58, S * 0.52, S * 0.67, S * 0.62], fill=ink)
            d.ellipse([S * 0.355, S * 0.535, S * 0.385, S * 0.565], fill=(250, 250, 240, 255))
            d.ellipse([S * 0.605, S * 0.535, S * 0.635, S * 0.565], fill=(250, 250, 240, 255))
            d.arc([S * 0.42, S * 0.7, S * 0.5, S * 0.78], 0, 180, fill=ink, width=w)
            d.arc([S * 0.5, S * 0.7, S * 0.58, S * 0.78], 0, 180, fill=ink, width=w)
        d.polygon([(S * 0.46, S * 0.66), (S * 0.54, S * 0.66), (S * 0.5, S * 0.71)], fill=pink)  # 코
    return paint


def paint_monkey(oops):
    """안내 원숭이: 토끼와 같은 먹선과 볼 색으로 보통·아이고 표정을 그린다."""
    def paint(d, S):
        fur = (145, 90, 54, 255)
        skin = (236, 197, 145, 255)
        cheek = (239, 165, 144, 255)
        ink = INK + (255,)
        w = int(S * 0.034)
        for cx in (0.19, 0.81):
            d.ellipse([S * (cx - 0.13), S * 0.35, S * (cx + 0.13), S * 0.65], fill=fur)
            d.ellipse([S * (cx - 0.07), S * 0.40, S * (cx + 0.07), S * 0.59], fill=cheek)
        d.ellipse([S * 0.20, S * 0.15, S * 0.80, S * 0.91], fill=fur)
        d.polygon([(S * 0.39, S * 0.22), (S * 0.43, S * 0.09), (S * 0.53, S * 0.16),
                   (S * 0.64, S * 0.13), (S * 0.61, S * 0.25)], fill=fur)
        for cx in (0.39, 0.61):
            d.ellipse([S * (cx - 0.15), S * 0.32, S * (cx + 0.15), S * 0.72], fill=skin)
        d.ellipse([S * 0.29, S * 0.51, S * 0.71, S * 0.84], fill=skin)
        for x in (0.32, 0.68):
            d.ellipse([S * (x - 0.055), S * 0.6, S * (x + 0.055), S * 0.68], fill=cheek)
        if oops:
            for cx, sign in ((0.39, 1), (0.61, -1)):
                d.line([(S * (cx - sign * 0.045), S * 0.43), (S * (cx + sign * 0.04), S * 0.50),
                        (S * (cx - sign * 0.045), S * 0.56)], fill=ink, width=w, joint="curve")
            d.ellipse([S * 0.445, S * 0.64, S * 0.555, S * 0.77], fill=(120, 44, 40, 255))
            d.polygon([(S * 0.83, S * 0.22), (S * 0.79, S * 0.33), (S * 0.84, S * 0.37),
                       (S * 0.88, S * 0.33)], fill=(120, 170, 210, 255))
        else:
            for cx in (0.39, 0.61):
                d.ellipse([S * (cx - 0.04), S * 0.43, S * (cx + 0.04), S * 0.55], fill=ink)
                d.ellipse([S * (cx - 0.013), S * 0.445, S * (cx + 0.015), S * 0.48],
                          fill=(250, 250, 240, 255))
            d.arc([S * 0.41, S * 0.57, S * 0.59, S * 0.75], 20, 160, fill=ink, width=w)
    return paint


def speech_tail(name):
    """말풍선 꼬리: 오른쪽 변이 종이에 붙고 왼쪽 끝이 말하는 토끼를 가리킨다. 종이와 같은 색, 비스듬한 두 변에만 먹선."""
    S = 256
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    pts = [(S * 1.0, S * 0.18), (S * 0.02, S * 0.62), (S * 1.0, S * 0.82)]
    d.polygon(pts, fill=(214, 200, 171, 255))
    d.line([pts[0], pts[1], pts[2]], fill=INK + (255,), width=int(S * 0.05), joint="curve")
    im.resize((64, 64), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def bubble(name, size=256):
    """둥근 말풍선 몸통(꼬리는 기존 speech_tail.png를 쓴다). 9등분으로 늘려 쓸 수 있게 가장자리 두께가 일정하다."""
    s = 4
    S = size * s
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    pad = int(S * 0.02)
    border = int(S * 0.045)
    rim = int(S * 0.028)
    radius = int(S * 0.22)
    # 바깥 짙은 갈색 먹선 테두리(사방 두께 일정).
    d.rounded_rectangle([pad, pad, S - 1 - pad, S - 1 - pad], radius=radius, fill=INK + (255,))
    # 안쪽 종이 테두리 톤(speech_tail.png와 자연스럽게 이어지는 따뜻한 크림 음영).
    in1 = pad + border
    d.rounded_rectangle([in1, in1, S - 1 - in1, S - 1 - in1], radius=max(1, radius - border), fill=(218, 204, 175, 255))
    # 가운데 밝은 크림 바탕(안의 아기 얼굴이 선명하게 보이도록 고르게).
    in2 = in1 + rim
    d.rounded_rectangle([in2, in2, S - 1 - in2, S - 1 - in2], radius=max(1, radius - border - rim), fill=(242, 232, 206, 255))
    im.resize((size, size), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def draw_baby_expression(d, S, cry, eye_y, eye_dx, mouth_y, mouth_w=0.22, cheek_y=None, tear_end_y=0.90):
    """아기 동물 공통 표정. 16픽셀로 줄여도 울음(큰 파란 눈물·벌린 입)과 웃음(반달 눈·볼 터치)이 즉시 구분된다."""
    ink = INK + (255,)
    tear_main = (78, 192, 248, 255)
    tear_hi = (218, 246, 255, 255)
    tear_edge = (46, 134, 196, 255)
    cheek = (248, 146, 142, 255)
    mouth_dark = (146, 36, 34, 255)
    tongue = (236, 114, 120, 255)
    if cheek_y is None:
        cheek_y = eye_y + 0.13
    w_eye = int(S * 0.048)

    if cry:
        # 큰 눈물 줄기와 굵은 눈물방울: 눈 아래에서 양 볼을 타고 내려와 16px에서도 파란 눈물이 또렷하다.
        for sign in (-1, 1):
            tx = 0.5 + sign * (eye_dx + 0.025)
            # 눈물 줄기(외곽 음영 + 밝은 하늘색 + 하이라이트)
            d.rounded_rectangle(
                [S * (tx - 0.068), S * (eye_y + 0.015), S * (tx + 0.068), S * tear_end_y],
                radius=S * 0.065, fill=tear_edge)
            d.rounded_rectangle(
                [S * (tx - 0.052), S * (eye_y + 0.025), S * (tx + 0.052), S * (tear_end_y - 0.012)],
                radius=S * 0.05, fill=tear_main)
            d.ellipse(
                [S * (tx - 0.032), S * (eye_y + 0.055), S * (tx + 0.004), S * (eye_y + 0.125)],
                fill=tear_hi)
            # 바깥으로 튀는 작은 눈물방울 하나.
            bx = tx + sign * 0.095
            by = eye_y + 0.105
            d.ellipse([S * (bx - 0.042), S * (by - 0.042), S * (bx + 0.042), S * (by + 0.042)], fill=tear_edge)
            d.ellipse([S * (bx - 0.030), S * (by - 0.030), S * (bx + 0.030), S * (by + 0.030)], fill=tear_main)
        # 찡그린 눈 (> <): 굵은 먹선으로 눈물 위에 또렷이.
        for cx, sign in ((0.5 - eye_dx, 1), (0.5 + eye_dx, -1)):
            d.line(
                [(S * (cx - 0.065 * sign), S * (eye_y - 0.058)),
                 (S * (cx + 0.055 * sign), S * eye_y),
                 (S * (cx - 0.065 * sign), S * (eye_y + 0.058))],
                fill=ink, width=w_eye, joint="curve")
        # 크게 벌린 울음 입(짙은 붉은 입 + 분홍 혀 + 먹선 테두리).
        mw = mouth_w * 0.56
        mh = 0.105
        d.ellipse([S * (0.5 - mw - 0.02), S * (mouth_y - mh - 0.02), S * (0.5 + mw + 0.02), S * (mouth_y + mh + 0.02)], fill=ink)
        d.ellipse([S * (0.5 - mw), S * (mouth_y - mh), S * (0.5 + mw), S * (mouth_y + mh)], fill=mouth_dark)
        d.ellipse([S * (0.5 - mw * 0.68), S * (mouth_y + mh * 0.02), S * (0.5 + mw * 0.68), S * (mouth_y + mh * 0.92)], fill=tongue)
    else:
        # 큼직하고 따뜻한 분홍 볼 터치.
        for sign in (-1, 1):
            cx = 0.5 + sign * (eye_dx + 0.065)
            d.ellipse([S * (cx - 0.095), S * (cheek_y - 0.062), S * (cx + 0.095), S * (cheek_y + 0.062)], fill=cheek)
        # 선명한 반달 웃음 눈 (^ ^).
        for cx in (0.5 - eye_dx, 0.5 + eye_dx):
            d.arc(
                [S * (cx - 0.088), S * (eye_y - 0.062), S * (cx + 0.088), S * (eye_y + 0.095)],
                195, 345, fill=ink, width=w_eye)
        # 환하게 웃는 입.
        mw = mouth_w * 0.52
        d.chord(
            [S * (0.5 - mw), S * (mouth_y - 0.07), S * (0.5 + mw), S * (mouth_y + 0.085)],
            10, 170, fill=(224, 96, 102, 255), outline=ink, width=int(S * 0.036))


def paint_baby_gazelle(cry):
    """아기 가젤 얼굴(앞모습): 위로 곧게 뻗은 긴 뿔 두 개(마디 줄), 세로로 긴 얼굴, 흰 눈가, 옆으로 누운 귀, 짙은 코.
    (둥근 얼굴 + 큰 세모 귀는 고양이처럼 보여 종류를 알아보기 어려웠다. 곧은 뿔과 긴 얼굴이 가젤의 가장 뚜렷한 특징이다.)"""
    def paint(d, S):
        fur = (220, 164, 96, 255)
        fur_dark = (150, 96, 52, 255)
        white = (252, 246, 232, 255)
        horn = (70, 46, 32, 255)
        ring = (120, 86, 60, 255)
        ear_in = (240, 196, 180, 255)
        # 위로 곧게 뻗은 긴 뿔 두 개(살짝 바깥으로 벌어짐) + 마디 줄
        for sign in (-1, 1):
            x0, x1 = 0.5 + sign * 0.10, 0.5 + sign * 0.15
            d.polygon([(S * (x0 - 0.045), S * 0.26), (S * (x1 - 0.03), S * 0.0), (S * (x1 + 0.03), S * 0.0),
                       (S * (x0 + 0.045), S * 0.26)], fill=horn)
            for t in (0.25, 0.5, 0.75):
                y = 0.26 - 0.26 * t
                x = x0 + (x1 - x0) * t
                d.line([(S * (x - 0.04), S * y), (S * (x + 0.04), S * y)], fill=ring, width=int(S * 0.018))
        # 옆으로 누운 나뭇잎 귀
        d.ellipse([S * 0.02, S * 0.26, S * 0.30, S * 0.40], fill=fur)
        d.ellipse([S * 0.07, S * 0.29, S * 0.26, S * 0.37], fill=ear_in)
        d.ellipse([S * 0.70, S * 0.26, S * 0.98, S * 0.40], fill=fur)
        d.ellipse([S * 0.74, S * 0.29, S * 0.93, S * 0.37], fill=ear_in)
        # 세로로 긴 얼굴(위가 넓고 주둥이 쪽이 좁다)
        d.ellipse([S * 0.22, S * 0.18, S * 0.78, S * 0.70], fill=fur)
        d.rounded_rectangle([S * 0.32, S * 0.50, S * 0.68, S * 0.96], radius=S * 0.16, fill=fur)
        # 눈에서 코로 내려가는 짙은 줄(가젤 얼굴 무늬)
        for sign in (-1, 1):
            d.polygon([(S * (0.5 + sign * 0.20), S * 0.52), (S * (0.5 + sign * 0.13), S * 0.52),
                       (S * (0.5 + sign * 0.07), S * 0.86), (S * (0.5 + sign * 0.11), S * 0.86)], fill=fur_dark)
        # 흰 눈가(눈 둘레의 흰 테)
        for sign in (-1, 1):
            cx = 0.5 + sign * 0.15
            d.ellipse([S * (cx - 0.105), S * 0.38, S * (cx + 0.105), S * 0.56], fill=white)
        # 밝은 주둥이 끝
        d.ellipse([S * 0.36, S * 0.74, S * 0.64, S * 0.96], fill=white)
        draw_baby_expression(d, S, cry, eye_y=0.47, eye_dx=0.15, mouth_y=0.86, mouth_w=0.17, cheek_y=0.62, tear_end_y=0.80)
        # 짙은 코
        d.ellipse([S * 0.44, S * 0.74, S * 0.56, S * 0.80], fill=INK + (255,))
    return paint


def paint_baby_bison(cry):
    """아기 들소 얼굴(앞모습): 복슬복슬한 진갈색 이마 갈기, 짧은 크림 뿔, 밝은 주둥이."""
    def paint(d, S):
        shag = (88, 56, 36, 255)
        face = (158, 110, 68, 255)
        muzzle = (196, 152, 108, 255)
        horn = (244, 234, 206, 255)
        # 옆으로 뻗은 작은 귀
        d.ellipse([S * 0.04, S * 0.34, S * 0.24, S * 0.52], fill=shag)
        d.ellipse([S * 0.76, S * 0.34, S * 0.96, S * 0.52], fill=shag)
        # 동글게 솟은 크림 아기 뿔
        # (V6) 옆으로 뻗었다 위로 굽은 뿔이 들소의 가장 뚜렷한 특징이라 곧은 세모 대신 굵은 호(arc)로 그린다.
        w = int(S * 0.075)
        d.arc([S * 0.02, S * 0.10, S * 0.34, S * 0.46], 150, 275, fill=horn, width=w)
        d.arc([S * 0.66, S * 0.10, S * 0.98, S * 0.46], 265, 390, fill=horn, width=w)
        # 둥글고 통통한 얼굴
        d.ellipse([S * 0.14, S * 0.24, S * 0.86, S * 0.92], fill=face)
        # 이마 위 복슬복슬한 아기 갈기
        d.ellipse([S * 0.18, S * 0.12, S * 0.52, S * 0.42], fill=shag)
        d.ellipse([S * 0.48, S * 0.12, S * 0.82, S * 0.42], fill=shag)
        d.ellipse([S * 0.32, S * 0.08, S * 0.68, S * 0.38], fill=shag)
        # 넓은 주둥이
        d.ellipse([S * 0.24, S * 0.58, S * 0.76, S * 0.91], fill=muzzle)
        draw_baby_expression(d, S, cry, eye_y=0.50, eye_dx=0.175, mouth_y=0.79, mouth_w=0.22, cheek_y=0.63, tear_end_y=0.89)
        # 콧구멍
        d.ellipse([S * 0.41, S * 0.62, S * 0.47, S * 0.67], fill=INK + (255,))
        d.ellipse([S * 0.53, S * 0.62, S * 0.59, S * 0.67], fill=INK + (255,))
    return paint


def paint_baby_elephant(cry):
    """아기 코끼리 얼굴(앞모습): 양옆의 큰 둥근 귀(분홍 속귀), 짧은 아기 코."""
    def paint(d, S):
        body = (176, 178, 186, 255)
        ear = (146, 148, 158, 255)
        ear_in = (224, 170, 176, 255)
        # 코끼리 특징인 아주 큰 둥근 귀(16px에서도 실루엣으로 즉시 구분)
        d.ellipse([S * 0.03, S * 0.20, S * 0.38, S * 0.78], fill=ear)
        d.ellipse([S * 0.09, S * 0.29, S * 0.32, S * 0.70], fill=ear_in)
        d.ellipse([S * 0.62, S * 0.20, S * 0.97, S * 0.78], fill=ear)
        d.ellipse([S * 0.68, S * 0.29, S * 0.91, S * 0.70], fill=ear_in)
        # 둥근 얼굴과 정수리 잔털
        d.ellipse([S * 0.19, S * 0.16, S * 0.81, S * 0.90], fill=body)
        d.polygon([(S * 0.45, S * 0.18), (S * 0.49, S * 0.07), (S * 0.55, S * 0.18)], fill=ear)
        draw_baby_expression(d, S, cry, eye_y=0.45, eye_dx=0.165, mouth_y=0.77, mouth_w=0.22, cheek_y=0.58, tear_end_y=0.87)
        # 짧은 아기 코: 웃을 땐 가운데서 귀엽게 살짝 말고, 울 땐 옆으로 살짝 비켜 입이 가리지 않게 한다.
        # 끝부분을 둥글게 마감해 선이 끊겨 보이지 않게 한다.
        if cry:
            pts = [(S * 0.50, S * 0.54), (S * 0.58, S * 0.61), (S * 0.66, S * 0.59)]
        else:
            pts = [(S * 0.50, S * 0.53), (S * 0.50, S * 0.64), (S * 0.57, S * 0.65)]
        r_out = S * 0.056
        r_in = S * 0.038
        d.line(pts, fill=INK + (255,), width=int(r_out * 2), joint="curve")
        for px, py in (pts[0], pts[-1]):
            d.ellipse([px - r_out, py - r_out, px + r_out, py + r_out], fill=INK + (255,))
        d.line(pts, fill=(158, 160, 170, 255), width=int(r_in * 2), joint="curve")
        for px, py in (pts[0], pts[-1]):
            d.ellipse([px - r_in, py - r_in, px + r_in, py + r_in], fill=(158, 160, 170, 255))
    return paint


def paint_baby_hippo(cry):
    """아기 하마 얼굴(앞모습): 머리 위 작은 둥근 귀, 아주 넓고 통통한 보라 주둥이, 작은 앞니."""
    def paint(d, S):
        body = (166, 134, 180, 255)
        dark = (126, 96, 142, 255)
        snout = (196, 168, 208, 255)
        ear_in = (232, 172, 176, 255)
        tooth = (250, 246, 232, 255)
        # 머리 위 작은 둥근 귀
        d.ellipse([S * 0.20, S * 0.10, S * 0.36, S * 0.28], fill=dark)
        d.ellipse([S * 0.24, S * 0.14, S * 0.32, S * 0.24], fill=ear_in)
        d.ellipse([S * 0.64, S * 0.10, S * 0.80, S * 0.28], fill=dark)
        d.ellipse([S * 0.68, S * 0.14, S * 0.76, S * 0.24], fill=ear_in)
        # 윗머리 + 아주 넓은 통통한 주둥이
        d.ellipse([S * 0.18, S * 0.16, S * 0.82, S * 0.72], fill=body)
        d.rounded_rectangle([S * 0.10, S * 0.48, S * 0.90, S * 0.92], radius=S * 0.20, fill=snout)
        # 콧구멍
        d.ellipse([S * 0.36, S * 0.56, S * 0.43, S * 0.62], fill=dark)
        d.ellipse([S * 0.57, S * 0.56, S * 0.64, S * 0.62], fill=dark)
        draw_baby_expression(d, S, cry, eye_y=0.40, eye_dx=0.175, mouth_y=0.77, mouth_w=0.28, cheek_y=0.54, tear_end_y=0.86)
        # 하마 특징: 작은 네모 앞니 두 개.
        if cry:
            d.rectangle([S * 0.40, S * 0.67, S * 0.46, S * 0.74], fill=tooth, outline=INK + (255,), width=int(S * 0.014))
            d.rectangle([S * 0.54, S * 0.67, S * 0.60, S * 0.74], fill=tooth, outline=INK + (255,), width=int(S * 0.014))
        else:
            d.rectangle([S * 0.42, S * 0.75, S * 0.47, S * 0.81], fill=tooth, outline=INK + (255,), width=int(S * 0.012))
            d.rectangle([S * 0.53, S * 0.75, S * 0.58, S * 0.81], fill=tooth, outline=INK + (255,), width=int(S * 0.012))
    return paint


def paint_baby_lion(cry):
    """아기 사자 얼굴(앞모습): 얼굴 둘레의 주황 갈기 송이(16px에서 동그란 테두리로 보인다), 작은 둥근 귀, 크림 주둥이."""
    def paint(d, S):
        mane = (214, 112, 40, 255)
        mane_dark = (170, 80, 30, 255)
        face = (240, 190, 92, 255)
        cream = (252, 232, 190, 255)
        # 갈기: 얼굴 둘레에 송이 12개(짙은 송이와 밝은 송이를 번갈아).
        import math
        for i in range(12):
            a = i * math.pi / 6.0
            cx, cy = 0.5 + 0.34 * math.cos(a), 0.52 + 0.34 * math.sin(a)
            r = 0.14
            d.ellipse([S * (cx - r), S * (cy - r), S * (cx + r), S * (cy + r)], fill=mane if i % 2 == 0 else mane_dark)
        # 작은 둥근 귀(갈기 위로 살짝)
        d.ellipse([S * 0.20, S * 0.18, S * 0.36, S * 0.34], fill=face)
        d.ellipse([S * 0.64, S * 0.18, S * 0.80, S * 0.34], fill=face)
        # 둥근 얼굴과 밝은 주둥이
        d.ellipse([S * 0.22, S * 0.24, S * 0.78, S * 0.86], fill=face)
        d.ellipse([S * 0.32, S * 0.56, S * 0.68, S * 0.86], fill=cream)
        draw_baby_expression(d, S, cry, eye_y=0.48, eye_dx=0.15, mouth_y=0.77, mouth_w=0.2, cheek_y=0.61, tear_end_y=0.86)
        # 세모 코
        d.polygon([(S * 0.44, S * 0.60), (S * 0.56, S * 0.60), (S * 0.50, S * 0.67)], fill=(120, 60, 50, 255))
    return paint


def paint_baby_zebra(cry):
    """아기 얼룩말 얼굴(앞모습): 흰 얼굴에 굵은 검은 가로 줄무늬, 머리 위 검은 갈기 솔, 쫑긋한 귀, 짙은 회색 주둥이."""
    def paint(d, S):
        white = (246, 244, 238, 255)
        black = (40, 36, 40, 255)
        muzzle = (96, 92, 98, 255)
        ear_in = (236, 180, 176, 255)
        # 쫑긋한 귀
        d.polygon([(S * 0.26, S * 0.30), (S * 0.14, S * 0.04), (S * 0.36, S * 0.22)], fill=white)
        d.polygon([(S * 0.26, S * 0.26), (S * 0.19, S * 0.11), (S * 0.32, S * 0.22)], fill=ear_in)
        d.polygon([(S * 0.74, S * 0.30), (S * 0.86, S * 0.04), (S * 0.64, S * 0.22)], fill=white)
        d.polygon([(S * 0.74, S * 0.26), (S * 0.81, S * 0.11), (S * 0.68, S * 0.22)], fill=ear_in)
        # 머리 위 검은 갈기 솔(위로 선 짧은 털)
        d.rounded_rectangle([S * 0.40, S * 0.04, S * 0.60, S * 0.28], radius=S * 0.06, fill=black)
        # 얼굴
        d.ellipse([S * 0.18, S * 0.18, S * 0.82, S * 0.92], fill=white)
        # 굵은 가로 줄무늬 2개(이마). 얼굴 타원(가운데 0.55, 반지름 가로 0.32·세로 0.37) 안쪽 폭만큼 그린다.
        for y0 in (0.24, 0.35):
            yc = y0 + 0.03
            half = 0.32 * math.sqrt(max(0.0, 1.0 - ((yc - 0.55) / 0.37) ** 2)) - 0.015
            d.rounded_rectangle([S * (0.5 - half), S * y0, S * (0.5 + half), S * (y0 + 0.06)], radius=S * 0.03, fill=black)
        # 양 뺨의 쐐기 줄무늬(얼굴 가장자리에서 안쪽으로)
        for sign in (-1, 1):
            d.polygon([(S * (0.5 + sign * 0.31), S * 0.47), (S * (0.5 + sign * 0.19), S * 0.535),
                       (S * (0.5 + sign * 0.31), S * 0.60)], fill=black)
        # 짙은 주둥이
        d.ellipse([S * 0.28, S * 0.60, S * 0.72, S * 0.92], fill=muzzle)
        draw_baby_expression(d, S, cry, eye_y=0.47, eye_dx=0.16, mouth_y=0.80, mouth_w=0.2, cheek_y=0.60, tear_end_y=0.86)
        d.ellipse([S * 0.40, S * 0.64, S * 0.46, S * 0.69], fill=black)
        d.ellipse([S * 0.54, S * 0.64, S * 0.60, S * 0.69], fill=black)
    return paint


def paint_baby_giraffe(cry):
    """아기 기린 얼굴(앞모습): 노란 얼굴에 갈색 얼룩, 머리 위 뿔 두 개(끝이 짙은 둥근 혹), 옆으로 누운 귀, 크림 주둥이."""
    def paint(d, S):
        face = (244, 200, 96, 255)
        spot = (178, 108, 50, 255)
        cream = (252, 236, 200, 255)
        knob = (110, 70, 40, 255)
        # 뿔 두 개(오시콘): 막대 + 끝의 짙은 혹
        for x in (0.38, 0.62):
            d.rounded_rectangle([S * (x - 0.035), S * 0.06, S * (x + 0.035), S * 0.30], radius=S * 0.03, fill=face)
            d.ellipse([S * (x - 0.06), S * 0.02, S * (x + 0.06), S * 0.14], fill=knob)
        # 옆으로 누운 귀
        d.ellipse([S * 0.04, S * 0.28, S * 0.28, S * 0.40], fill=face)
        d.ellipse([S * 0.72, S * 0.28, S * 0.96, S * 0.40], fill=face)
        # 세로로 조금 긴 얼굴
        d.ellipse([S * 0.20, S * 0.20, S * 0.80, S * 0.94], fill=face)
        # 갈색 얼룩(이마·양 뺨 위)
        d.ellipse([S * 0.42, S * 0.22, S * 0.58, S * 0.34], fill=spot)
        d.ellipse([S * 0.22, S * 0.32, S * 0.34, S * 0.44], fill=spot)
        d.ellipse([S * 0.66, S * 0.32, S * 0.78, S * 0.44], fill=spot)
        d.ellipse([S * 0.25, S * 0.66, S * 0.33, S * 0.74], fill=spot)
        d.ellipse([S * 0.67, S * 0.66, S * 0.75, S * 0.74], fill=spot)
        # 밝은 주둥이
        d.ellipse([S * 0.32, S * 0.62, S * 0.68, S * 0.93], fill=cream)
        draw_baby_expression(d, S, cry, eye_y=0.49, eye_dx=0.15, mouth_y=0.81, mouth_w=0.18, cheek_y=0.62, tear_end_y=0.86)
        d.ellipse([S * 0.42, S * 0.66, S * 0.47, S * 0.70], fill=knob)
        d.ellipse([S * 0.53, S * 0.66, S * 0.58, S * 0.70], fill=knob)
    return paint


def paint_baby_rhino(cry):
    """아기 코뿔소 얼굴(앞모습): 회색 통통한 얼굴, 주둥이 위 크고 밝은 뿔 하나(+ 작은 뿔), 머리 위 작은 귀."""
    def paint(d, S):
        body = (150, 150, 146, 255)
        dark = (112, 112, 108, 255)
        snout = (176, 174, 168, 255)
        horn = (244, 236, 214, 255)
        ear_in = (226, 176, 172, 255)
        # 머리 위 작은 세모 귀
        d.polygon([(S * 0.22, S * 0.30), (S * 0.18, S * 0.10), (S * 0.36, S * 0.22)], fill=dark)
        d.polygon([(S * 0.24, S * 0.26), (S * 0.22, S * 0.15), (S * 0.32, S * 0.22)], fill=ear_in)
        d.polygon([(S * 0.78, S * 0.30), (S * 0.82, S * 0.10), (S * 0.64, S * 0.22)], fill=dark)
        d.polygon([(S * 0.76, S * 0.26), (S * 0.78, S * 0.15), (S * 0.68, S * 0.22)], fill=ear_in)
        # 통통한 얼굴과 넓은 주둥이
        d.ellipse([S * 0.14, S * 0.18, S * 0.86, S * 0.86], fill=body)
        d.rounded_rectangle([S * 0.20, S * 0.56, S * 0.80, S * 0.94], radius=S * 0.17, fill=snout)
        draw_baby_expression(d, S, cry, eye_y=0.42, eye_dx=0.19, mouth_y=0.84, mouth_w=0.2, cheek_y=0.56, tear_end_y=0.80)
        # 코 위의 큰 뿔(코뿔소 특징): 주둥이 위에서 위로 솟는 밝은 세모 + 뒤의 작은 뿔.
        ink = INK + (255,)
        d.polygon([(S * 0.39, S * 0.66), (S * 0.61, S * 0.66), (S * 0.50, S * 0.36)], fill=ink)
        d.polygon([(S * 0.415, S * 0.645), (S * 0.585, S * 0.645), (S * 0.50, S * 0.40)], fill=horn)
        d.ellipse([S * 0.36, S * 0.70, S * 0.42, S * 0.75], fill=dark)
        d.ellipse([S * 0.58, S * 0.70, S * 0.64, S * 0.75], fill=dark)
    return paint


def paint_baby_meerkat(cry):
    """아기 미어캣 얼굴(앞모습): 모래빛 갸름한 얼굴, 눈 둘레의 짙은 반점(미어캣 특징), 옆의 작은 둥근 귀, 뾰족한 주둥이와 검은 코."""
    def paint(d, S):
        fur = (214, 178, 128, 255)
        light = (240, 220, 184, 255)
        patch = (112, 80, 56, 255)
        ear = (150, 112, 78, 255)
        # 옆쪽 낮은 작은 둥근 귀
        d.ellipse([S * 0.10, S * 0.36, S * 0.26, S * 0.52], fill=ear)
        d.ellipse([S * 0.74, S * 0.36, S * 0.90, S * 0.52], fill=ear)
        # 위가 둥글고 아래로 좁아지는 얼굴
        d.ellipse([S * 0.18, S * 0.14, S * 0.82, S * 0.74], fill=fur)
        d.polygon([(S * 0.24, S * 0.56), (S * 0.76, S * 0.56), (S * 0.56, S * 0.94), (S * 0.44, S * 0.94)], fill=fur)
        # 밝은 볼·주둥이
        d.polygon([(S * 0.30, S * 0.60), (S * 0.70, S * 0.60), (S * 0.55, S * 0.92), (S * 0.45, S * 0.92)], fill=light)
        # 이마 줄
        d.polygon([(S * 0.46, S * 0.16), (S * 0.54, S * 0.16), (S * 0.50, S * 0.30)], fill=ear)
        # 눈 둘레의 짙은 반점(눈물 줄기·웃는 눈이 위에 그려진다)
        for sign in (-1, 1):
            cx = 0.5 + sign * 0.155
            d.ellipse([S * (cx - 0.10), S * 0.36, S * (cx + 0.10), S * 0.56], fill=patch)
        draw_baby_expression(d, S, cry, eye_y=0.46, eye_dx=0.155, mouth_y=0.82, mouth_w=0.16, cheek_y=0.64, tear_end_y=0.82)
        # 웃을 때는 반점 위의 반달 눈이 잘 보이도록 눈 자리를 밝게 다시 그린다.
        if not cry:
            for sign in (-1, 1):
                cx = 0.5 + sign * 0.155
                d.arc([S * (cx - 0.088), S * 0.398, S * (cx + 0.088), S * 0.555], 195, 345, fill=(252, 240, 214, 255),
                      width=int(S * 0.030))
        # 검은 코
        d.ellipse([S * 0.45, S * 0.70, S * 0.55, S * 0.76], fill=INK + (255,))
    return paint


def paint_check(d, S):
    d.line([(S * 0.16, S * 0.52), (S * 0.4, S * 0.76), (S * 0.86, S * 0.22)], fill=(132, 206, 86, 255), width=int(S * 0.16), joint="curve")


def paint_mouse(d, S):
    d.rounded_rectangle([S * 0.24, S * 0.08, S * 0.76, S * 0.92], radius=S * 0.26, fill=CREAM + (255,))
    d.pieslice([S * 0.24, S * 0.08, S * 0.76, S * 0.6], 180, 270, fill=EMBER + (255,))
    d.rectangle([S * 0.24, S * 0.34, S * 0.5, S * 0.42], fill=EMBER + (255,))
    d.line([(S * 0.5, S * 0.08), (S * 0.5, S * 0.42)], fill=INK + (255,), width=int(S * 0.03))
    d.line([(S * 0.24, S * 0.42), (S * 0.76, S * 0.42)], fill=INK + (255,), width=int(S * 0.03))


def paint_speaker(d, S):
    """소리 크기 판의 스피커: 크림색 네모 몸통 + 벌어진 나팔(불씨 주황 테). 소리 물결은 게임이 막대 세 칸으로 따로 그린다."""
    d.rounded_rectangle([S * 0.1, S * 0.36, S * 0.36, S * 0.64], radius=S * 0.04, fill=CREAM + (255,))
    d.polygon([(S * 0.34, S * 0.36), (S * 0.7, S * 0.12), (S * 0.7, S * 0.88), (S * 0.34, S * 0.64)], fill=EMBER + (255,))
    d.polygon([(S * 0.4, S * 0.4), (S * 0.63, S * 0.25), (S * 0.63, S * 0.75), (S * 0.4, S * 0.6)], fill=EMBER_LIGHT + (255,))
    d.ellipse([S * 0.16, S * 0.44, S * 0.26, S * 0.56], fill=INK + (255,))


def paint_dot(d, S):
    d.ellipse([S * 0.18, S * 0.18, S * 0.82, S * 0.82], fill=EMBER + (255,))


def ring(name):
    S = 512
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(im).ellipse([S * 0.2, S * 0.2, S * 0.8, S * 0.8], outline=INK + (255,), width=int(S * 0.09))
    im.resize((64, 64), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def aim_ring(name, stroke, seed):
    """조준 원: 손으로 그은 듯 반지름이 아주 조금 출렁이는 흰 고리와, 밝은 불길 앞에서도 보이게 안팎의 짙은 갈색 가는 선.
    고리 가운데 선은 그림 폭의 0.44배 반지름에 있다(게임은 크기 = 조준 반지름 / 0.44로 그린다)."""
    s = 4
    S = 256 * s
    rng = np.random.default_rng(seed)
    # 한 바퀴 돌아 제자리로 오는 출렁임(몇 가지 사인파의 합)이라 이음매가 없다.
    phases = rng.random(3) * 2 * math.pi
    wobble = [0.25 * math.sin(2 * math.radians(i) + phases[0]) + 0.2 * math.sin(3 * math.radians(i) + phases[1])
              + 0.12 * math.sin(5 * math.radians(i) + phases[2]) for i in range(360)]
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    edge = S * 0.012

    def circle(radius):
        pts = []
        for i in range(360):
            a = math.radians(i)
            r = radius + wobble[i] * S * 0.008
            pts.append((S / 2 + r * math.cos(a), S / 2 + r * math.sin(a)))
        return pts

    mid = S * 0.44
    half = S * stroke / 2
    d.polygon(circle(mid + half + edge), fill=INK + (255,))
    d.polygon(circle(mid + half), fill=(255, 255, 255, 255))
    d.polygon(circle(mid - half), fill=INK + (255,))
    d.polygon(circle(mid - half - edge), fill=(0, 0, 0, 0))
    im.resize((256, 256), Image.LANCZOS).save(os.path.join(OUT_DIR, name))


def gradient(name, horizontal):
    """한쪽 끝이 진하고 반대쪽으로 부드럽게 옅어지는 띠(알파 = (1 − t)²). 256단계라 계단이 보이지 않는다."""
    n = 256
    t = np.linspace(0.0, 1.0, n)
    a = ((1.0 - t) ** 2 * 255).astype(np.uint8)
    arr = np.zeros((16, n, 4) if horizontal else (n, 16, 4), dtype=np.uint8)
    arr[:, :, 0:3] = (40, 20, 10)
    if horizontal:
        arr[:, :, 3] = a[None, :]
    else:
        arr[:, :, 3] = a[:, None]
    Image.fromarray(arr, "RGBA").save(os.path.join(OUT_DIR, name))


def rel_luminance(rgb):
    """WCAG 2.1 상대 휘도(0~1)."""
    vals = []
    for c in rgb:
        v = c / 255.0
        vals.append(v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4)
    return 0.2126 * vals[0] + 0.7152 * vals[1] + 0.0722 * vals[2]


def contrast_ratio(rgb1, rgb2):
    l1, l2 = rel_luminance(rgb1), rel_luminance(rgb2)
    hi, lo = max(l1, l2), min(l1, l2)
    return (hi + 0.05) / (lo + 0.05)


def check_center_contrast(name, arr, text_rgb, tint=1.0):
    h, w = arr.shape[:2]
    center = arr[int(h * 0.22):int(h * 0.78), int(w * 0.18):int(w * 0.82), :3].mean(axis=(0, 1))
    tinted = np.clip(center * np.array([tint, tint * 0.98, tint * 0.95]), 0, 255)
    ratio = contrast_ratio(tinted, text_rgb)
    print(f"  contrast {name} (tint={tint:.2f}): avgRGB={tuple(int(v) for v in tinted)} -> {ratio:.2f}:1")
    assert ratio >= 4.5, f"{name} contrast below 4.5:1 ({ratio:.2f}:1)"


def paint_sign_danger(d, S):
    """위험 표지: 둥근 모서리의 노란 세모(붉은 테두리) 안에 머리를 숙이고 달려드는 들소, 뒤에 흙먼지 두 덩이."""
    red, yellow = (204, 52, 34, 255), (250, 204, 58, 255)
    bison, shag, horn = (88, 54, 32, 255), (60, 38, 24, 255), (240, 230, 206, 255)
    tri = [(S * 0.5, S * 0.07), (S * 0.94, S * 0.89), (S * 0.06, S * 0.89)]
    d.polygon(tri, fill=red)
    for px, py in tri:  # 모서리를 둥글게.
        d.ellipse([px - S * 0.035, py - S * 0.035, px + S * 0.035, py + S * 0.035], fill=red)
    inner = [(S * 0.5, S * 0.2), (S * 0.83, S * 0.82), (S * 0.17, S * 0.82)]
    d.polygon(inner, fill=yellow)
    # 흙먼지(뒤쪽, 왼편).
    for cx, cy, r in ((0.27, 0.72, 0.045), (0.33, 0.66, 0.03)):
        d.ellipse([S * (cx - r), S * (cy - r), S * (cx + r), S * (cy + r)], fill=(196, 150, 96, 255))
    # 들소: 앞다리를 내뻗고 뒷다리를 차며 오른쪽으로 달려든다.
    d.polygon([(S * 0.36, S * 0.66), (S * 0.32, S * 0.78), (S * 0.37, S * 0.78), (S * 0.43, S * 0.68)], fill=shag)  # 뒷다리(뒤로 참)
    d.polygon([(S * 0.58, S * 0.66), (S * 0.66, S * 0.78), (S * 0.71, S * 0.77), (S * 0.64, S * 0.64)], fill=shag)  # 앞다리(앞으로)
    d.ellipse([S * 0.33, S * 0.52, S * 0.62, S * 0.71], fill=bison)       # 몸통
    d.ellipse([S * 0.46, S * 0.44, S * 0.66, S * 0.66], fill=shag)       # 어깨 혹
    d.ellipse([S * 0.58, S * 0.56, S * 0.73, S * 0.72], fill=shag)       # 숙인 머리
    d.line([(S * 0.66, S * 0.58), (S * 0.71, S * 0.52), (S * 0.69, S * 0.47)], fill=horn, width=int(S * 0.025), joint="curve")  # 뿔
    d.polygon([(S * 0.34, S * 0.57), (S * 0.27, S * 0.53), (S * 0.3, S * 0.6)], fill=shag)  # 꼬리
    d.ellipse([S * 0.655, S * 0.6, S * 0.675, S * 0.62], fill=(250, 244, 230, 255))   # 눈


def paint_sign_safe(d, S):
    """안전 표지: 둥근 네모 안에 하늘·해, 완만한 풀빛 언덕 두 겹, 가운데로 굽어 들어가는 모랫길, 앞의 새싹."""
    sky, sun = (190, 228, 236, 255), (252, 214, 80, 255)
    hill_far, hill_near, path, sprout = (150, 196, 96, 255), (112, 170, 70, 255), (236, 210, 156, 255), (84, 150, 56, 255)
    d.rounded_rectangle([S * 0.05, S * 0.05, S * 0.95, S * 0.95], radius=S * 0.16, fill=sky)
    d.ellipse([S * 0.62, S * 0.14, S * 0.84, S * 0.36], fill=sun)
    d.ellipse([S * -0.2, S * 0.42, S * 0.75, S * 1.1], fill=hill_far)
    d.ellipse([S * 0.3, S * 0.48, S * 1.25, S * 1.15], fill=hill_far)
    d.ellipse([S * -0.1, S * 0.6, S * 1.1, S * 1.4], fill=hill_near)
    # 굽은 길: 앞(아래 가운데)에서 넓게 시작해 언덕 너머로 가늘어진다.
    d.polygon([(S * 0.36, S * 0.95), (S * 0.64, S * 0.95), (S * 0.56, S * 0.8), (S * 0.6, S * 0.66), (S * 0.53, S * 0.55),
               (S * 0.5, S * 0.55), (S * 0.53, S * 0.66), (S * 0.46, S * 0.8)], fill=path)
    # 새싹 둘(길 양옆 앞쪽): 줄기와 잎 두 장.
    for cx in (0.22, 0.8):
        d.line([(S * cx, S * 0.9), (S * cx, S * 0.76)], fill=sprout, width=int(S * 0.025))
        d.ellipse([S * (cx - 0.09), S * 0.72, S * cx, S * 0.79], fill=sprout)
        d.ellipse([S * cx, S * 0.7, S * (cx + 0.09), S * 0.77], fill=sprout)
    # 둥근 네모 안쪽만 남기도록 바깥을 지운다(언덕 원이 밖으로 나간 부분).
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([S * 0.05, S * 0.05, S * 0.95, S * 0.95], radius=S * 0.16, fill=255)
    d._image.putalpha(Image.composite(d._image.split()[3], Image.new("L", (S, S), 0), mask))


def make_signs():
    outlined("sign_danger.png", paint_sign_danger, 256)
    outlined("sign_safe.png", paint_sign_safe, 256)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    # 밝은 판: 따뜻한 소나무 톤, 짙은 판: 차분한 훈제 월넛 톤(글자 대비 4.5:1 이상 넉넉히 확보).
    pl = plank("plank_light.png", (234, 200, 152), 11)
    pd = plank("plank_dark.png", (104, 68, 42), 12)
    bl = board("board_light.png", (232, 198, 150), 21)
    bd = board("board_dark.png", (102, 66, 40), 22)
    pp = paper("paper.png", 31)
    check_center_contrast("plank_light/INK", pl, INK, 0.93)
    check_center_contrast("board_light/INK", bl, INK, 0.93)
    check_center_contrast("plank_dark/CREAM", pd, CREAM, 1.05)
    check_center_contrast("board_dark/CREAM", bd, CREAM, 1.05)
    check_center_contrast("paper/INK", pp, INK, 1.00)
    rope("rope.png", 41)
    chain("chain.png")
    icon("heart.png", draw_heart(True))
    icon("heart_empty.png", draw_heart(False))
    icon("paw.png", draw_paw)
    icon("nail.png", draw_nail, 64)
    icon("flag.png", draw_flag)
    icon("hourglass.png", draw_hourglass)
    icon("key.png", draw_key)
    icon("monkey.png", draw_monkey)
    icon("icon_crack.png", draw_crack)
    icon("icon_rock.png", draw_rock)
    icon("icon_fire.png", draw_fire)
    icon("icon_river.png", draw_river)
    icon("arrow.png", draw_arrow)
    outlined("animal_gazelle.png", paint_gazelle)
    outlined("animal_bison.png", paint_bison)
    outlined("animal_elephant.png", paint_elephant)
    outlined("animal_hippo.png", paint_hippo)
    outlined("rabbit.png", paint_rabbit(False))
    outlined("rabbit_oops.png", paint_rabbit(True))
    outlined("monkey_guide.png", paint_monkey(False))
    outlined("monkey_oops.png", paint_monkey(True))
    speech_tail("speech_tail.png")
    bubble("bubble.png")
    outlined("baby_gazelle_cry.png", paint_baby_gazelle(True))
    outlined("baby_gazelle_smile.png", paint_baby_gazelle(False))
    outlined("baby_bison_cry.png", paint_baby_bison(True))
    outlined("baby_bison_smile.png", paint_baby_bison(False))
    outlined("baby_elephant_cry.png", paint_baby_elephant(True))
    outlined("baby_elephant_smile.png", paint_baby_elephant(False))
    outlined("baby_hippo_cry.png", paint_baby_hippo(True))
    outlined("baby_hippo_smile.png", paint_baby_hippo(False))
    # 새 5종(V6): UiImage 끝에 붙는다(사자·얼룩말·기린·코뿔소·미어캣 순서, 우는 얼굴·웃는 얼굴).
    for kind, paint_fn in (("lion", paint_baby_lion), ("zebra", paint_baby_zebra), ("giraffe", paint_baby_giraffe),
                           ("rhino", paint_baby_rhino), ("meerkat", paint_baby_meerkat)):
        outlined("baby_%s_cry.png" % kind, paint_fn(True))
        outlined("baby_%s_smile.png" % kind, paint_fn(False))
    outlined("check.png", paint_check, 64)
    outlined("mouse.png", paint_mouse, 64)
    outlined("dot.png", paint_dot, 64)
    ring("ring.png")
    aim_ring("aim_ring.png", 0.05, 51)
    aim_ring("aim_ring_thin.png", 0.022, 52)
    gradient("shade_v.png", False)
    gradient("shade_h.png", True)
    make_signs()
    outlined("speaker.png", paint_speaker)  # V7: UiImage 끝(Speaker).
    print("saved to", OUT_DIR)


if __name__ == "__main__":
    main()
