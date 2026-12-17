#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>
#include "config.h"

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

// LVGL Draw Buffer in 8MB Octal PSRAM
static lv_disp_draw_buf_t draw_buf;
static lv_color_t *buf1 = nullptr;
static lv_color_t *buf2 = nullptr;

// LVGL Flush & Touch Callbacks
static void lvgl_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
#if (LV_COLOR_16_SWAP != 0)
    gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#else
    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#endif
    lv_disp_flush_ready(disp);
}

static void lvgl_touch_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data)
{
    touch.read();
    if (touch.isTouched)
    {
        data->state = LV_INDEV_STATE_PR;
        data->point.x = touch.points[0].x;
        data->point.y = touch.points[0].y;
    }
    else
    {
        data->state = LV_INDEV_STATE_REL;
    }
}

// ============================================================================
// RETRO GAUGE UI CONTROLLER CLASS
// ============================================================================
class RetroGaugeUI
{
private:
    uint8_t exio_state = 0xFF; // Default all high (Buzzer off, CS high, RST high)
    bool current_night_mode = false;
    bool bulb_check_active = true;
    uint32_t boot_ms = 0;
    uint8_t ticker_page = 0; // 0=Odo, 1=TripA, 2=Service, 3=Volts/Temp/Oil

    // LVGL Widgets
    lv_obj_t *scr = nullptr;
    lv_obj_t *meter = nullptr;
    lv_meter_scale_t *scale_speed = nullptr;
    lv_meter_indicator_t *needle_speed = nullptr;
    lv_meter_indicator_t *arc_rpm = nullptr;

    lv_obj_t *lbl_speed_num = nullptr;
    lv_obj_t *lbl_speed_unit = nullptr;
    lv_obj_t *lbl_rpm_text = nullptr;
    lv_obj_t *lbl_ticker = nullptr;
    lv_obj_t *bar_fuel = nullptr;
    lv_obj_t *alert_banner = nullptr;
    lv_obj_t *lbl_alert = nullptr;

    // Telltale Labels/Badges
    lv_obj_t *tt_left = nullptr;
    lv_obj_t *tt_right = nullptr;
    lv_obj_t *tt_park = nullptr;
    lv_obj_t *tt_dim = nullptr;
    lv_obj_t *tt_bright = nullptr;
    lv_obj_t *tt_tail = nullptr;
    lv_obj_t *tt_brake = nullptr;
    lv_obj_t *tt_trailer = nullptr;
    lv_obj_t *tt_coolant = nullptr;
    lv_obj_t *tt_oil = nullptr;

    // Internal TCA9554 Helper (0x20)
    void writeInternalExio(uint8_t val)
    {
        exio_state = val;
        Wire.beginTransmission(I2C_ADDR_INTERNAL_IO);
        Wire.write(0x01); // Output Port register
        Wire.write(exio_state);
        Wire.endTransmission();
    }

    void initInternalExio()
    {
        Wire.beginTransmission(I2C_ADDR_INTERNAL_IO);
        Wire.write(0x03); // Configuration register (0 = Output)
        Wire.write(0x00); // All 8 pins as outputs
        Wire.endTransmission();

        // Hardware Reset sequence for ST7701 LCD & GT911 Touch, keep CS LOW for 3-wire SPI init
        writeInternalExio(EXIO_LCD_CS); // RST LOW
        delay(20);
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_CS); // RST HIGH
        delay(50);
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST); // Pull LCD_CS LOW for SPI init
    }

    void setBacklightPercent(uint8_t pct)
    {
        uint32_t duty = map(constrain(pct, 0, 100), 0, 100, 0, 255);
        ledcWrite(0, duty); // LEDC Channel 0
    }

    lv_obj_t *createTelltale(lv_obj_t *parent, const char *txt, int x_ofs, int y_ofs)
    {
        lv_obj_t *lbl = lv_label_create(parent);
        lv_label_set_text(lbl, txt);
        lv_obj_align(lbl, LV_ALIGN_CENTER, x_ofs, y_ofs);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0x333333), 0);
        return lbl;
    }

    void setTelltaleState(lv_obj_t *obj, bool active, uint32_t active_hex, bool is_night)
    {
        if (active)
        {
            lv_obj_set_style_text_color(obj, lv_color_hex(active_hex), 0);
        }
        else
        {
            lv_obj_set_style_text_color(obj, is_night ? lv_color_hex(0x222222) : lv_color_hex(0xCFCBC0), 0);
        }
    }

    void applyTheme(bool night)
    {
        current_night_mode = night;
        if (night)
        {
            // Night Mode: Matte black dial + warm vintage amber indices + dimmed PWM
            lv_obj_set_style_bg_color(scr, lv_color_hex(0x080808), 0);
            lv_obj_set_style_bg_color(meter, lv_color_hex(0x0D0D0D), 0);
            lv_obj_set_style_border_color(meter, lv_color_hex(0xFF8C00), 0);
            lv_obj_set_style_text_color(meter, lv_color_hex(0xFF9E1B), 0);
            lv_obj_set_style_text_color(lbl_speed_num, lv_color_hex(0xFF9E1B), 0);
            lv_obj_set_style_text_color(lbl_rpm_text, lv_color_hex(0xFF8C00), 0);
            lv_obj_set_style_text_color(lbl_ticker, lv_color_hex(0xFFB84D), 0);
            setBacklightPercent(g_config.night_brightness);
        }
        else
        {
            // Day Mode: Classic cream/off-white dial + charcoal numerals + 100% PWM
            lv_obj_set_style_bg_color(scr, lv_color_hex(0xE8E4D9), 0);
            lv_obj_set_style_bg_color(meter, lv_color_hex(0xF4F1EA), 0);
            lv_obj_set_style_border_color(meter, lv_color_hex(0x2B2B2B), 0);
            lv_obj_set_style_text_color(meter, lv_color_hex(0x1A1A1A), 0);
            lv_obj_set_style_text_color(lbl_speed_num, lv_color_hex(0x1A1A1A), 0);
            lv_obj_set_style_text_color(lbl_rpm_text, lv_color_hex(0x333333), 0);
            lv_obj_set_style_text_color(lbl_ticker, lv_color_hex(0x1A1A1A), 0);
            setBacklightPercent(g_config.day_brightness);
        }
    }

    static void onScreenTap(lv_event_t *e)
    {
        RetroGaugeUI *ui = (RetroGaugeUI *)lv_event_get_user_data(e);
        ui->ticker_page = (ui->ticker_page + 1) % 4;
    }

public:
    void setBuzzer(bool on)
    {
        if (on)
            writeInternalExio(exio_state & ~EXIO_BUZZER); // Active low or high per transistor
        else
            writeInternalExio(exio_state | EXIO_BUZZER);
    }

    void begin()
    {
        // 1. Setup 20kHz Backlight PWM on GPIO 6
        ledcSetup(0, 20000, 8);
        ledcAttachPin(LCD_BL_PIN, 0);
        setBacklightPercent(0);

        // 2. Reset LCD & Touch via internal TCA9554 (0x20)
        initInternalExio();

        // 3. Start ST7701 RGB Panel & Release SPI CS
        gfx->begin();
        writeInternalExio(EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_CS); // CS HIGH after init
        gfx->fillScreen(BLACK);

        // 4. Start GT911 Touch Controller
        touch.begin();
        touch.setRotation(ROTATION_NORMAL);

        // 5. Allocate Dual LVGL Framebuffers in 8MB PSRAM
        size_t buf_size = SCREEN_WIDTH * 80 * sizeof(lv_color_t);
        buf1 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
        buf2 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
        lv_disp_draw_buf_init(&draw_buf, buf1, buf2, SCREEN_WIDTH * 80);

        static lv_disp_drv_t disp_drv;
        lv_disp_drv_init(&disp_drv);
        disp_drv.hor_res = SCREEN_WIDTH;
        disp_drv.ver_res = SCREEN_HEIGHT;
        disp_drv.flush_cb = lvgl_disp_flush;
        disp_drv.draw_buf = &draw_buf;
        lv_disp_drv_register(&disp_drv);

        static lv_indev_drv_t indev_drv;
        lv_indev_drv_init(&indev_drv);
        indev_drv.type = LV_INDEV_TYPE_POINTER;
        indev_drv.read_cb = lvgl_touch_read;
        lv_indev_drv_register(&indev_drv);

        // 6. Build Round Analog Instrument Cluster UI
        buildDialWidgets();
        applyTheme(false);
        setBacklightPercent(g_config.day_brightness);
        boot_ms = millis();
    }

    void buildDialWidgets()
    {
        scr = lv_scr_act();
        lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(scr, onScreenTap, LV_EVENT_SHORT_CLICKED, this);
        // Outer Vintage Bezel & Analog Speedometer Meter (470x470)
        meter = lv_meter_create(scr);
        lv_obj_center(meter);
        lv_obj_set_size(meter, 470, 470);
        lv_obj_set_style_border_width(meter, 6, 0);
        lv_obj_set_style_pad_all(meter, 14, 0);
        // Speedometer Scale: 0 to 180 km/h across 240-degree sweep
        scale_speed = lv_meter_add_scale(meter);
        lv_meter_set_scale_ticks(meter, scale_speed, 37, 2, 12, lv_palette_main(LV_PALETTE_GREY));
        lv_meter_set_scale_major_ticks(meter, scale_speed, 4, 4, 22, lv_color_hex(0xD9381E), 16);
        lv_meter_set_scale_range(meter, scale_speed, 0, 180, 240, 150);
        // Outer RPM Sweep Arc (0 - 7000 RPM mapped onto 0..180 scale)
        arc_rpm = lv_meter_add_arc(meter, scale_speed, 10, lv_color_hex(0xD9381E), 0);
        lv_meter_set_indicator_start_value(meter, arc_rpm, 0);
        lv_meter_set_indicator_end_value(meter, arc_rpm, 0);
        // Classic Red/Orange Speedometer Needle
        needle_speed = lv_meter_add_needle_line(meter, scale_speed, 5, lv_color_hex(0xD9381E), -28);
        // Center Digital Speed Readout
        lbl_speed_num = lv_label_create(scr);
        lv_label_set_text(lbl_speed_num, "0");
        lv_obj_set_style_text_font(lbl_speed_num, &lv_font_montserrat_48, 0);
        lv_obj_align(lbl_speed_num, LV_ALIGN_CENTER, 0, -22);
        lbl_speed_unit = lv_label_create(scr);
        lv_label_set_text(lbl_speed_unit, g_config.use_mph ? "MPH" : "KM/H");
        lv_obj_set_style_text_font(lbl_speed_unit, &lv_font_montserrat_14, 0);
        lv_obj_align(lbl_speed_unit, LV_ALIGN_CENTER, 0, 14);
        // Digital Tachometer Readout
        lbl_rpm_text = lv_label_create(scr);
        lv_label_set_text(lbl_rpm_text, "0 RPM");
        lv_obj_set_style_text_font(lbl_rpm_text, &lv_font_montserrat_18, 0);
        lv_obj_align(lbl_rpm_text, LV_ALIGN_CENTER, 0, 44);
        // Multi-Page Bottom Ticker (Odo / Trip A / Service / Engine Vitals)
        lbl_ticker = lv_label_create(scr);
        lv_label_set_text(lbl_ticker, "ODO 000000 km");
        lv_obj_set_style_text_font(lbl_ticker, &lv_font_montserrat_18, 0);
        lv_obj_align(lbl_ticker, LV_ALIGN_CENTER, 0, 82);
        // Fuel Level Bar (Bottom Arc/Bar)
        bar_fuel = lv_bar_create(scr);
        lv_obj_set_size(bar_fuel, 130, 10);
        lv_obj_align(bar_fuel, LV_ALIGN_CENTER, 0, 114);
        lv_bar_set_range(bar_fuel, 0, 100);
        lv_obj_set_style_bg_color(bar_fuel, lv_color_hex(0xD9381E), LV_PART_INDICATOR);
        // Top Turn Signals & Trailer Telltale
        tt_left = createTelltale(scr, "< L", -75, -105);
        tt_trailer = createTelltale(scr, "1<->TRL", 0, -115);
        tt_right = createTelltale(scr, "R >", 75, -105);
        // Upper Lighting Telltales (Park, Dim, Bright, Tail, Brake)
        tt_park = createTelltale(scr, "PRK", -88, -72);
        tt_dim = createTelltale(scr, "DIM", -44, -78);
        tt_bright = createTelltale(scr, "HI", 0, -80);
        tt_tail = createTelltale(scr, "TAIL", 44, -78);
        tt_brake = createTelltale(scr, "BRK", 88, -72);
        // Critical Warning Telltales (Low Coolant & Low Oil)
        tt_coolant = createTelltale(scr, "H2O!", -55, 142);
        tt_oil = createTelltale(scr, "OIL!", 55, 142);
        // High-Priority Low Coolant / Over-Temp Override Banner (Hidden until triggered)
        alert_banner = lv_obj_create(scr);
        lv_obj_set_size(alert_banner, 300, 46);
        lv_obj_align(alert_banner, LV_ALIGN_CENTER, 0, 76);
        lv_obj_set_style_bg_color(alert_banner, lv_color_hex(0xCC0000), 0);
        lv_obj_set_style_border_width(alert_banner, 2, 0);
        lv_obj_set_style_border_color(alert_banner, lv_color_hex(0xFFFFFF), 0);
        lv_obj_add_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
        lbl_alert = lv_label_create(alert_banner);
        lv_label_set_text(lbl_alert, "LOW COOLANT LEVEL!");
        lv_obj_set_style_text_color(lbl_alert, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(lbl_alert, &lv_font_montserrat_18, 0);
        lv_obj_center(lbl_alert);
    }
    // Call from Core 1 loop() alongside lv_timer_handler()
    void update()
    {
        uint32_t now = millis();
        uint16_t flags = g_telemetry.status_flags;
        // 1. Check Day/Night Mode Switch
        bool want_night = (flags & FLAG_NIGHT_MODE);
        if (want_night != current_night_mode)
        {
            applyTheme(want_night);
        }
        // 2. 1.5-Second Key-On Self-Test ("Bulb Check")
        if (bulb_check_active)
        {
            uint32_t elapsed = now - boot_ms;
            if (elapsed < 1500)
            {
                // Sweep needles up (0..750ms) and back down (750..1500ms)
                int sweep = (elapsed < 750)
                                ? map(elapsed, 0, 750, 0, 180)
                                : map(elapsed, 750, 1500, 180, 0);
                lv_meter_set_indicator_value(meter, needle_speed, sweep);
                lv_meter_set_indicator_end_value(meter, arc_rpm, sweep);
                lv_bar_set_value(bar_fuel, map(sweep, 0, 180, 0, 100), LV_ANIM_OFF);
                // Illuminate every telltale icon during bulb check
                setTelltaleState(tt_left, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_right, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_trailer, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_park, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_dim, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_bright, true, 0x2979FF, current_night_mode);
                setTelltaleState(tt_tail, true, 0x00E676, current_night_mode);
                setTelltaleState(tt_brake, true, 0xFF1744, current_night_mode);
                setTelltaleState(tt_coolant, true, 0xFF1744, current_night_mode);
                setTelltaleState(tt_oil, true, 0xFF1744, current_night_mode);
                return;
            }
            else
            {
                bulb_check_active = false;
            }
        }
        // 3. Live Speedometer & Tachometer Updates
        float speed = g_telemetry.speed_kmh_x10 / 10.0f;
        if (g_config.use_mph)
            speed *= 0.621371f;
        lv_meter_set_indicator_value(meter, needle_speed, constrain((int)speed, 0, 180));
        lv_label_set_text_fmt(lbl_speed_num, "%d", (int)(speed + 0.5f));
        lv_label_set_text(lbl_speed_unit, g_config.use_mph ? "MPH" : "KM/H");
        // Map 0..7000 RPM onto the 0..180 outer arc
        int rpm_arc_val = map(constrain(g_telemetry.rpm, 0, 7000), 0, 7000, 0, 180);
        lv_meter_set_indicator_end_value(meter, arc_rpm, rpm_arc_val);
        lv_label_set_text_fmt(lbl_rpm_text, "%u RPM", g_telemetry.rpm);
        // 4. Fuel Bar
        lv_bar_set_value(bar_fuel, g_telemetry.fuel_pct, LV_ANIM_ON);
        // 5. Exterior & Trailer Telltale Icons
        setTelltaleState(tt_left, (flags & FLAG_LIGHT_LEFT), 0x00E676, current_night_mode);
        setTelltaleState(tt_right, (flags & FLAG_LIGHT_RIGHT), 0x00E676, current_night_mode);
        setTelltaleState(tt_trailer, (flags & FLAG_TRAILER_C2), 0x00E676, current_night_mode);
        setTelltaleState(tt_park, (flags & FLAG_LIGHT_PARK), 0x00E676, current_night_mode);
        setTelltaleState(tt_dim, (flags & FLAG_LIGHT_DIM), 0x00E676, current_night_mode);
        setTelltaleState(tt_bright, (flags & FLAG_LIGHT_BRIGHT), 0x2979FF, current_night_mode);
        setTelltaleState(tt_tail, (flags & FLAG_LIGHT_TAIL), 0x00E676, current_night_mode);
        setTelltaleState(tt_brake, (flags & FLAG_LIGHT_BRAKE), 0xFF1744, current_night_mode);
        bool coolant_low = (flags & FLAG_COOLANT_LOW);
        bool oil_low = (flags & FLAG_OIL_SW_LOW) && (g_telemetry.rpm > 500);
        setTelltaleState(tt_coolant, coolant_low, 0xFF1744, current_night_mode);
        setTelltaleState(tt_oil, oil_low, 0xFF1744, current_night_mode);
        // 6. Critical Warning Override Banner & Buzzer Pulse
        if (coolant_low)
        {
            lv_obj_clear_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(lbl_alert, "LOW COOLANT LEVEL!");
            // Pulse onboard buzzer 150ms every 3 seconds
            setBuzzer((now % 3000) < 150);
        }
        else if (oil_low)
        {
            lv_obj_clear_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(lbl_alert, "LOW OIL PRESSURE!");
            setBuzzer((now % 1500) < 150);
        }
        else
        {
            lv_obj_add_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
            setBuzzer(false);
        }
        // 7. Bottom Multi-Page Digital Ticker
        switch (ticker_page)
        {
        case 0: // Total Odometer
            lv_label_set_text_fmt(lbl_ticker, "ODO %06lu km", g_telemetry.total_odo_m / 1000);
            break;
        case 1: // Trip A
            lv_label_set_text_fmt(lbl_ticker, "TRIP A %.1f km", g_telemetry.trip_a_m / 1000.0f);
            break;
        case 2: // Service Countdown
            if (g_telemetry.service_rem_km <= 0)
            {
                lv_label_set_text(lbl_ticker, "SERVICE DUE NOW!");
            }
            else
            {
                lv_label_set_text_fmt(lbl_ticker, "SRV IN %ld km", (long)g_telemetry.service_rem_km);
            }
            break;
        case 3: // Engine Vitals (Coolant C, Oil Bar, Battery V)
            lv_label_set_text_fmt(lbl_ticker, "%dC | %.1fb | %.1fV",
                                  g_telemetry.coolant_temp_c_x10 / 10,
                                  g_telemetry.oil_pressure_bar_x10 / 10.0f,
                                  g_telemetry.battery_mv / 1000.0f);
            break;
        }
    }
};