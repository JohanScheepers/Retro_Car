#pragma once
#include <Arduino.h>

// ============================================================================
// WAVESHARE ESP32-S3-TOUCH-LCD-2.8C PIN MAPPING (Matches wiring.md)
// ============================================================================
#define PIN_I2C_SDA 15
#define PIN_I2C_SCL 7

#define PIN_GPS_TX 43 // Connects to u-blox RX (Active when USB unplugged)
#define PIN_GPS_RX 44 // Connects to u-blox TX

#define PIN_PERIPH_PWR_EN 19  // LOW = Peripheral 5V/3.3V ON, HIGH = Deep Sleep OFF
#define PIN_IGN_WAKE_SENSE 20 // RTC GPIO: LOW = IGN ON (Opto pulled low), HIGH = IGN OFF
#define PIN_RPM_PULSE_IN 0    // Hardware PCNT input (Opto pulled low on pulse)

// ============================================================================
// I2C DEVICE ADDRESSES
// ============================================================================
#define I2C_ADDR_INTERNAL_IO 0x20 // Waveshare onboard TCA9554 (EXIO8 = Buzzer)
#define I2C_ADDR_PCF_ENGINE 0x21  // PCF8574 #1: Engine & Core Warnings
#define I2C_ADDR_PCF_LIGHTS 0x22  // PCF8574 #2: Exterior & Trailer Lighting
#define I2C_ADDR_ADS1115 0x48     // 16-bit 4-ch ADC
#define I2C_ADDR_FRAM 0x50        // MB85RC256V 32KB FRAM

// ============================================================================
// BLE GATT UUIDs (Matches Flutter App Profile)
// ============================================================================
#define BLE_DEVICE_NAME "RetroGauge-S3"
#define BLE_SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CHAR_TELEMETRY_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define BLE_CHAR_CONFIG_UUID "1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e"

// ============================================================================
// SHARED TELEMETRY & CONFIGURATION STRUCTS
// ============================================================================
#pragma pack(push, 1)
struct TelemetryPacket
{
    uint16_t rpm;                  // Engine RPM
    uint16_t speed_kmh_x10;        // GPS Speed * 10 (e.g., 854 = 85.4 km/h)
    int16_t coolant_temp_c_x10;    // Coolant Temp * 10
    uint16_t oil_pressure_bar_x10; // Oil Pressure * 10
    uint8_t fuel_pct;              // 0 - 100%
    uint16_t battery_mv;           // Battery voltage in mV
    uint32_t total_odo_m;          // Total Odometer in meters
    uint32_t trip_a_m;             // Trip A in meters
    uint32_t trip_b_m;             // Trip B in meters
    int32_t service_rem_km;        // Km remaining until next service
    uint16_t status_flags;         // Bitmask of lights, warnings & day/night mode
    uint8_t active_profile_idx;    // Currently selected SENDER_PROFILES index (0..5)
    uint8_t active_gauge_idx;      // Currently selected GAUGE_STYLES index (0..7)
};
#pragma pack(pop)

// Status Flag Bit Definitions
enum StatusBits : uint16_t
{
    FLAG_NIGHT_MODE = (1 << 0),
    FLAG_COOLANT_LOW = (1 << 1),
    FLAG_OIL_SW_LOW = (1 << 2),
    FLAG_HANDBRAKE = (1 << 3),
    FLAG_LIGHT_PARK = (1 << 4),
    FLAG_LIGHT_TAIL = (1 << 5),
    FLAG_LIGHT_DIM = (1 << 6),
    FLAG_LIGHT_BRIGHT = (1 << 7),
    FLAG_LIGHT_LEFT = (1 << 8),
    FLAG_LIGHT_RIGHT = (1 << 9),
    FLAG_LIGHT_BRAKE = (1 << 10),
    FLAG_TRAILER_C2 = (1 << 11),
    FLAG_GPS_FIX = (1 << 12),
    FLAG_SERVICE_DUE = (1 << 13)
};

struct GaugeConfig
{
    float pulses_per_rev = 2.0f;          // 2.0 = 4-cyl 4-stroke petrol; adjust for Diesel W
    uint8_t night_brightness = 20;        // 5 - 50% PWM
    uint8_t day_brightness = 100;         // 50 - 100% PWM
    bool use_mph = false;                 // false = km/h, true = mph
    uint32_t service_interval_km = 10000; // Default 10,000 km service interval
    uint32_t next_service_km = 10000;     // Odometer target for next service
    uint8_t sender_profile_idx = 0;       // 0=Land Rover, 1=Chev, 2=Ford/Jeep, 3=VDO, 4=Toyota, 5=AutoMeter
    uint8_t gauge_style_idx = 0;          // 0=LR Smiths, 1=Defender, 2=Range Rover, 3=Chevy, 4=Ford, 5=Toyota, 6=Willys, 7=Custom
    float r_ref_ohms = 220.0f;            // Divider reference resistor value in Ohms
};

extern TelemetryPacket g_telemetry;
extern GaugeConfig g_config;
