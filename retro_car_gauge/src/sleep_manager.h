#pragma once
#include <Arduino.h>
#include <esp_sleep.h>
#include "config.h"
#include "odometer_fram.h"

class SleepManager
{
private:
    uint32_t ign_off_since_ms = 0;

    // Sends UBX-RXM-PMREQ (Backup mode indefinitely until UART activity/power cycle)
    void putGpsToSleep(HardwareSerial &gpsSerial)
    {
        const uint8_t ubx_pmreq[] = {
            0xB5, 0x62,             // UBX Sync Chars
            0x02, 0x41,             // Class: RXM (0x02), ID: PMREQ (0x41)
            0x08, 0x00,             // Payload Length: 8 bytes
            0x00, 0x00, 0x00, 0x00, // Duration: 0 (infinite)
            0x02, 0x00, 0x00, 0x00, // Flags: backup (bit 1)
            0x4D, 0x3B              // Checksum CK_A, CK_B
        };
        gpsSerial.write(ubx_pmreq, sizeof(ubx_pmreq));
        gpsSerial.flush();
        delay(50);
    }

public:
    void wakePeripherals()
    {
        pinMode(PIN_PERIPH_PWR_EN, OUTPUT);
        digitalWrite(PIN_PERIPH_PWR_EN, LOW); // Turns ON AO3401A P-MOSFETs (5V & 3.3V)
        pinMode(PIN_IGN_WAKE_SENSE, INPUT);   // External 10k pull-up on optocoupler
        delay(50);                            // Allow rails to stabilize
    }

    // Call periodically in Sensor Loop; enters deep sleep if IGN+ is off for >3s
    void update(OdometerStorage &odoStorage, HardwareSerial &gpsSerial)
    {
        // Optocoupler pulls GPIO 20 LOW when IGN+ is 12V
        bool ign_is_on = (digitalRead(PIN_IGN_WAKE_SENSE) == LOW);

        if (ign_is_on)
        {
            ign_off_since_ms = 0;
            return;
        }

        if (ign_off_since_ms == 0)
        {
            ign_off_since_ms = millis();
        }
        else if ((millis() - ign_off_since_ms) > 3000)
        {
            Serial.println("[SLEEP] Ignition OFF confirmed. Saving data & sleeping...");

            // 1. Commit final odometer & service data
            odoStorage.saveNow();

            // 2. Put u-blox GPS into low-power backup mode
            putGpsToSleep(gpsSerial);

            // 3. Cut peripheral 5V and 3.3V power via P-MOSFETs
            digitalWrite(PIN_PERIPH_PWR_EN, HIGH);

            // 4. Configure ext0 wake-up when GPIO 20 goes LOW (IGN+ turns back ON)
            esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_IGN_WAKE_SENSE, 0);

            Serial.flush();
            esp_deep_sleep_start();
        }
    }
};
