#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include "config.h"
#include "odometer_fram.h"
#include "gauge_ui.h"

// ============================================================================
// WAVESHARE ESP32-S3-TOUCH-LCD-2.8C INTERNAL DISPLAY & TOUCH PINS
// ============================================================================
#define LCD_BL_PIN 6
#define LCD_SPI_SCK 2
#define LCD_SPI_MOSI 1
#define LCD_RGB_DE 40
#define LCD_RGB_VSYNC 39
#define LCD_RGB_HSYNC 38
#define LCD_RGB_PCLK 41

#define TP_INT_PIN 16
#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 480

// TCA9554 Internal Expander (0x20) Bit Masks (1-based EXIO1..8 -> Bit 0..7)
#define EXIO_LCD_RST (1 << 0) // EXIO1
#define EXIO_TP_RST (1 << 1)  // EXIO2
#define EXIO_LCD_CS (1 << 2)  // EXIO3
#define EXIO_BUZZER (1 << 7)  // EXIO8

// ============================================================================
// DISPLAY DRIVER OBJECTS (ST7701 RGB + GT911 TOUCH)
// ============================================================================
static Arduino_DataBus *lcd_bus = new Arduino_SWSPI(
    GFX_NOT_DEFINED /* DC */,
    GFX_NOT_DEFINED /* CS handled via TCA9554 EXIO3 */,
    LCD_SPI_SCK,
    LCD_SPI_MOSI,
    GFX_NOT_DEFINED /* MISO */
);

static Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    LCD_RGB_DE, LCD_RGB_VSYNC, LCD_RGB_HSYNC, LCD_RGB_PCLK,
    46, 3, 8, 18, 17,      // R0..R4
    14, 13, 12, 11, 10, 9, // G0..G5
    5, 45, 48, 47, 21,     // B0..B4
    1 /* hsync_polarity */, 8 /* hsync_front_porch */, 10 /* hsync_pulse_width */, 50 /* hsync_back_porch */,
    1 /* vsync_polarity */, 8 /* vsync_front_porch */, 10 /* vsync_pulse_width */, 20 /* vsync_back_porch */,
    1 /* pclk_active_neg */, 16000000L /* 16MHz PCLK for zero-tear PSRAM bandwidth */
);

static Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
    SCREEN_WIDTH, SCREEN_HEIGHT, rgbpanel, 0 /* rotation */, true /* auto_flush */,
    lcd_bus, GFX_NOT_DEFINED /* RST via EXIO1 */,
    st7701_type1_init_operations, sizeof(st7701_type1_init_operations));

static TAMC_GT911 touch(PIN_I2C_SDA, PIN_I2C_SCL, TP_INT_PIN, -1, SCREEN_WIDTH, SCREEN_HEIGHT);

// LVGL 9.6.0 Draw Buffers in 8MB Octal PSRAM
static uint8_t *buf1 = nullptr;
static uint8_t *buf2 = nullptr;

// LVGL 9.6.0 Tick, Flush & Touch Callbacks
static uint32_t lvgl_tick_cb(void)
{
    return (uint32_t)millis();
}

static void lvgl_disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);
    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)px_map, w, h);
    lv_display_flush_ready(disp);
}

static void lvgl_touch_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    touch.read();
    if (touch.isTouched)
    {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = touch.points[0].x;
        data->point.y = touch.points[0].y;
    }
    else
    {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

// ============================================================================
// RETRO GAUGE HARDWARE + UI CONTROLLER CLASS
// ============================================================================
class RetroGaugeUI
{
private:
    uint8_t exio_state = 0xFF;
    bool last_night_mode = false;
    OdometerStorage *odoRef = nullptr;
    PureGaugeUI pure_ui;

    static RetroGaugeUI *s_instance;

    static void onUiStyleChanged(uint8_t new_style_idx, bool use_mph, bool /*night_override*/)
    {
        g_config.gauge_style_idx = new_style_idx;
        g_telemetry.active_gauge_idx = new_style_idx;
        g_config.use_mph = use_mph;
        if (s_instance && s_instance->odoRef)
        {
            s_instance->odoRef->saveConfigToNVS();
        }
    }

    void writeInternalExio(uint8_t val)
    {
        exio_state = val;
        Wire.beginTransmission(I2C_ADDR_INTERNAL_IO);
        Wire.write(0x01);
        Wire.write(exio_state);
        Wire.endTransmission();
    }

    void initInternalExio()
    {
        Wire.beginTransmission(I2C_ADDR_INTERNAL_IO);
        Wire.write(0x03);
        Wire.write(0x00);
        Wire.endTransmission();

        writeInternalExio(EXIO_LCD_CS);
        delay(20);
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_CS);
        delay(50);
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST);
    }

    void setBacklightPercent(uint8_t pct)
    {
        uint32_t duty = map(constrain(pct, 0, 100), 0, 100, 0, 255);
        ledcWrite(0, duty);
    }

public:
    void setBuzzer(bool on)
    {
        if (on)
            writeInternalExio(exio_state & ~EXIO_BUZZER);
        else
            writeInternalExio(exio_state | EXIO_BUZZER);
    }

    void begin(OdometerStorage *storage = nullptr)
    {
        odoRef = storage;
        s_instance = this;

        ledcSetup(0, 20000, 8);
        ledcAttachPin(LCD_BL_PIN, 0);
        setBacklightPercent(0);

        initInternalExio();

        gfx->begin();
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_CS);
        gfx->fillScreen(BLACK);

        touch.begin();
        touch.setRotation(ROTATION_NORMAL);

        lv_tick_set_cb(lvgl_tick_cb);

        size_t buf_size = SCREEN_WIDTH * 80 * sizeof(uint16_t);
        buf1 = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
        buf2 = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);

        lv_display_t *disp = lv_display_create(SCREEN_WIDTH, SCREEN_HEIGHT);
        lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
        lv_display_set_flush_cb(disp, lvgl_disp_flush);
        lv_display_set_buffers(disp, buf1, buf2, buf_size, LV_DISPLAY_RENDER_MODE_PARTIAL);

        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, lvgl_touch_read);

        pure_ui.begin(g_config.gauge_style_idx, g_config.use_mph, millis(), onUiStyleChanged);
        last_night_mode = pure_ui.isNightMode();
        setBacklightPercent(last_night_mode ? g_config.night_brightness : g_config.day_brightness);
    }

    void update()
    {
        uint32_t now = millis();
        uint16_t flags = g_telemetry.status_flags;

        // Sync BLE-driven style or unit changes into PureGaugeUI
        if (pure_ui.getStyleIndex() != g_config.gauge_style_idx)
        {
            pure_ui.setStyle(g_config.gauge_style_idx, false);
        }
        if (pure_ui.isMph() != g_config.use_mph)
        {
            pure_ui.setUseMph(g_config.use_mph);
        }

        bool coolant_low = (flags & FLAG_COOLANT_LOW) != 0;
        bool oil_low = ((flags & FLAG_OIL_SW_LOW) != 0) && (g_telemetry.rpm > 500);

        GaugeTelemetryView view = {
            g_telemetry.rpm,
            g_telemetry.speed_kmh_x10,
            g_telemetry.coolant_temp_c_x10,
            g_telemetry.oil_pressure_bar_x10,
            g_telemetry.fuel_pct,
            g_telemetry.battery_mv,
            g_telemetry.total_odo_m,
            g_telemetry.trip_a_m,
            g_telemetry.service_rem_km,
            (flags & FLAG_NIGHT_MODE) != 0,
            coolant_low,
            oil_low,
            (flags & FLAG_LIGHT_PARK) != 0,
            (flags & FLAG_LIGHT_TAIL) != 0,
            (flags & FLAG_LIGHT_DIM) != 0,
            (flags & FLAG_LIGHT_BRIGHT) != 0,
            (flags & FLAG_LIGHT_LEFT) != 0,
            (flags & FLAG_LIGHT_RIGHT) != 0,
            (flags & FLAG_LIGHT_BRAKE) != 0,
            (flags & FLAG_TRAILER_C2) != 0,
            g_config.use_mph
        };

        pure_ui.update(view, now);

        // Update PWM backlight when day/night changes
        if (pure_ui.isNightMode() != last_night_mode)
        {
            last_night_mode = pure_ui.isNightMode();
            setBacklightPercent(last_night_mode ? g_config.night_brightness : g_config.day_brightness);
        }

        // Buzzer warning cadence
        if (coolant_low)
        {
            setBuzzer((now % 3000) < 150);
        }
        else if (oil_low)
        {
            setBuzzer((now % 1500) < 150);
        }
        else
        {
            setBuzzer(false);
        }
    }
};

RetroGaugeUI *RetroGaugeUI::s_instance = nullptr;
