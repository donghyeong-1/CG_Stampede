# -*- coding: utf-8 -*-
"""보고서와 발표자료에 쓰는 그림을 만든다.

    python tools/make_report_images.py

만드는 것 (docs/report/shots/):
    keyboard.png      조작 키를 색으로 칠한 키보드와 마우스 그림
    cover_title.png   발표자료 표지의 오른쪽 그림(타이틀 화면을 칸의 비율에 맞게 자른 것)
    cover_demo.png    발표자료 마지막 장의 오른쪽 그림(밤 스테이지 화면을 같은 비율로 자른 것)
"""
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = os.path.join(ROOT, "docs", "report", "shots")
FONT = r"C:\Windows\Fonts\malgunbd.ttf"
FONT_REGULAR = r"C:\Windows\Fonts\malgun.ttf"

# 기능별 색(키 바탕, 글자).
GROUPS = {
    "move": ((184, 80, 66), (255, 255, 255)),     # 좌우 이동
    "ability": ((242, 140, 40), (43, 26, 18)),    # 능력
    "trick": ((74, 140, 92), (255, 255, 255)),    # 묘기
    "system": ((62, 104, 150), (255, 255, 255)),  # 일시정지·미니맵·다시 시작·소리
    "menu": ((120, 100, 150), (255, 255, 255)),   # 메뉴 이동과 선택
}
PLAIN = ((236, 230, 224), (150, 140, 132))
LEGEND = [
    ("move", "A / D,  ← / →", "좌우 이동"),
    ("ability", "Space", "탄 동물의 능력"),
    ("trick", "Q / E", "묘기(덤블링 / 춤)"),
    ("system", "P · Esc,  M,  R,  - / =", "일시정지, 미니맵, 다시 시작, 소리"),
    ("menu", "↑ / ↓,  Enter", "메뉴 이동과 선택"),
]
# 키보드 줄: (글자, 폭(키 한 칸 = 1), 기능).
ROWS = [
    [("Esc", 1.0, "system"), (None, 0.5, None)] + [(c, 1.0, None) for c in "1234567890"] + [("-", 1.0, "system"), ("=", 1.0, "system")],
    [("Tab", 1.5, None), ("Q", 1.0, "trick"), ("W", 1.0, None), ("E", 1.0, "trick"), ("R", 1.0, "system")] +
    [(c, 1.0, None) for c in "TYUIO"] + [("P", 1.0, "system"), (None, 1.0, None)],
    [("Caps", 1.8, None), ("A", 1.0, "move"), ("S", 1.0, None), ("D", 1.0, "move")] + [(c, 1.0, None) for c in "FGHJKL"] +
    [("Enter", 1.7, "menu")],
    [("Shift", 2.3, None)] + [(c, 1.0, None) for c in "ZXCVBN"] + [("M", 1.0, "system"), (None, 1.2, None), ("↑", 1.0, "menu"), (None, 1.0, None)],
    [("Ctrl", 1.5, None), ("Alt", 1.3, None), ("Space", 6.2, "ability"), (None, 0.5, None), ("←", 1.0, "move"), ("↓", 1.0, "menu"),
     ("→", 1.0, "move")],
]


def rounded(draw, box, fill, radius=14, outline=None):
    draw.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=2 if outline else 0)


def make_keyboard(path):
    unit, gap, left, top = 104, 12, 60, 60
    width, height = 2200, 960
    image = Image.new("RGB", (width, height), (255, 255, 255))
    draw = ImageDraw.Draw(image)
    key_font = ImageFont.truetype(FONT, 36)
    small_font = ImageFont.truetype(FONT, 26)
    for r, row in enumerate(ROWS):
        x = left
        y = top + r * (unit + gap)
        for label, span, group in row:
            w = int(span * unit + (span - 1) * gap) if span >= 1 else int(span * unit)
            if label is not None:
                fill, ink = GROUPS[group] if group else PLAIN
                rounded(draw, (x, y, x + w, y + unit), fill)
                font = key_font if len(label) <= 2 or group else small_font
                tw = draw.textlength(label, font=font)
                draw.text((x + (w - tw) / 2, y + (unit - font.size) / 2 - 6), label, font=font, fill=ink)
            x += w + gap
    # 마우스: 왼쪽 단추(점프)를 칠한다.
    mx, my, mw, mh = 1760, 80, 300, 460
    rounded(draw, (mx, my, mx + mw, my + mh), (236, 230, 224), radius=140)
    draw.pieslice((mx, my, mx + mw, my + 300), 180, 270, fill=GROUPS["move"][0])
    draw.rectangle((mx, my + 150, mx + mw // 2, my + 210), fill=GROUPS["move"][0])
    draw.line((mx + mw // 2, my + 6, mx + mw // 2, my + 210), fill=(255, 255, 255), width=6)
    draw.line((mx + 10, my + 210, mx + mw - 10, my + 210), fill=(255, 255, 255), width=6)
    label_font = ImageFont.truetype(FONT, 44)
    text_font = ImageFont.truetype(FONT_REGULAR, 40)
    draw.text((mx - 60, my + mh + 20), "마우스 이동", font=label_font, fill=(43, 26, 18))
    draw.text((mx + 190, my + mh + 22), "조준", font=text_font, fill=(90, 80, 74))
    draw.text((mx - 60, my + mh + 82), "좌클릭", font=label_font, fill=GROUPS["move"][0])
    draw.text((mx + 90, my + mh + 84), "동물로 점프", font=text_font, fill=(90, 80, 74))
    # 범례.
    y = top + len(ROWS) * (unit + gap) + 40
    x = left
    for index, (group, keys, meaning) in enumerate(LEGEND):
        column, line = index % 2, index // 2
        px, py = x + column * 860, y + line * 86
        rounded(draw, (px, py + 6, px + 50, py + 56), GROUPS[group][0], radius=10)
        draw.text((px + 70, py), keys, font=label_font, fill=(43, 26, 18))
        kw = draw.textlength(keys, font=label_font)
        draw.text((px + 70 + kw + 24, py + 3), meaning, font=text_font, fill=(90, 80, 74))
    image.save(path, optimize=True)


def crop_to(source, target, aspect, left):
    """그림에서 높이 전체, 폭 = 높이 × aspect인 부분을 left 자리부터 잘라 낸다(늘이지 않는다)."""
    image = Image.open(source).convert("RGB")
    width = int(round(image.height * aspect))
    left = max(0, min(left, image.width - width))
    image.crop((left, 0, left + width, image.height)).save(target, optimize=True)


def main():
    os.makedirs(SHOTS, exist_ok=True)
    make_keyboard(os.path.join(SHOTS, "keyboard.png"))
    aspect = 5.7 / 5.625  # 발표자료 표지·마지막 장의 그림 칸(가로 5.7, 세로 5.625인치).
    crop_to(os.path.join(SHOTS, "01_title.png"), os.path.join(SHOTS, "cover_title.png"), aspect, 512)
    crop_to(os.path.join(SHOTS, "07_night.png"), os.path.join(SHOTS, "cover_demo.png"), aspect, 275)
    print("저장: keyboard.png, cover_title.png, cover_demo.png")


if __name__ == "__main__":
    main()
