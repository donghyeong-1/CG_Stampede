"""절벽·동물·장애물용 이음매 없는(tileable) 월드 텍스처를 절차적으로 만든다.

실행: python tools/make_world_textures.py

용도:
 - 이미지 생성 도구(image-generator)의 서버 용량 부족(HTTP 503)으로 생성하지 못한
   절벽 3종(assets/textures/world/wall_*.png)과 모델·장애물 텍스처를 코드로 만든다.
 - 모든 텍스처는 셰이더에서 `objectColor * texel.rgb`로 곱해지므로,
   기존 조명과 WallTheme 명암이 어두워지지 않게 평균 휘도를 ~222~228/255(0.87~0.89)로 맞춘다.
 - 모든 격자·셀 좌표는 타일 크기에서 되감기(modulo)하므로 사방 이음매가 0에 가깝다.
 - 블록·손그림 양식에 맞게 사진 같은 세밀한 잡음을 피하고 큼직하고 단순한 면·지층·금을 쓴다.
"""
import os
import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "assets", "textures", "world")
CHECK_DIR = os.path.join(ROOT, "build", "tile_check")


def smoothstep(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def tile_value_noise(h, w, cy, cx, rng):
    """사방으로 이어지는(periodic) 2차원 값 잡음(0~1)."""
    grid = rng.random((cy, cx))
    y = np.linspace(0.0, cy, h, endpoint=False)
    x = np.linspace(0.0, cx, w, endpoint=False)
    yi = np.floor(y).astype(int)
    xi = np.floor(x).astype(int)
    fy = smoothstep(y - yi)[:, None]
    fx = smoothstep(x - xi)[None, :]
    y0 = yi % cy
    y1 = (yi + 1) % cy
    x0 = xi % cx
    x1 = (xi + 1) % cx
    top = grid[y0[:, None], x0[None, :]] * (1.0 - fx) + grid[y0[:, None], x1[None, :]] * fx
    bot = grid[y1[:, None], x0[None, :]] * (1.0 - fx) + grid[y1[:, None], x1[None, :]] * fx
    return top * (1.0 - fy) + bot * fy


def tile_voronoi(h, w, cy, cx, rng, jitter=0.78, warp_y=None, warp_x=None):
    """사방으로 이어지는(periodic) 보로노이 셀: (경계 거리 d2-d1, 셀 고유 값 0~1) 반환."""
    px = rng.random((cy, cx)) * jitter + (1.0 - jitter) * 0.5
    py = rng.random((cy, cx)) * jitter + (1.0 - jitter) * 0.5
    tones = rng.random((cy, cx))

    yy = np.linspace(0.0, cy, h, endpoint=False)[:, None]
    xx = np.linspace(0.0, cx, w, endpoint=False)[None, :]
    if warp_y is not None:
        yy = (yy + warp_y) % cy
    if warp_x is not None:
        xx = (xx + warp_x) % cx

    cy_i = np.floor(yy).astype(int)
    cx_i = np.floor(xx).astype(int)
    d1 = np.full((h, w), 1e9, dtype=float)
    d2 = np.full((h, w), 1e9, dtype=float)
    cell_tone = np.zeros((h, w), dtype=float)

    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            gy = cy_i + dy
            gx = cx_i + dx
            my = gy % cy
            mx = gx % cx
            fx = gx + px[my, mx] - xx
            fy = gy + py[my, mx] - yy
            dist = np.sqrt(fx * fx + fy * fy)
            closer = dist < d1
            d2 = np.where(closer, d1, np.minimum(d2, dist))
            d1 = np.where(closer, dist, d1)
            cell_tone = np.where(closer, tones[my, mx], cell_tone)
    return d2 - d1, cell_tone


def luminance(arr):
    return 0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1] + 0.0722 * arr[:, :, 2]


def normalize_multiply(arr, target_lum=224.0):
    """objectColor 곱셈용 고명도(평균 휘도 target_lum)로 맞춘다."""
    cur = float(luminance(np.clip(arr, 0, 255)).mean())
    if cur > 1e-3:
        arr = arr * (target_lum / cur)
    return np.clip(arr, 0.0, 255.0)


def save_tex(arr, name, make_check=True):
    os.makedirs(OUT_DIR, exist_ok=True)
    u8 = np.clip(np.round(arr), 0, 255).astype(np.uint8)
    im = Image.fromarray(u8, "RGB")
    # 손그림 느낌의 매끄러운 가장자리를 위해 아주 미세한 안티앨리어싱
    path = os.path.join(OUT_DIR, name)
    im.save(path, "PNG")
    lum = luminance(u8.astype(float))
    lr = float(np.abs(u8[:, 0, :].astype(float) - u8[:, -1, :].astype(float)).mean())
    tb = float(np.abs(u8[0, :, :].astype(float) - u8[-1, :, :].astype(float)).mean())
    print(f"  [ok] {name:20s} {u8.shape[1]}x{u8.shape[0]} lum={lum.mean():5.1f} std={lum.std():4.1f} seam=({lr:.1f},{tb:.1f})")
    if make_check:
        os.makedirs(CHECK_DIR, exist_ok=True)
        sz = u8.shape[0]
        tile2 = Image.new("RGB", (sz * 2, sz * 2))
        for ty in range(2):
            for tx in range(2):
                tile2.paste(im, (tx * sz, ty * sz))
        tile2.resize((512, 512), Image.LANCZOS).save(os.path.join(CHECK_DIR, os.path.splitext(name)[0] + "_2x2.png"))


def make_wall_canyon(size=512, seed=101):
    """붉은 사암 층(스테이지 1·훈련장): 큼직한 수평 퇴적 지층 띠 + 완만한 절리 금."""
    rng = np.random.default_rng(seed)
    y = np.linspace(0.0, 1.0, size, endpoint=False)[:, None]
    # 수평 지층 경계를 부드럽게 흔드는 주기적 파동
    wave = (tile_value_noise(size, size, 2, 4, rng) - 0.5) * 0.09 + (tile_value_noise(size, size, 4, 8, rng) - 0.5) * 0.035
    strata_y = (y + wave) % 1.0
    # 7개 수평 지층 띠(층마다 뚜렷하지만 과하지 않은 밝기·따뜻함 차이)
    band_count = 7
    band_pos = strata_y * band_count
    band_idx = np.floor(band_pos).astype(int) % band_count
    band_frac = band_pos - np.floor(band_pos)
    band_tones = np.array([1.04, 0.94, 1.00, 0.89, 1.06, 0.96, 0.92])
    band_warm = np.array([0.02, -0.01, 0.01, -0.02, 0.03, 0.00, -0.015])
    tone = band_tones[band_idx]
    warm = band_warm[band_idx]
    # 지층 경계선(수평 틈)과 경계 바로 위 옅은 하이라이트
    seam_dist = np.minimum(band_frac, 1.0 - band_frac)
    strata_line = 1.0 - (1.0 - smoothstep(seam_dist / 0.065)) * 0.22
    ledge_hi = smoothstep(np.clip(1.0 - np.abs(band_frac - 0.11) / 0.08, 0.0, 1.0)) * 0.045

    # 큼직한 바위 블록 절리(가로로 긴 보로노이)
    wx = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.35
    wy = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.25
    edge, c_tone = tile_voronoi(size, size, 4, 3, rng, jitter=0.72, warp_y=wy, warp_x=wx)
    crack = 1.0 - (1.0 - smoothstep(edge / 0.045)) * 0.16
    block_var = (c_tone - 0.5) * 0.08
    paint = (tile_value_noise(size, size, 6, 12, rng) - 0.5) * 0.055

    shade = (tone + block_var + paint + ledge_hi) * strata_line * crack
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = (232 + warm * 240) * shade
    arr[:, :, 1] = (220 + warm * 80) * shade
    arr[:, :, 2] = (206 - warm * 140) * shade
    save_tex(normalize_multiply(arr, 224.0), "wall_canyon.png")


def make_wall_forest(size=512, seed=202):
    """숯빛 바위(스테이지 2): 큼직한 각진 암반 면 + 선명한 바위 금 + 그을린 얼룩."""
    rng = np.random.default_rng(seed)
    wx = (tile_value_noise(size, size, 5, 5, rng) - 0.5) * 0.42
    wy = (tile_value_noise(size, size, 5, 5, rng) - 0.5) * 0.42
    edge, c_tone = tile_voronoi(size, size, 4, 4, rng, jitter=0.76, warp_y=wy, warp_x=wx)
    # 큼직한 각진 돌 면 + 베벨 느낌의 가장자리 하이라이트
    crack = 1.0 - (1.0 - smoothstep(edge / 0.055)) * 0.26
    rim = smoothstep(np.clip(1.0 - np.abs(edge - 0.08) / 0.05, 0.0, 1.0)) * 0.045
    facet = 0.90 + c_tone * 0.18
    # 그을린 얼룩(넓고 부드러운 어두운 패치)
    soot = smoothstep((tile_value_noise(size, size, 3, 3, rng) - 0.48) * 2.2) * 0.11
    broad = (tile_value_noise(size, size, 8, 8, rng) - 0.5) * 0.055
    shade = (facet + broad + rim - soot) * crack
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 226 * shade
    arr[:, :, 1] = 224 * shade
    arr[:, :, 2] = 226 * shade
    save_tex(normalize_multiply(arr, 226.0), "wall_forest.png")


def make_wall_river(size=512, seed=303):
    """이끼 낀 젖은 바위(스테이지 3): 둥근 강가 암석 덩어리 + 부드러운 이끼 패치 + 세로 물자국."""
    rng = np.random.default_rng(seed)
    wx = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.45
    wy = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.35
    edge, c_tone = tile_voronoi(size, size, 4, 4, rng, jitter=0.80, warp_y=wy, warp_x=wx)
    crack = 1.0 - (1.0 - smoothstep(edge / 0.06)) * 0.22
    rock_shade = (0.91 + c_tone * 0.16 + (tile_value_noise(size, size, 6, 6, rng) - 0.5) * 0.06) * crack

    # 세로로 흐르는 은은한 젖은 물자국(가로 주기 8, 세로 주기 2)
    streak = smoothstep((tile_value_noise(size, size, 2, 10, rng) - 0.52) * 2.4) * 0.10
    rock_shade *= (1.0 - streak)

    # 부드러운 연이끼 패치(바위 틈과 넓은 덩어리 위쪽)
    moss_noise = tile_value_noise(size, size, 3, 4, rng) * 0.65 + tile_value_noise(size, size, 7, 7, rng) * 0.35
    moss_mask = smoothstep((moss_noise - 0.56) * 3.8)
    # 틈 주변에도 이끼가 살짝 낀다
    moss_mask = np.clip(moss_mask + (1.0 - smoothstep(edge / 0.11)) * 0.25 * smoothstep((moss_noise - 0.42) * 3.0), 0.0, 0.78)

    # 바위 색(밝은 따뜻한 회색)과 이끼 색(밝은 연이끼 초록 — wallColor와 곱해도 자연스러운 이끼색 유지)
    r_rock, g_rock, b_rock = 230 * rock_shade, 226 * rock_shade, 218 * rock_shade
    r_moss, g_moss, b_moss = 178 * rock_shade, 238 * rock_shade, 166 * rock_shade
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = r_rock * (1.0 - moss_mask) + r_moss * moss_mask
    arr[:, :, 1] = g_rock * (1.0 - moss_mask) + g_moss * moss_mask
    arr[:, :, 2] = b_rock * (1.0 - moss_mask) + b_moss * moss_mask
    save_tex(normalize_multiply(arr, 224.0), "wall_river.png")


def make_coat_gazelle(size=256, seed=401):
    """가젤 몸통 털: 가로로 흐르는 짧은 털결과 옆구리 부드러운 투톤 띠."""
    rng = np.random.default_rng(seed)
    y = np.linspace(0.0, 1.0, size, endpoint=False)[:, None]
    # 옆구리를 따라 흐르는 완만한 밝기 띠 + 가로로 긴 부드러운 털 결
    fur_broad = (tile_value_noise(size, size, 12, 4, rng) - 0.5) * 0.11
    fur_fine = (tile_value_noise(size, size, 28, 8, rng) - 0.5) * 0.06
    stripe = np.sin(y * 2.0 * np.pi * 2.0) * 0.055
    shade = 0.96 + fur_broad + fur_fine + stripe
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 236 * shade
    arr[:, :, 1] = 230 * shade
    arr[:, :, 2] = 220 * shade
    save_tex(normalize_multiply(arr, 232.0), "coat_gazelle.png")


def make_coat_bison(size=256, seed=402):
    """들소 곱슬 털: 뭉실뭉실한 곱슬 털 덩어리(밤 대비 보존을 위해 높은 평균 밝기 유지)."""
    rng = np.random.default_rng(seed)
    wx = (tile_value_noise(size, size, 6, 6, rng) - 0.5) * 0.55
    wy = (tile_value_noise(size, size, 6, 6, rng) - 0.5) * 0.55
    edge, c_tone = tile_voronoi(size, size, 7, 7, rng, jitter=0.82, warp_y=wy, warp_x=wx)
    tuft = smoothstep(edge / 0.16)
    curl = 0.89 + 0.11 * tuft + (c_tone - 0.5) * 0.09
    soft = (tile_value_noise(size, size, 14, 14, rng) - 0.5) * 0.045
    shade = curl + soft
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 236 * shade
    arr[:, :, 1] = 234 * shade
    arr[:, :, 2] = 230 * shade
    save_tex(normalize_multiply(arr, 236.0), "coat_bison.png")


def make_coat_elephant(size=256, seed=403):
    """코끼리 주름 가죽: 격자 느낌 없이 완만하게 휘어진 유기적 주름선과 매트한 가죽 패치."""
    rng = np.random.default_rng(seed)
    # 큼직하고 납작한(가로로 긴) 불규칙 보로노이 + 완만한 주름 띠로 자연스러운 가죽 주름 표현
    wx = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.50
    wy = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.35
    edge, c_tone = tile_voronoi(size, size, 6, 3, rng, jitter=0.78, warp_y=wy, warp_x=wx)
    wrinkle = 1.0 - (1.0 - smoothstep(edge / 0.085)) * 0.16
    # 가죽 표면의 넓은 명암 얼룩
    skin = 0.94 + (c_tone - 0.5) * 0.07 + (tile_value_noise(size, size, 5, 5, rng) - 0.5) * 0.08
    shade = skin * wrinkle
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 230 * shade
    arr[:, :, 1] = 230 * shade
    arr[:, :, 2] = 232 * shade
    save_tex(normalize_multiply(arr, 232.0), "coat_elephant.png")


def make_coat_hippo(size=256, seed=404):
    """하마 매끈한 가죽: 낮은 대비의 부드럽고 촉촉한 넓은 피부 얼룩."""
    rng = np.random.default_rng(seed)
    mottle = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.08 + (tile_value_noise(size, size, 8, 8, rng) - 0.5) * 0.04
    sheen = smoothstep((tile_value_noise(size, size, 3, 3, rng) - 0.62) * 3.0) * 0.05
    shade = 0.98 + mottle + sheen
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 236 * shade
    arr[:, :, 1] = 234 * shade
    arr[:, :, 2] = 238 * shade
    save_tex(normalize_multiply(arr, 238.0), "coat_hippo.png")


def make_rock_obstacle(size=256, seed=405):
    """바위 장벽: 큼직한 각진 돌덩이 면과 굵은 균열 금."""
    rng = np.random.default_rng(seed)
    wx = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.35
    wy = (tile_value_noise(size, size, 4, 4, rng) - 0.5) * 0.35
    edge, c_tone = tile_voronoi(size, size, 4, 4, rng, jitter=0.78, warp_y=wy, warp_x=wx)
    crack = 1.0 - (1.0 - smoothstep(edge / 0.065)) * 0.28
    rim = smoothstep(np.clip(1.0 - np.abs(edge - 0.09) / 0.05, 0.0, 1.0)) * 0.05
    facet = 0.90 + c_tone * 0.18 + (tile_value_noise(size, size, 8, 8, rng) - 0.5) * 0.05
    shade = (facet + rim) * crack
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 228 * shade
    arr[:, :, 1] = 228 * shade
    arr[:, :, 2] = 230 * shade
    save_tex(normalize_multiply(arr, 230.0), "rock_obstacle.png")


def make_log_bark(size=256, seed=406):
    """통나무 껍질과 숯: 가로로 긴 나무결 홈과 그을린 숯 자국(밤 대비 유지)."""
    rng = np.random.default_rng(seed)
    y = np.linspace(0.0, 1.0, size, endpoint=False)[:, None]
    wob = (tile_value_noise(size, size, 3, 6, rng) - 0.5) * 0.06
    ridges = np.abs(np.sin((y + wob) * np.pi * 8.0))
    groove = 1.0 - (1.0 - smoothstep(ridges / 0.24)) * 0.22
    fiber = (tile_value_noise(size, size, 16, 4, rng) - 0.5) * 0.10
    char = smoothstep((tile_value_noise(size, size, 4, 6, rng) - 0.62) * 2.8) * 0.14
    shade = (0.98 + fiber - char) * groove
    arr = np.zeros((size, size, 3), dtype=float)
    arr[:, :, 0] = 234 * shade
    arr[:, :, 1] = 226 * shade
    arr[:, :, 2] = 216 * shade
    save_tex(normalize_multiply(arr, 230.0), "log_bark.png")


def main():
    print("== Generating procedural wall textures ==")
    make_wall_canyon()
    make_wall_forest()
    make_wall_river()
    print("== Generating procedural animal & obstacle textures ==")
    make_coat_gazelle()
    make_coat_bison()
    make_coat_elephant()
    make_coat_hippo()
    make_rock_obstacle()
    make_log_bark()


if __name__ == "__main__":
    main()
