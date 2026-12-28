#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include "config.h"
#include "odometer_fram.h"
#include "sleep_manager.h"
#include "sensors.h"
#include "ble_service.h"
#include "ui_gauge.h"

// ============================================================================
// GLOBAL SHARED STATE & SUBSYSTEM INSTANCES
// ============================================================================
TelemetryPacket g_telemetry = {};
GaugeConfig g_config = {};

OdometerStorage odoStorage;
SleepManager sleepMgr;
SensorManager sensors;
GaugeBleService bleService;
RetroGaugeUI gaugeUI;

HardwareSerial gpsSerial(1);

// ============================================================================
// CORE 0 TASK: REAL-TIME SENSORS, GPS, ODOMETER, SLEEP & BLE (5Hz - 10Hz)
// ============================================================================
void sensorTask(void *pvParameters)
{
    uint32_t last_10hz_ms = 0;
    uint32_t last_5hz_ms = 0;

    for (;;)
    {
        // 1. Continuously drain u-blox GPS UART buffer & sample hardware PCNT RPM
        sensors.feedGpsSerial(gpsSerial);
        sensors.updateRPM();

        uint32_t now = millis();

        // 2. 10Hz Loop: GPS speed/distance, digital telltales, sleep check & BLE notify
        if (now - last_10hz_ms >= 100)
        {
            last_10hz_ms = now;
            sensors.updateGPS(odoStorage);
            sensors.updateDigitalIO();
            odoStorage.checkPeriodicSave();
            sleepMgr.update(odoStorage, gpsSerial);
            bleService.notifyTelemetry();
        }

        // 3. 5Hz Loop: Analog ADS1115 sensors (Coolant Temp, Oil Pressure, Fuel, Battery)
        if (now - last_5hz_ms >= 200)
        {
            last_5hz_ms = now;
            sensors.updateAnalogSensors();
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// ============================================================================
// SETUP (RUNS ON CORE 1 AT BOOT / DEEP-SLEEP WAKE)
// ============================================================================
void setup()
{
    Serial.begin(115200);

    // 1. Immediately power up switched 5V (GPS) & 3.3V (ADS1115/Op-Amps) rails
    sleepMgr.wakePeripherals();

    // 2. Initialize shared I2C bus at 400kHz (GPIO 15 = SDA, GPIO 7 = SCL)
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);

    // 3. Restore CRC32-protected Odometer, Trip Meters & Service Intervals from FRAM/NVS
    odoStorage.begin();

    // 4. Initialize u-blox GPS UART (active when USB is unplugged) & I2C/PCNT sensors
    gpsSerial.begin(115200, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
    sensors.begin();

    // 5. Start BLE 5.0 GATT Server for live telemetry & phone configuration
    bleService.begin(&odoStorage);

    // 6. Initialize LVGL, ST7701 480x480 Round RGB LCD, GT911 Touch & 1.5s Bulb Check
    lv_init();
    gaugeUI.begin(&odoStorage);

    // 7. Pin real-time Sensor, GPS, FRAM, Sleep & BLE loop to Core 0
    xTaskCreatePinnedToCore(
        sensorTask,
        "SensorTask",
        8192,
        NULL,
        2,
        NULL,
        0);

    Serial.println("[BOOT] Retro Car Gauge initialized successfully.");
}

// ============================================================================
// MAIN LOOP (CORE 1 DEDICATED TO 30-60 FPS LVGL UI & NEEDLE RENDERING)
// ============================================================================
void loop()
{
    gaugeUI.update();
    lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(5));
}
