"""하늘·빛 텍스처를 만든다. 실행: python tools/make_sky_textures.py

만드는 파일(assets/textures/sky/, 모두 RGBA PNG — 게임은 stb_image로 읽는다):
 - sky_gradient.png  16×256   하늘 그라데이션. 색은 흰색이고 알파만 바뀐다(위 = 1, 지평선 = 0).
                              게임이 위쪽 하늘색으로 물들여 지평선 색(화면 지우는 색) 위에 덮는다.
 - clouds.png        512×128  연기·구름 띠. 가로로 이음매 없이 반복되고 위·아래 가장자리는 투명하다.
 - sun.png           128×128  해: 밝은 원반 + 둘레의 부드러운 빛무리.
 - moon.png          128×128  달: 흐린 무늬가 있는 원반 + 옅은 빛무리.
 - shadow.png        64×64    둥근 그림자: 검은색, 가운데가 진하고 가장자리로 갈수록 투명하다(알파 = (1 - r²)^0.9).
 - beam.png          64×256   출구의 빛기둥: 가운데가 밝고 양옆·위로 갈수록 투명하다. 세로 줄무늬가 조금 있다.

모든 무늬는 코드로 그린다(외부 이미지 없음). numpy와 Pillow를 쓴다.
PNG는 첫 행이 그림의 위쪽이다. 게임은 stbi_set_flip_vertically_on_load(1)로 읽으므로 v = 1이 그림의 위쪽이 된다.
"""
import math
import os

import numpy as np
from PIL import Image

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "textures", "sky")
rng = np.random.default_rng(41)


def save(name, rgba):
    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, name)
    Image.fromarray(np.clip(rgba * 255.0 + 0.5, 0, 255).astype(np.uint8), "RGBA").save(path)
    print("wrote", path)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def value_noise_1d(n, size, periodic=True):
    """주기 n칸의 값 잡음을 size 길이로 부드럽게 보간한다(끝이 처음과 이어진다)."""
    grid = rng.random(n)
    x = np.arange(size) / size * n
    i0 = np.floor(x).astype(int) % n
    i1 = (i0 + 1) % n
    f = x - np.floor(x)
    f = f * f * (3 - 2 * f)
    return grid[i0] * (1 - f) + grid[i1] * f


def value_noise_2d(nx, ny, width, height):
    """가로 nx칸·세로 ny칸 격자의 값 잡음(가로 방향은 이음매 없이 되감는다)."""
    grid = rng.random((ny + 1, nx))
    x = np.arange(width) / width * nx
    y = np.arange(height) / height * ny
    x0 = np.floor(x).astype(int) % nx
    x1 = (x0 + 1) % nx
    y0 = np.floor(y).astype(int)
    y1 = np.minimum(y0 + 1, ny)
    fx = x - np.floor(x)
    fy = y - np.floor(y)
    fx = fx * fx * (3 - 2 * fx)
    fy = fy * fy * (3 - 2 * fy)
    top = grid[y0][:, x0] * (1 - fx) + grid[y0][:, x1] * fx
    bottom = grid[y1][:, x0] * (1 - fx) + grid[y1][:, x1] * fx
    return top * (1 - fy[:, None]) + bottom * fy[:, None]


# ── 하늘 그라데이션: 행 0(위) 알파 1 → 아래로 갈수록 0. 지평선 근처는 넓게 비워 둔다. ──
h = 256
v = 1.0 - (np.arange(h) + 0.5) / h            # 1 = 위, 0 = 아래(게임의 v와 같다)
alpha = smoothstep(0.05, 0.85, v) ** 0.85
sky = np.ones((h, 16, 4))
sky[:, :, 3] = alpha[:, None]
save("sky_gradient.png", sky)

# ── 구름·연기 띠: 잡음 세 겹을 더하고, 띠 가운데가 두껍고 위·아래로 얇아지게 한다. ──
w, h = 512, 128
noise = (value_noise_2d(8, 3, w, h) * 0.55 + value_noise_2d(24, 6, w, h) * 0.3 + value_noise_2d(64, 12, w, h) * 0.15)
yy = (np.arange(h) + 0.5) / h
profile = np.exp(-((yy - 0.55) / 0.22) ** 2)  # 띠의 세로 모양(조금 아래로 처진 가운데).
density = np.clip((noise - 0.42) * 2.6, 0.0, 1.0) * profile[:, None]
shade = 0.78 + 0.22 * (1.0 - yy)[:, None]      # 위쪽이 밝고 아래쪽이 어둡다(빛이 위에서).
clouds = np.zeros((h, w, 4))
clouds[:, :, 0] = shade
clouds[:, :, 1] = shade
clouds[:, :, 2] = shade
clouds[:, :, 3] = density
save("clouds.png", clouds)

# ── 해: 가운데 원반(반지름 0.32)은 불투명, 바깥 빛무리는 거리의 제곱으로 옅어진다. ──
n = 128
c = (np.arange(n) + 0.5) / n * 2.0 - 1.0
xx, yy = np.meshgrid(c, c)
r = np.sqrt(xx * xx + yy * yy)
disc = 1.0 - smoothstep(0.28, 0.33, r)
glow = np.clip(1.0 - r, 0.0, 1.0) ** 2.2 * 0.55
sun = np.ones((n, n, 4))
sun[:, :, 1] = 1.0 - 0.08 * (1.0 - disc)       # 빛무리는 조금 더 따뜻하게.
sun[:, :, 2] = 1.0 - 0.25 * (1.0 - disc)
sun[:, :, 3] = np.maximum(disc, glow)
save("sun.png", sun)

# ── 달: 원반 안에 흐린 얼룩(바다)과 작은 구덩이, 둘레에 옅은 빛무리. ──
spots = value_noise_2d(6, 6, n, n)
moon = np.ones((n, n, 4))
disc = 1.0 - smoothstep(0.30, 0.34, r)
tone = 0.92 - np.clip(spots - 0.55, 0.0, 1.0) * 0.9
for _ in range(9):  # 작은 구덩이.
    cx, cy, cr = rng.uniform(-0.22, 0.22), rng.uniform(-0.22, 0.22), rng.uniform(0.02, 0.05)
    d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    tone = tone - 0.12 * (1.0 - smoothstep(cr * 0.6, cr, d))
glow = np.clip(1.0 - r, 0.0, 1.0) ** 3.0 * 0.35
moon[:, :, 0] = np.where(disc > 0.01, tone * 0.95, 0.85)
moon[:, :, 1] = np.where(disc > 0.01, tone * 0.97, 0.9)
moon[:, :, 2] = np.where(disc > 0.01, tone, 1.0)
moon[:, :, 3] = np.maximum(disc, glow)
save("moon.png", moon)

# ── 둥근 그림자: 검은색, 알파 = (1 - r²)^0.9. 진한 부분이 넓고 가장자리는 0으로 끝난다. ──
n = 64
c = (np.arange(n) + 0.5) / n * 2.0 - 1.0
xx, yy = np.meshgrid(c, c)
r2 = np.clip(xx * xx + yy * yy, 0.0, 1.0)
shadow = np.zeros((n, n, 4))
shadow[:, :, 3] = (1.0 - r2) ** 0.9
save("shadow.png", shadow)

# ── 출구 빛기둥: 가로는 가운데가 밝은 종 모양, 세로는 바닥이 밝고 위로 옅어진다. 세로 줄무늬를 조금 섞는다. ──
w, h = 64, 256
x = (np.arange(w) + 0.5) / w * 2.0 - 1.0
y = 1.0 - (np.arange(h) + 0.5) / h               # 1 = 위, 0 = 아래
across = np.cos(np.clip(np.abs(x), 0.0, 1.0) * math.pi * 0.5) ** 1.5
streak = 0.8 + 0.2 * value_noise_1d(9, w)
up = (1.0 - y) ** 1.3 * smoothstep(0.0, 0.06, y)   # 바닥 바로 위에서 가장 밝고 위로 사라진다.
beam = np.ones((h, w, 4))
beam[:, :, 3] = up[:, None] * (across * streak)[None, :]
save("beam.png", beam)
