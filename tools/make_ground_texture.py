"""바닥·물 텍스처를 만든다. 실행: python tools/make_ground_texture.py

만드는 파일(assets/textures/, 모두 256×256 24비트 BMP — stb_image가 읽는다):
 - ground.bmp       바닥 0번: 갈라진 마른 흙(스테이지 1·훈련장)
 - ground_ash.bmp   바닥 1번: 재 덮인 땅, 군데군데 숯과 불씨(스테이지 2 잿빛 숲)
 - ground_grass.bmp 바닥 2번: 젖은 풀밭과 진흙(스테이지 3 강기슭)
 - water.bmp        강물: 푸른 물빛과 밝은 물결 무늬(반투명 물 평면에 입힌다)

무늬는 코드로 그린다(외부 이미지·라이브러리 없음).
 - 셀 무늬(보로노이): 가장 가까운 두 점까지의 거리 차가 작은 곳이 갈라진 틈(흙) 또는 물결선(물)이 된다.
 - 값 잡음(value noise) 여러 겹: 얼룩·자갈·풀 결.
가로·세로 모두 이어지도록(타일링) 모든 격자를 텍스처 크기에서 되감는다.
ground.bmp는 예전 스크립트와 같은 난수 순서로 만들어 같은 그림이 나온다.
"""
import math
import os
import random
import struct

SIZE = 256
OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "textures")


def lattice(n):
    return [[random.random() for _ in range(n)] for _ in range(n)]


def value_noise(grid, u, v):
    """격자 값을 부드럽게 보간한다. u, v는 0~1이며 격자 끝에서 처음으로 되감긴다."""
    n = len(grid)
    x, y = u * n, v * n
    x0, y0 = int(x) % n, int(y) % n
    x1, y1 = (x0 + 1) % n, (y0 + 1) % n
    fx, fy = x - int(x), y - int(y)
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    top = grid[y0][x0] * (1 - fx) + grid[y0][x1] * fx
    bottom = grid[y1][x0] * (1 - fx) + grid[y1][x1] * fx
    return top * (1 - fy) + bottom * fy


def make_cells(cells, tone_range):
    points = [[(random.random(), random.random()) for _ in range(cells)] for _ in range(cells)]
    tones = [[random.uniform(-tone_range, tone_range) for _ in range(cells)] for _ in range(cells)]
    return points, tones


def cracked(points, tones, u, v):
    """(셀 경계까지의 거리, 셀 고유 색조)를 돌려준다."""
    cells = len(points)
    x, y = u * cells, v * cells
    cx, cy = int(x), int(y)
    nearest, second, tone = 9.0, 9.0, 0.0
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            gx, gy = cx + dx, cy + dy
            px, py = points[gy % cells][gx % cells]
            d = math.hypot(gx + px - x, gy + py - y)
            if d < nearest:
                nearest, second, tone = d, nearest, tones[gy % cells][gx % cells]
            elif d < second:
                second = d
    return second - nearest, tone


def layered(layers, u, v):
    return sum(value_noise(grid, u, v) * weight for grid, weight in layers)


def write_bmp(name, color_at):
    """color_at(u, v) → (r, g, b) 0~1 을 SIZE×SIZE로 칠해 BMP로 저장한다. 행은 아래부터가 아니라 j 순서 그대로 쓴다."""
    rows = []
    for j in range(SIZE):
        row = bytearray()
        for i in range(SIZE):
            r, g, b = color_at(i / SIZE, j / SIZE)
            row += bytes(int(max(0.0, min(1.0, c)) * 255) for c in (b, g, r))  # BMP는 BGR 순서.
        rows.append(bytes(row))
    path = os.path.join(OUT_DIR, name)
    os.makedirs(OUT_DIR, exist_ok=True)
    pixels = b"".join(rows)  # 256×3바이트는 4의 배수라 행 채움이 필요 없다.
    with open(path, "wb") as file:
        file.write(b"BM" + struct.pack("<IHHI", 54 + len(pixels), 0, 0, 54))
        file.write(struct.pack("<IiiHHIIiiII", 40, SIZE, SIZE, 1, 24, 0, len(pixels), 2835, 2835, 0, 0))
        file.write(pixels)
    print("wrote", path)


# ── 0번: 갈라진 마른 흙(예전 스크립트와 같은 순서로 난수를 쓴다) ──
random.seed(7)
dirt_points, dirt_tones = make_cells(6, 0.06)
dirt_layers = [(lattice(4), 0.5), (lattice(16), 0.3), (lattice(64), 0.2)]


def dirt(u, v):
    edge, tone = cracked(dirt_points, dirt_tones, u, v)
    shade = 0.78 + (layered(dirt_layers, u, v) - 0.5) * 0.4 + tone
    shade *= 0.45 + 0.55 * min(1.0, edge / 0.07)  # 틈 가까이는 어둡게.
    return 0.80 * shade, 0.60 * shade, 0.42 * shade  # 붉은 기가 도는 마른 흙색.


# ── 1번: 재 덮인 땅 ──
random.seed(11)
ash_points, ash_tones = make_cells(5, 0.05)
ash_layers = [(lattice(4), 0.45), (lattice(16), 0.35), (lattice(64), 0.2)]
ash_char = lattice(8)    # 숯 얼룩.
ash_ember = lattice(32)  # 작은 불씨.


def ash(u, v):
    edge, tone = cracked(ash_points, ash_tones, u, v)
    shade = 0.72 + (layered(ash_layers, u, v) - 0.5) * 0.45 + tone
    shade *= 0.6 + 0.4 * min(1.0, edge / 0.05)
    r, g, b = 0.54 * shade, 0.50 * shade, 0.43 * shade  # 따뜻한 잿빛(푸른 달빛 아래에서도 회색 동물과 색이 갈리게).
    char = max(0.0, value_noise(ash_char, u, v) - 0.55) * 2.5  # 검게 탄 자리.
    r, g, b = (c * (1.0 - 0.75 * min(1.0, char)) for c in (r, g, b))
    ember = max(0.0, value_noise(ash_ember, u, v) - 0.84) * 5.0  # 드문드문 달아오른 불씨.
    return r + ember * 0.9, g + ember * 0.3, b


# ── 2번: 젖은 풀밭 ──
random.seed(23)
grass_layers = [(lattice(4), 0.4), (lattice(16), 0.35), (lattice(64), 0.25)]
grass_blade = lattice(128)  # 가는 풀 결.
grass_mud = lattice(6)      # 진흙 웅덩이.


def grass(u, v):
    base = layered(grass_layers, u, v)
    blade = value_noise(grass_blade, u, v)
    shade = 0.75 + (base - 0.5) * 0.5 + (blade - 0.5) * 0.35
    r, g, b = 0.29 * shade, 0.44 * shade, 0.22 * shade  # 짙은 풀색.
    mud = min(1.0, max(0.0, value_noise(grass_mud, u, v) - 0.6) * 4.0)  # 진흙 섞기.
    mr, mg, mb = 0.36 * shade, 0.30 * shade, 0.22 * shade
    r, g, b = r + (mr - r) * mud, g + (mg - g) * mud, b + (mb - b) * mud
    wet = max(0.0, mud - 0.7) * 0.6  # 웅덩이 가운데는 물기로 하늘빛이 비친다.
    return r + wet * 0.1, g + wet * 0.2, b + wet * 0.35


# ── 물 ──
random.seed(31)
water_points, water_tones = make_cells(5, 0.03)
water_layers = [(lattice(4), 0.6), (lattice(16), 0.4)]


def water(u, v):
    edge, tone = cracked(water_points, water_tones, u, v)
    depth = 0.8 + (layered(water_layers, u, v) - 0.5) * 0.4 + tone
    r, g, b = 0.16 * depth, 0.42 * depth, 0.58 * depth  # 푸른 물빛.
    ripple = max(0.0, 1.0 - edge / 0.06) ** 2 * 0.45  # 셀 경계를 밝은 물결선으로.
    return r + ripple * 0.7, g + ripple * 0.8, b + ripple * 0.8


write_bmp("ground.bmp", dirt)
write_bmp("ground_ash.bmp", ash)
write_bmp("ground_grass.bmp", grass)
write_bmp("water.bmp", water)
