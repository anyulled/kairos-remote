#include <lvgl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board_pins.h"
#include "config/config_store.h"
#include "ui/i18n.h"
#include "ui/screen_about.h"
#include "ui/screen_device.h"
#include "ui/screen_nav.h"
#include "ui/screen_stage.h"
#include "ui/screen_timer.h"
#include "ui/ui_manager.h"

void previewAdvanceMillis(uint32_t ms);

namespace {

uint16_t s_fb[LCD_WIDTH * LCD_HEIGHT];

void flushCb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    const uint16_t *src = reinterpret_cast<const uint16_t *>(color_p);
    for (int32_t y = area->y1; y <= area->y2; ++y) {
        for (int32_t x = area->x1; x <= area->x2; ++x) {
            if (x >= 0 && x < LCD_WIDTH && y >= 0 && y < LCD_HEIGHT) {
                s_fb[y * LCD_WIDTH + x] = *src;
            }
            ++src;
        }
    }
    lv_disp_flush_ready(drv);
}

void writePpm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "Failed to open %s\n", path);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH, LCD_HEIGHT);
    for (int i = 0; i < LCD_WIDTH * LCD_HEIGHT; ++i) {
        // LV_COLOR_16_SWAP = 1 swaps bytes in RGB565
        const uint16_t raw = s_fb[i];
        const uint16_t rgb565 = static_cast<uint16_t>((raw >> 8) | (raw << 8));
        const uint8_t r = static_cast<uint8_t>(((rgb565 >> 11) & 0x1F) * 255 / 31);
        const uint8_t g = static_cast<uint8_t>(((rgb565 >> 5) & 0x3F) * 255 / 63);
        const uint8_t b = static_cast<uint8_t>((rgb565 & 0x1F) * 255 / 31);
        fputc(r, f);
        fputc(g, f);
        fputc(b, f);
    }
    fclose(f);
}

void renderTile(uint8_t idx, const char *outPath) {
    UiManager::setActiveTile(idx, false);
    previewAdvanceMillis(1);
    lv_timer_handler();
    lv_refr_now(nullptr);
    writePpm(outPath);
    printf("Rendered tile %u -> %s\n", idx, outPath);
}

lv_obj_t *findLabel(lv_obj_t *obj, const char *text) {
    if (lv_obj_check_type(obj, &lv_label_class) && strcmp(lv_label_get_text(obj), text) == 0) {
        return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); ++i) {
        if (lv_obj_t *label = findLabel(lv_obj_get_child(obj, i), text)) {
            return label;
        }
    }
    return nullptr;
}

bool checkLabel(lv_obj_t *root, const char *text, uint16_t minLineHeight = 0) {
    lv_obj_update_layout(root);
    lv_obj_t *label = findLabel(root, text);
    if (label && lv_obj_is_visible(label) &&
        lv_obj_get_style_text_font(label, LV_PART_MAIN)->line_height >= minLineHeight) {
        return true;
    }
    fprintf(stderr, "Expected visible label: %s\n", text);
    return false;
}

int testStageAndGlance() {
    UiManager::setActiveTile(1, false);
    bool passed = checkLabel(UiManager::getTile(1), "Q&A");
    UiManager::updateBattery(85, true);
    UiManager::setGlanceMode(true);
    lv_obj_t *overlayLayer = lv_layer_top();
    constexpr char dateTime[] = "Thu 3 Dec, 17:22";

    UiManager::updateGlance(false, nullptr, dateTime, false, false, true);
    passed = checkLabel(overlayLayer, dateTime) && passed;
    passed = checkLabel(overlayLayer, LV_SYMBOL_BATTERY_FULL " " LV_SYMBOL_CHARGE " 85%") && passed;

    UiManager::updateGlance(true, "10:47", dateTime, false, false, true);
    passed = checkLabel(overlayLayer, "10:47") && passed;
    passed = checkLabel(overlayLayer, dateTime, 26) && passed;

    UiManager::updateGlance(true, "10:47", "", false, false, true);
    passed = checkLabel(overlayLayer, "--:--") && passed;

    UiManager::updateGlance(false, nullptr, "", false, false, true);
    passed = checkLabel(overlayLayer, "--:--") && passed;
    if (passed) {
        puts("Stage and Glance UI checks passed.");
    }
    return passed ? 0 : 1;
}

} // namespace

int main(int argc, char **argv) {
    const char *outDir = (argc > 1) ? argv[1] : ".";
    lv_init();

    static lv_disp_draw_buf_t drawBuf;
    static lv_color_t buf[LCD_WIDTH * LCD_HEIGHT];
    lv_disp_draw_buf_init(&drawBuf, buf, nullptr, LCD_WIDTH * LCD_HEIGHT);

    static lv_disp_drv_t dispDrv;
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = LCD_WIDTH;
    dispDrv.ver_res = LCD_HEIGHT;
    dispDrv.flush_cb = flushCb;
    dispDrv.draw_buf = &drawBuf;
    lv_disp_drv_register(&dispDrv);

    ConfigStore::begin();
    I18n::begin();
    UiManager::begin();
    ScreenNav::create(UiManager::getTile(0));
    ScreenStage::create(UiManager::getTile(1));
    ScreenTimer::create(UiManager::getTile(2));
    ScreenDevice::create(UiManager::getTile(3));
    ScreenAbout::create(UiManager::getTile(4));

    if (argc > 1 && strcmp(argv[1], "--test") == 0) {
        return testStageAndGlance();
    }

    UiManager::updateBleStatus(true);
    UiManager::updateBattery(85, false);
    ScreenTimer::setPresetSeconds(15 * 60);
    ScreenDevice::refreshTelemetry();

    char path[256];
    snprintf(path, sizeof(path), "%s/screen1_nav.ppm", outDir);
    renderTile(0, path);
    snprintf(path, sizeof(path), "%s/screen2_stage.ppm", outDir);
    renderTile(1, path);
    snprintf(path, sizeof(path), "%s/screen3_timer.ppm", outDir);
    renderTile(2, path);
    snprintf(path, sizeof(path), "%s/screen4_device.ppm", outDir);
    renderTile(3, path);
    snprintf(path, sizeof(path), "%s/screen_about.ppm", outDir);
    renderTile(4, path);

    // Timer state gallery: READY (above) -> RUNNING -> AMBER (< 5m) -> PAUSED -> OVERTIME.
    ScreenTimer::primaryAction();               // start 15:00
    previewAdvanceMillis(4U * 60000U + 13000U); // 10:47 left
    snprintf(path, sizeof(path), "%s/timer_running.ppm", outDir);
    renderTile(2, path);

    previewAdvanceMillis(6U * 60000U + 22000U); // 04:25 left (< 5 min -> amber)
    snprintf(path, sizeof(path), "%s/timer_amber.ppm", outDir);
    renderTile(2, path);

    ScreenTimer::primaryAction();               // pause
    previewAdvanceMillis(400U);                 // bright blink phase
    snprintf(path, sizeof(path), "%s/timer_paused.ppm", outDir);
    renderTile(2, path);

    ScreenTimer::primaryAction();               // resume
    previewAdvanceMillis(265000U + 200U);       // crosses 00:00 -> OVERTIME
    lv_timer_handler();
    previewAdvanceMillis(41800U);               // +00:42 (solid red)
    snprintf(path, sizeof(path), "%s/timer_overtime.ppm", outDir);
    renderTile(2, path);

    return 0;
}
