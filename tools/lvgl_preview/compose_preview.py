"""Builds and runs the headless LVGL 8.4 renderer across all supported board targets."""

import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
LVGL_DIR = ROOT / ".pio" / "libdeps" / "waveshare_esp32s3_146" / "lvgl"
OUT_DIR = ROOT / "docs" / "assets"


def compile_lvgl_c(lvgl_obj_dir: Path) -> list[Path]:
    lvgl_obj_dir.mkdir(parents=True, exist_ok=True)
    c_files = sorted((LVGL_DIR / "src").rglob("*.c"))
    inc_flags = [
        "-DLV_CONF_INCLUDE_SIMPLE",
        f"-I{ROOT / 'tools' / 'lvgl_preview' / 'stubs'}",
        f"-I{ROOT / 'include'}",
        f"-I{ROOT / 'src'}",
        f"-I{LVGL_DIR}",
        f"-I{LVGL_DIR / 'src'}",
    ]
    objs = []
    for src in c_files:
        obj = lvgl_obj_dir / (src.stem + "_" + str(abs(hash(src)))[:6] + ".o")
        objs.append(obj)
        if not obj.exists():
            subprocess.check_call(["cc", "-O2", "-c", *inc_flags, str(src), "-o", str(obj)])
    return objs


def compile_renderer(build_dir: Path, lvgl_objs: list[Path], board_macro: str) -> Path:
    build_dir.mkdir(parents=True, exist_ok=True)
    cpp_files = [
        ROOT / "tools" / "lvgl_preview" / "render_screens.cpp",
        ROOT / "tools" / "lvgl_preview" / "stubs.cpp",
        ROOT / "src" / "ui" / "i18n.cpp",
        ROOT / "src" / "ui" / "ui_manager.cpp",
        ROOT / "src" / "ui" / "screen_nav.cpp",
        ROOT / "src" / "ui" / "screen_stage.cpp",
        ROOT / "src" / "ui" / "screen_timer.cpp",
        ROOT / "src" / "ui" / "screen_device.cpp",
        ROOT / "src" / "ui" / "screen_about.cpp",
    ]
    inc_flags = [
        f"-D{board_macro}",
        "-DLV_CONF_INCLUDE_SIMPLE",
        f"-I{ROOT / 'tools' / 'lvgl_preview' / 'stubs'}",
        f"-I{ROOT / 'include'}",
        f"-I{ROOT / 'src'}",
        f"-I{LVGL_DIR}",
        f"-I{LVGL_DIR / 'src'}",
    ]
    objs = list(lvgl_objs)
    for src in cpp_files:
        obj = build_dir / (src.stem + "_cpp.o")
        objs.append(obj)
        subprocess.check_call(["c++", "-std=c++17", "-O2", *inc_flags, "-c", str(src), "-o", str(obj)])

    exe = build_dir / "render_screens"
    subprocess.check_call(["c++", "-std=c++17", "-O2", *[str(o) for o in objs], "-lm", "-o", str(exe)])
    return exe


def make_circular_badge(ppm_path: Path, png_path: Path | None = None) -> Image.Image:
    raw = Image.open(ppm_path).convert("RGBA")
    size = raw.size[0]
    mask = Image.new("L", (size, size), 0)
    draw_m = ImageDraw.Draw(mask)
    draw_m.ellipse((2, 2, size - 3, size - 3), fill=255)

    out = Image.new("RGBA", (size + 16, size + 16), (11, 15, 23, 0))
    draw_o = ImageDraw.Draw(out)
    draw_o.ellipse((0, 0, size + 15, size + 15), fill=(26, 30, 38, 255), outline=(64, 72, 86, 255), width=3)
    out.paste(raw, (8, 8), mask)
    if png_path is not None:
        out.save(png_path)
    return out


def compose_strip(cards: list[tuple[Image.Image, str, str]], out_path: Path, header_note: str | None = None) -> None:
    card_w = cards[0][0].width
    gap = 28
    margin_x = 36
    top_pad = 44 if header_note else 28
    bottom_pad = 92
    w = margin_x * 2 + len(cards) * card_w + (len(cards) - 1) * gap
    h = top_pad + cards[0][0].height + bottom_pad

    canvas = Image.new("RGBA", (w, h), (15, 20, 30, 255))
    draw = ImageDraw.Draw(canvas)

    try:
        font_header = ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", 20)
        font_title = ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", 22)
        font_sub = ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", 16)
    except Exception:
        font_header = ImageFont.load_default()
        font_title = ImageFont.load_default()
        font_sub = ImageFont.load_default()

    if header_note:
        draw.text((w // 2, 14), header_note, fill=(56, 189, 248, 255), font=font_header, anchor="mt")

    for idx, (img, title, sub) in enumerate(cards):
        x = margin_x + idx * (card_w + gap)
        canvas.paste(img, (x, top_pad), img)
        cx = x + img.width // 2
        ty = top_pad + img.height + 16
        draw.text((cx, ty), title, fill=(248, 250, 252, 255), font=font_title, anchor="mt")
        draw.text((cx, ty + 32), sub, fill=(148, 163, 184, 255), font=font_sub, anchor="mt")

    canvas.convert("RGB").save(out_path)


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        lvgl_objs = compile_lvgl_c(tmp_path / "lvgl")

        # 1. Waveshare 1.46" (412x412, 5 screens)
        dir_146 = tmp_path / "b146"
        exe_146 = compile_renderer(dir_146, lvgl_objs, "KAIROS_BOARD_WAVESHARE_146")
        subprocess.check_call([str(exe_146), str(dir_146)])
        c1 = make_circular_badge(dir_146 / "screen1_nav.ppm", OUT_DIR / "screen1_nav.png")
        c2 = make_circular_badge(dir_146 / "screen2_stage.ppm", OUT_DIR / "screen2_stage.png")
        c3 = make_circular_badge(dir_146 / "screen3_timer.ppm", OUT_DIR / "screen3_timer.png")
        c4 = make_circular_badge(dir_146 / "screen4_device.ppm")
        c5 = make_circular_badge(dir_146 / "screen_about.ppm", OUT_DIR / "screen_about.png")
        compose_strip(
            [
                (c1, "1. Radial Nav", "4 arcs + NEXT"),
                (c2, "2. Stage Control", "Overview · Black · Home · Full"),
                (c3, "3. Stage Timer", "MM:SS · PLAY/STOP · +1/+2/+5m"),
                (c4, "4. Menu", "EN / ES / CA Language Switch"),
                (c5, "5. About Me", "LinkedIn QR · @anyulled"),
            ],
            OUT_DIR / "screens_preview.png",
            "Waveshare ESP32-S3-Touch-LCD-1.46 (412×412 IPS)",
        )

        # 2. Waveshare 1.28" (240x240, 5 screens)
        dir_128 = tmp_path / "b128"
        exe_128 = compile_renderer(dir_128, lvgl_objs, "KAIROS_BOARD_WAVESHARE_128")
        subprocess.check_call([str(exe_128), str(dir_128)])
        s1_128 = make_circular_badge(dir_128 / "screen1_nav.ppm")
        s2_128 = make_circular_badge(dir_128 / "screen2_stage.ppm")
        s3_128 = make_circular_badge(dir_128 / "screen3_timer.ppm")
        s4_128 = make_circular_badge(dir_128 / "screen4_device.ppm")
        s5_128 = make_circular_badge(dir_128 / "screen_about.ppm")
        compose_strip(
            [
                (s1_128, "1. Radial Nav", "4 arcs + NEXT"),
                (s2_128, "2. Stage Control", "Overview · Black · Home · Full"),
                (s3_128, "3. Stage Timer", "MM:SS · +1/+2/+5m"),
                (s4_128, "4. Menu", "EN / ES / CA Language"),
                (s5_128, "5. About Me", "LinkedIn QR · @anyulled"),
            ],
            OUT_DIR / "screens_preview_128.png",
            "Waveshare ESP32-S3-Touch-LCD-1.28 (240×240 IPS)",
        )

        # 3. M5Stack StopWatch C152 (468x468, 5 screens)
        dir_c152 = tmp_path / "c152"
        exe_c152 = compile_renderer(dir_c152, lvgl_objs, "KAIROS_BOARD_M5STACK_C152")
        subprocess.check_call([str(exe_c152), str(dir_c152)])
        m1 = make_circular_badge(dir_c152 / "screen1_nav.ppm")
        m2 = make_circular_badge(dir_c152 / "screen2_stage.ppm")
        m3 = make_circular_badge(dir_c152 / "screen3_timer.ppm")
        m4 = make_circular_badge(dir_c152 / "screen4_device.ppm", OUT_DIR / "screen4_device_c152.png")
        m5 = make_circular_badge(dir_c152 / "screen_about.ppm")
        compose_strip(
            [
                (m1, "1. Radial Nav", "4 arcs + NEXT + BtnA/BtnB"),
                (m2, "2. Stage Control", "Overview · Black · Home · Full"),
                (m3, "3. Timer + RTC", "00:00..120:00 · -5m/+5m/+10m"),
                (m4, "4. Menu & Power", "EN/ES/CA · Fast Chg · Off"),
                (m5, "5. About Me", "LinkedIn QR · Anyul Rivas"),
            ],
            OUT_DIR / "screens_preview_c152.png",
            "M5Stack StopWatch C152 (468×468 AMOLED)",
        )

    print("Generated LVGL previews in", OUT_DIR)


if __name__ == "__main__":
    main()
