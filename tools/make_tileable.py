"""생성된 원본 질감(assets/textures/source/)을 이음매 없는(tileable) 게임용 텍스처로 후처리한다.

실행: python tools/make_tileable.py

처리 순서:
 1) 원본 이미지를 정사각형(target_size × target_size)으로 LANCZOS 축소한다.
 2) 사방 이음매 제거(half-shift + 부드러운 십자 마스크 혼합):
    - 원본을 가로·세로 절반(N/2) 밀어 원래 경계가 정중앙으로 오게 만든다.
    - 중앙 십자 이음매 띠(폭 blend_ratio)를 원본의 중심부에서 가져온 픽셀로 smoothstep 혼합해
      사방 경계가 픽셀 단위로 정확히 이어지게 만든다.
    - 이미 이음매가 거의 없는 이미지도 경계 불연속(seam error)이 0에 가깝게 정리된다.
 3) 밝기·대비 맞춤:
    - 바닥 텍스처(ground*.bmp)는 기존 바닥의 평균 밝기(±10% 이내)와 낮은 대비에 맞춘다.
    - 절벽·모델 텍스처(objectColor와 곱하는 용도)는 평균 밝기를 ~0.88(224/255)로 정규화해
      기존 조명·WallTheme 명암이 어두워지지 않게 유지한다.
 4) 2×2 타일 미리보기 시트를 build/tile_check/에 저장해 이음매를 눈으로 검증한다.
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.join(ROOT, "assets", "textures", "source")
TEX_DIR = os.path.join(ROOT, "assets", "textures")
WORLD_DIR = os.path.join(TEX_DIR, "world")
CHECK_DIR = os.path.join(ROOT, "build", "tile_check")


def smoothstep(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def make_seamless(arr, blend_ratio=0.16, mode="both"):
    """half-shift + 중앙 십자 혼합으로 사방(또는 가로만) 이음매를 제거한다."""
    h, w = arr.shape[:2]
    # 1) 중앙으로 옮겨 경계를 검사·혼합한다.
    shift_y = h // 2 if mode in ("both", "vertical") else 0
    shift_x = w // 2 if mode in ("both", "horizontal") else 0
    shifted = np.roll(np.roll(arr, shift_y, axis=0), shift_x, axis=1)

    y = np.linspace(-1.0, 1.0, h)[:, None]
    x = np.linspace(-1.0, 1.0, w)[None, :]
    # 원래 경계였던 중앙선(x=0, y=0) 근처를 원본(arr)의 깨끗한 중앙부로 부드럽게 덮는다.
    wx = np.zeros((1, w), dtype=float)
    wy = np.zeros((h, 1), dtype=float)
    if shift_x:
        wx = 1.0 - smoothstep(np.abs(x) / blend_ratio)
    if shift_y:
        wy = 1.0 - smoothstep(np.abs(y) / blend_ratio)
    mask = np.clip(np.maximum(wx, wy), 0.0, 1.0)
    if arr.ndim == 3:
        mask = mask[:, :, None]
    # shifted의 중앙 십자(원래 경계)를 arr(원본의 중앙부)로 교체.
    blended = shifted * (1.0 - mask) + arr * mask
    # 원래 위상으로 되돌리면 새 경계는 shifted의 중앙에서 멀었던 연속 구간이 된다.
    out = np.roll(np.roll(blended, -shift_y, axis=0), -shift_x, axis=1)
    return out


def luminance(arr):
    return 0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1] + 0.0722 * arr[:, :, 2]


def adjust_tone(arr, target_lum, contrast_scale=1.0, target_tint=None, tint_strength=0.0):
    """평균 밝기(target_lum, 0~255)와 대비(contrast_scale)를 목표 범위에 맞춘다."""
    mean_rgb = arr.mean(axis=(0, 1), keepdims=True)
    # 대비 조정(평균을 중심으로 압축·확장)
    out = mean_rgb + (arr - mean_rgb) * contrast_scale
    # 선택적 색조 미세 보정
    if target_tint is not None and tint_strength > 0.0:
        cur_mean = np.maximum(out.mean(axis=(0, 1)), 1.0)
        cur_norm = cur_mean / cur_mean.mean()
        tgt = np.array(target_tint, dtype=float)
        tgt_norm = tgt / tgt.mean()
        ratio = 1.0 + (tgt_norm / cur_norm - 1.0) * tint_strength
        out = out * ratio[None, None, :]
    # 평균 휘도 맞추기
    cur_lum = float(luminance(np.clip(out, 0, 255)).mean())
    if cur_lum > 1e-3:
        out = out * (target_lum / cur_lum)
    return np.clip(out, 0.0, 255.0)


def seam_diff(arr):
    """좌우·상하 경계 1px 평균 색 차이(낮을수록 매끄럽게 이어짐)."""
    lr = float(np.abs(arr[:, 0, :] - arr[:, -1, :]).mean())
    tb = float(np.abs(arr[0, :, :] - arr[-1, :, :]).mean())
    return lr, tb


def process_one(src_name, dst_path, size, target_lum, contrast_scale=1.0, blend_ratio=0.16,
                target_tint=None, tint_strength=0.0, fmt="PNG", mode="both"):
    src_path = os.path.join(SRC_DIR, src_name)
    if not os.path.exists(src_path):
        print(f"  [skip] missing {src_name}")
        return False
    im = Image.open(src_path).convert("RGB").resize((size, size), Image.LANCZOS)
    arr = np.asarray(im, dtype=float)
    lr0, tb0 = seam_diff(arr)
    arr = make_seamless(arr, blend_ratio=blend_ratio, mode=mode)
    arr = adjust_tone(arr, target_lum=target_lum, contrast_scale=contrast_scale,
                      target_tint=target_tint, tint_strength=tint_strength)
    lr1, tb1 = seam_diff(arr)
    out_u8 = np.clip(np.round(arr), 0, 255).astype(np.uint8)
    os.makedirs(os.path.dirname(dst_path), exist_ok=True)
    out_im = Image.fromarray(out_u8, "RGB")
    out_im.save(dst_path, fmt)

    # 2×2 타일 미리보기 저장
    os.makedirs(CHECK_DIR, exist_ok=True)
    tile2 = Image.new("RGB", (size * 2, size * 2))
    for ty in range(2):
        for tx in range(2):
            tile2.paste(out_im, (tx * size, ty * size))
    check_name = os.path.splitext(os.path.basename(dst_path))[0] + "_2x2.png"
    tile2.resize((512, 512), Image.LANCZOS).save(os.path.join(CHECK_DIR, check_name))

    lum = luminance(out_u8.astype(float))
    m = out_u8.mean(axis=(0, 1))
    print(f"  [ok] {os.path.basename(dst_path):22s} lum={lum.mean():5.1f} std={lum.std():4.1f} "
          f"meanRGB=({m[0]:5.1f},{m[1]:5.1f},{m[2]:5.1f}) seam({lr0:.1f},{tb0:.1f})->({lr1:.1f},{tb1:.1f})")
    return True


def main():
    print("== Processing ground textures ==")
    # 기존 평균 밝기 기준(±10% 이내 유지):
    # ground.bmp: lum 120.2, ground_ash.bmp: lum 81.8, ground_grass.bmp: lum 72.5
    process_one("ground_dirt_src.jpg", os.path.join(TEX_DIR, "ground.bmp"),
                size=512, target_lum=120.0, contrast_scale=0.82, blend_ratio=0.14,
                target_tint=(153, 115, 80), tint_strength=0.35, fmt="BMP")
    process_one("ground_ash_src.jpg", os.path.join(TEX_DIR, "ground_ash.bmp"),
                size=512, target_lum=84.0, contrast_scale=0.68, blend_ratio=0.12,
                target_tint=(90, 81, 68), tint_strength=0.25, fmt="BMP")
    process_one("ground_grass_src.jpg", os.path.join(TEX_DIR, "ground_grass.bmp"),
                size=512, target_lum=73.0, contrast_scale=0.88, blend_ratio=0.16,
                target_tint=(55, 81, 42), tint_strength=0.30, fmt="BMP")

    print("== Processing wall textures (multiply-ready, bright ~222/255) ==")
    process_one("wall_canyon_src.jpg", os.path.join(WORLD_DIR, "wall_canyon.png"),
                size=512, target_lum=222.0, contrast_scale=0.72, blend_ratio=0.14, fmt="PNG")
    process_one("wall_forest_src.jpg", os.path.join(WORLD_DIR, "wall_forest.png"),
                size=512, target_lum=224.0, contrast_scale=0.68, blend_ratio=0.14, fmt="PNG")
    process_one("wall_river_src.jpg", os.path.join(WORLD_DIR, "wall_river.png"),
                size=512, target_lum=222.0, contrast_scale=0.72, blend_ratio=0.14, fmt="PNG")

    print("== Processing animal & obstacle textures (multiply-ready, bright ~226/255) ==")
    process_one("coat_gazelle_src.jpg", os.path.join(WORLD_DIR, "coat_gazelle.png"),
                size=256, target_lum=228.0, contrast_scale=0.65, blend_ratio=0.14, fmt="PNG")
    process_one("coat_bison_src.jpg", os.path.join(WORLD_DIR, "coat_bison.png"),
                size=256, target_lum=228.0, contrast_scale=0.62, blend_ratio=0.14, fmt="PNG")
    process_one("coat_elephant_src.jpg", os.path.join(WORLD_DIR, "coat_elephant.png"),
                size=256, target_lum=226.0, contrast_scale=0.65, blend_ratio=0.14, fmt="PNG")
    process_one("coat_hippo_src.jpg", os.path.join(WORLD_DIR, "coat_hippo.png"),
                size=256, target_lum=230.0, contrast_scale=0.52, blend_ratio=0.14, fmt="PNG")
    process_one("rock_obstacle_src.jpg", os.path.join(WORLD_DIR, "rock_obstacle.png"),
                size=256, target_lum=224.0, contrast_scale=0.72, blend_ratio=0.14, fmt="PNG")
    process_one("log_bark_src.jpg", os.path.join(WORLD_DIR, "log_bark.png"),
                size=256, target_lum=224.0, contrast_scale=0.70, blend_ratio=0.14, fmt="PNG")


if __name__ == "__main__":
    main()
