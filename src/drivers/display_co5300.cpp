#include "drivers/display_co5300.h"

#ifdef KAIROS_BOARD_M5STACK_C152

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "board_pins.h"

namespace {

constexpr uint8_t QSPI_OPCODE_WRITE_CMD = 0x02;
constexpr uint8_t QSPI_OPCODE_WRITE_COLOR = 0x32;

constexpr uint8_t CMD_SLPIN = 0x10;
constexpr uint8_t CMD_SLPOUT = 0x11;
constexpr uint8_t CMD_INVOFF = 0x20;
constexpr uint8_t CMD_DISPOFF = 0x28;
constexpr uint8_t CMD_DISPON = 0x29;
constexpr uint8_t CMD_CASET = 0x2A;
constexpr uint8_t CMD_RASET = 0x2B;
constexpr uint8_t CMD_RAMWR = 0x2C;
constexpr uint8_t CMD_TEON = 0x35;
constexpr uint8_t CMD_MADCTL = 0x36;
constexpr uint8_t CMD_COLMOD = 0x3A;
constexpr uint8_t CMD_TESCAN = 0x44;
constexpr uint8_t CMD_WRDISBV = 0x51;
constexpr uint8_t CMD_WRCTRLD = 0x53;

constexpr size_t DRAW_BUF_LINES = 40;
constexpr size_t DMA_CHUNK_LINES = 16;
constexpr size_t DMA_CHUNK_BYTES = LCD_WIDTH * DMA_CHUNK_LINES * sizeof(uint16_t);

spi_device_handle_t s_spi = nullptr;
uint8_t *s_dmaBuf = nullptr;
lv_disp_t *s_disp = nullptr;
uint8_t s_brightnessPct = FULL_BRIGHTNESS_PCT;
bool s_flipped180 = false;

struct InitCmd {
    uint8_t cmd;
    uint8_t data[4];
    uint8_t len;
    uint16_t delayMs;
};

// CO5300 QSPI initialization sequence for M5Stack StopWatch C152 (from M5GFX Panel_StopWatch).
const InitCmd kInitSequence[] = {
    {0xFE,       {0x00},       1, 0},
    {CMD_SLPOUT, {},           0, 150},
    {0xC4,       {0x80},       1, 0},   // Enable QSPI pixel mode
    {CMD_COLMOD, {0x55},       1, 0},   // 16-bit RGB565
    {CMD_TEON,   {0x80},       1, 0},   // Tearing effect ON
    {CMD_TESCAN, {0x01, 0xD2}, 2, 0},   // Tear effect scanline = 466
    {CMD_WRCTRLD,{0x20},       1, 0},   // Brightness control block ON
    {CMD_INVOFF, {},           0, 0},
    {CMD_MADCTL, {0x00},       1, 0},   // Rotation 0
    {CMD_WRDISBV,{0xFF},       1, 0},   // Full brightness
    {CMD_DISPON, {},           0, 20},
};

esp_err_t sendCmd(uint8_t cmd, const uint8_t *params, size_t len) {
    spi_transaction_ext_t ext = {};
    ext.base.flags = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    ext.base.cmd = QSPI_OPCODE_WRITE_CMD;
    ext.base.addr = static_cast<uint32_t>(cmd) << 8;
    ext.base.length = len * 8;
    if (len > 0 && params != nullptr) {
        if (len <= 4) {
            ext.base.flags |= SPI_TRANS_USE_TXDATA;
            memcpy(ext.base.tx_data, params, len);
        } else {
            ext.base.tx_buffer = params;
        }
    }
    ext.command_bits = 8;
    ext.address_bits = 24;
    return spi_device_polling_transmit(s_spi, &ext.base);
}

esp_err_t sendColorStrip(const uint8_t *data, size_t bytes) {
    spi_transaction_ext_t ext = {};
    ext.base.flags = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_MODE_QIO;
    ext.command_bits = 8;
    ext.address_bits = 24;
    ext.base.cmd = QSPI_OPCODE_WRITE_COLOR;
    ext.base.addr = static_cast<uint32_t>(CMD_RAMWR) << 8;
    ext.base.length = bytes * 8;
    ext.base.tx_buffer = data;
    return spi_device_polling_transmit(s_spi, &ext.base);
}

void lvglFlushCb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    DisplayCo5300::drawBitmap(area->x1, area->y1, area->x2, area->y2,
                              reinterpret_cast<const uint16_t *>(color_p));
    lv_disp_flush_ready(drv);
}

// CO5300 requires even X/Y origins and even widths/heights (2-pixel alignment).
void lvglRounderCb(lv_disp_drv_t *drv, lv_area_t *area) {
    (void)drv;
    area->x1 &= ~1;
    area->x2 |= 1;
    if (area->x2 >= LCD_WIDTH) {
        area->x2 = LCD_WIDTH - 1;
    }
    area->y1 &= ~1;
    area->y2 |= 1;
    if (area->y2 >= LCD_HEIGHT) {
        area->y2 = LCD_HEIGHT - 1;
    }
}

} // namespace

namespace DisplayCo5300 {

bool begin() {
    pinMode(PIN_LCD_TE, INPUT_PULLUP);

    spi_bus_config_t busCfg = {};
    busCfg.data0_io_num = PIN_LCD_D0;
    busCfg.data1_io_num = PIN_LCD_D1;
    busCfg.sclk_io_num = PIN_LCD_PCLK;
    busCfg.data2_io_num = PIN_LCD_D2;
    busCfg.data3_io_num = PIN_LCD_D3;
    busCfg.max_transfer_sz = DMA_CHUNK_BYTES + 16;
    busCfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;

    if (spi_bus_initialize(SPI2_HOST, &busCfg, SPI_DMA_CH_AUTO) != ESP_OK) {
        return false;
    }

    spi_device_interface_config_t devCfg = {};
    devCfg.clock_speed_hz = LCD_QSPI_FREQ_HZ;
    devCfg.mode = 0;
    devCfg.spics_io_num = PIN_LCD_CS;
    devCfg.queue_size = 4;
    devCfg.flags = SPI_DEVICE_HALFDUPLEX;
    devCfg.command_bits = 8;
    devCfg.address_bits = 24;

    if (spi_bus_add_device(SPI2_HOST, &devCfg, &s_spi) != ESP_OK) {
        return false;
    }

    s_dmaBuf = static_cast<uint8_t *>(heap_caps_malloc(DMA_CHUNK_BYTES, MALLOC_CAP_DMA));
    if (!s_dmaBuf) {
        return false;
    }

    for (const auto &entry : kInitSequence) {
        if (sendCmd(entry.cmd, entry.data, entry.len) != ESP_OK) {
            return false;
        }
        if (entry.delayMs > 0) {
            delay(entry.delayMs);
        }
    }

    setBrightness(FULL_BRIGHTNESS_PCT);
    Serial.println("[DISPLAY] CO5300 468x468 AMOLED ready");
    return true;
}

void drawBitmap(int16_t x1, int16_t y1, int16_t x2, int16_t y2, const uint16_t *pixels) {
    if (!s_spi || !s_dmaBuf || !pixels || x2 < x1 || y2 < y1) {
        return;
    }

    const int16_t col1 = static_cast<int16_t>(x1 + LCD_OFFSET_X);
    const int16_t col2 = static_cast<int16_t>(x2 + LCD_OFFSET_X);
    const uint8_t colData[4] = {
        static_cast<uint8_t>((col1 >> 8) & 0xFF),
        static_cast<uint8_t>(col1 & 0xFF),
        static_cast<uint8_t>((col2 >> 8) & 0xFF),
        static_cast<uint8_t>(col2 & 0xFF),
    };
    sendCmd(CMD_CASET, colData, sizeof(colData));

    const size_t width = static_cast<size_t>(x2 - x1 + 1);
    const size_t height = static_cast<size_t>(y2 - y1 + 1);
    const size_t rowBytes = width * sizeof(uint16_t);
    size_t maxStripRows = DMA_CHUNK_BYTES / rowBytes;
    if (maxStripRows < 2) {
        maxStripRows = 2;
    } else {
        maxStripRows &= ~size_t(1); // Keep even row chunks for CO5300 2-pixel alignment
    }

    const uint8_t *src = reinterpret_cast<const uint8_t *>(pixels);
    size_t rowOffset = 0;
    while (rowOffset < height) {
        const size_t remRows = height - rowOffset;
        const size_t stripRows = (remRows < maxStripRows) ? remRows : maxStripRows;
        const int16_t stripY1 = static_cast<int16_t>(y1 + static_cast<int16_t>(rowOffset) + LCD_OFFSET_Y);
        const int16_t stripY2 = static_cast<int16_t>(stripY1 + static_cast<int16_t>(stripRows) - 1);

        const uint8_t rowData[4] = {
            static_cast<uint8_t>((stripY1 >> 8) & 0xFF),
            static_cast<uint8_t>(stripY1 & 0xFF),
            static_cast<uint8_t>((stripY2 >> 8) & 0xFF),
            static_cast<uint8_t>(stripY2 & 0xFF),
        };
        sendCmd(CMD_RASET, rowData, sizeof(rowData));

        const size_t stripBytes = stripRows * rowBytes;
        memcpy(s_dmaBuf, src + (rowOffset * rowBytes), stripBytes);
        sendColorStrip(s_dmaBuf, stripBytes);
        rowOffset += stripRows;
    }
}

lv_disp_t *registerLvglDisplay() {
    static lv_disp_draw_buf_t drawBuf;
    static lv_disp_drv_t dispDrv;

    const size_t bufPixels = LCD_WIDTH * DRAW_BUF_LINES;
    lv_color_t *buf1 = static_cast<lv_color_t *>(
        heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    lv_color_t *buf2 = static_cast<lv_color_t *>(
        heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));

    if (!buf1) {
        buf1 = static_cast<lv_color_t *>(malloc(bufPixels * sizeof(lv_color_t)));
    }

    lv_disp_draw_buf_init(&drawBuf, buf1, buf2, bufPixels);
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = LCD_WIDTH;
    dispDrv.ver_res = LCD_HEIGHT;
    dispDrv.flush_cb = lvglFlushCb;
    dispDrv.rounder_cb = lvglRounderCb;
    dispDrv.draw_buf = &drawBuf;

    s_disp = lv_disp_drv_register(&dispDrv);
    return s_disp;
}

void setBrightness(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    s_brightnessPct = percent;
    if (s_spi) {
        const uint8_t level = static_cast<uint8_t>((static_cast<uint32_t>(percent) * 255U) / 100U);
        sendCmd(CMD_WRDISBV, &level, 1);
    }
}

uint8_t getBrightness() {
    return s_brightnessPct;
}

void setFlipped180(bool flipped) {
    if (s_flipped180 == flipped) {
        return;
    }
    s_flipped180 = flipped;
    if (s_spi) {
        const uint8_t madctl = flipped ? 0xC0U : 0x00U;
        sendCmd(CMD_MADCTL, &madctl, 1);
    }
    if (s_disp && lv_scr_act()) {
        lv_obj_invalidate(lv_scr_act());
    }
}

bool isFlipped180() {
    return s_flipped180;
}

void enterSleep() {
    setBrightness(0);
    if (s_spi) {
        sendCmd(CMD_DISPOFF, nullptr, 0);
        delay(20);
        sendCmd(CMD_SLPIN, nullptr, 0);
        delay(120);
    }
}

void exitSleep() {
    if (s_spi) {
        sendCmd(CMD_SLPOUT, nullptr, 0);
        delay(150);
        sendCmd(CMD_DISPON, nullptr, 0);
        delay(20);
    }
    setBrightness(FULL_BRIGHTNESS_PCT);
}

} // namespace DisplayCo5300

#endif // KAIROS_BOARD_M5STACK_C152
