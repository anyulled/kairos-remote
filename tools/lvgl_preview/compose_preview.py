"""Builds and runs the headless LVGL 8.4 renderer for M5Stack StopWatch C152."""

import argparse
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
LVGL_DIR = ROOT / ".pio" / "libdeps" / "m5stack_stopwatch_c152" / "lvgl"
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


def compile_renderer(build_dir: Path, lvgl_objs: list[Path]) -> Path:
    build_dir.mkdir(parents=True, exist_ok=True)
    cpp_files = [
        ROOT / "tools" / "lvgl_preview" / "render_screens.cpp",
        ROOT / "tools" / "lvgl_preview" / "stubs.cpp",
        ROOT / "src" / "config" / "config_store.cpp",
        ROOT / "src" / "ui" / "i18n.cpp",
        ROOT / "src" / "ui" / "ui_manager.cpp",
        ROOT / "src" / "ui" / "screen_nav.cpp",
        ROOT / "src" / "ui" / "screen_stage.cpp",
        ROOT / "src" / "ui" / "screen_timer.cpp",
        ROOT / "src" / "ui" / "screen_device.cpp",
        ROOT / "src" / "ui" / "screen_about.cpp",
    ]
    inc_flags = [
        "-DKAIROS_BOARD_M5STACK_C152",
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


def compose_timer_states(render_dir: Path, out_path: Path, header_note: str) -> None:
    compose_strip(
        [
            (make_circular_badge(render_dir / "screen3_timer.ppm"), "Ready", "-/+ talk length · Play"),
            (make_circular_badge(render_dir / "timer_running.ppm"), "Running", "Ring empties · Pause · +1 min"),
            (make_circular_badge(render_dir / "timer_amber.ppm"), "< 5 min", "Amber ring + haptic cue"),
            (make_circular_badge(render_dir / "timer_paused.ppm"), "Paused", "Resume · hold Reset (ring fills)"),
            (make_circular_badge(render_dir / "timer_overtime.ppm"), "Overtime", "Counts up · Stop returns to Ready"),
        ],
        out_path,
        header_note,
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", action="store_true", help="Run the LVGL UI regression checks")
    args = parser.parse_args()
    if not args.test:
        OUT_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        lvgl_objs = compile_lvgl_c(tmp_path / "lvgl")

        dir_c152 = tmp_path / "c152"
        exe_c152 = compile_renderer(dir_c152, lvgl_objs)
        if args.test:
            subprocess.check_call([str(exe_c152), "--test"])
            return
        subprocess.check_call([str(exe_c152), str(dir_c152)])
        m1 = make_circular_badge(dir_c152 / "screen1_nav.ppm", OUT_DIR / "screen1_nav.png")
        m2 = make_circular_badge(dir_c152 / "screen2_stage.ppm", OUT_DIR / "screen2_stage.png")
        m3 = make_circular_badge(dir_c152 / "screen3_timer.ppm", OUT_DIR / "screen3_timer.png")
        m4 = make_circular_badge(dir_c152 / "screen4_device.ppm", OUT_DIR / "screen4_device_c152.png")
        m5 = make_circular_badge(dir_c152 / "screen_about.ppm", OUT_DIR / "screen_about.png")
        compose_strip(
            [
                (m1, "1. Radial Nav", "4 arcs + NEXT + BtnA/BtnB"),
                (m2, "2. Stage Control", "Overview · Q&A · Home · Full"),
                (m3, "3. Timer + RTC", "Ring · -/+ · +1m · Overtime"),
                (m4, "4. Menu & Wi-Fi", "EN/ES/CA · Chg · Wi-Fi Config"),
                (m5, "5. About Me", "Kairos Remote v1.1.0 · QR"),
            ],
            OUT_DIR / "screens_preview_c152.png",
            "M5Stack StopWatch C152 (468×468 AMOLED)",
        )
        compose_timer_states(
            dir_c152,
            OUT_DIR / "timer_states_preview.png",
            "Stage Timer states · M5Stack StopWatch C152 (468×468 AMOLED)",
        )

    print("Generated C152 LVGL previews in", OUT_DIR)


if __name__ == "__main__":
    main()
