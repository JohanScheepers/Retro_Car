#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "config.h"
#include "odometer_fram.h"
#include "sender_profiles.h"

class GaugeBleService : public NimBLECharacteristicCallbacks
{
private:
    NimBLEServer *pServer = nullptr;
    NimBLECharacteristic *pTelemetryChar = nullptr;
    NimBLECharacteristic *pConfigChar = nullptr;
    OdometerStorage *odoRef = nullptr;

    void applyProfileIndex(uint8_t idx)
    {
        if (idx >= NUM_SENDER_PROFILES)
            return;
        g_config.sender_profile_idx = idx;
        g_telemetry.active_profile_idx = idx;
        if (odoRef)
            odoRef->saveConfigToNVS();
        Serial.printf("[BLE] Switched sender profile to [%u]: %s\n", idx, SENDER_PROFILES[idx].name);
    }

public:
    void begin(OdometerStorage *storage)
    {
        odoRef = storage;
        NimBLEDevice::init(BLE_DEVICE_NAME);
        NimBLEDevice::setPower(ESP_PWR_LVL_P9);

        pServer = NimBLEDevice::createServer();
        NimBLEService *pService = pServer->createService(BLE_SERVICE_UUID);

        pTelemetryChar = pService->createCharacteristic(
            BLE_CHAR_TELEMETRY_UUID,
            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

        pConfigChar = pService->createCharacteristic(
            BLE_CHAR_CONFIG_UUID,
            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
        pConfigChar->setCallbacks(this);

        pService->start();
        NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();
        pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
        pAdvertising->start();
    }

    void notifyTelemetry()
    {
        if (pServer && pServer->getConnectedCount() > 0)
        {
            pTelemetryChar->setValue((uint8_t *)&g_telemetry, sizeof(TelemetryPacket));
            pTelemetryChar->notify();
        }
    }

    // Allows mobile app to read current active profile & config parameters
    void onRead(NimBLECharacteristic *pCharacteristic) override
    {
        if (pCharacteristic != pConfigChar)
            return;
        uint8_t idx = g_config.sender_profile_idx;
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "{\"profile_idx\":%u,\"profile_name\":\"%s\",\"ppr\":%.2f,\"r_ref\":%.1f,\"night_bl\":%u,\"srv_int\":%lu,\"mph\":%d}",
                 idx,
                 SENDER_PROFILES[idx].name,
                 g_config.pulses_per_rev,
                 g_config.r_ref_ohms,
                 g_config.night_brightness,
                 (unsigned long)g_config.service_interval_km,
                 g_config.use_mph ? 1 : 0);
        pConfigChar->setValue((uint8_t *)buf, strlen(buf));
    }

    // Handle configuration writes from the Flutter mobile app
    void onWrite(NimBLECharacteristic *pCharacteristic) override
    {
        std::string rx = pCharacteristic->getValue();
        if (rx.empty() || !odoRef)
            return;

        String cmd = String(rx.c_str());
        cmd.trim();

        if (cmd == "RESET_TRIPA")
        {
            g_telemetry.trip_a_m = 0;
            odoRef->saveNow();
        }
        else if (cmd == "RESET_SERVICE")
        {
            odoRef->resetServiceInterval();
        }
        else if (cmd.startsWith("SET_ODO_KM:"))
        {
            uint32_t km = cmd.substring(11).toInt();
            g_telemetry.total_odo_m = km * 1000UL;
            odoRef->saveNow();
        }
        else if (cmd.startsWith("SET_PPR:"))
        {
            g_config.pulses_per_rev = cmd.substring(8).toFloat();
            odoRef->saveConfigToNVS();
        }
        else if (cmd.startsWith("SET_NIGHT_BL:"))
        {
            g_config.night_brightness = constrain(cmd.substring(13).toInt(), 5, 100);
            odoRef->saveConfigToNVS();
        }
        else if (cmd.startsWith("SET_SRV_INT:"))
        {
            g_config.service_interval_km = cmd.substring(12).toInt();
            odoRef->saveConfigToNVS();
        }
        else if (cmd.startsWith("SET_RREF:"))
        {
            float r = cmd.substring(9).toFloat();
            if (r >= 47.0f && r <= 4700.0f)
            {
                g_config.r_ref_ohms = r;
                odoRef->saveConfigToNVS();
            }
        }
        else if (cmd.startsWith("SET_MPH:"))
        {
            g_config.use_mph = (cmd.substring(8).toInt() == 1);
            odoRef->saveConfigToNVS();
        }
        else if (cmd.startsWith("SET_PROFILE:"))
        {
            // Switch by numeric index: 0=Land Rover, 1=Chev, 2=Ford/Jeep, 3=VDO, 4=Toyota, 5=AutoMeter
            int idx = cmd.substring(12).toInt();
            if (idx >= 0 && idx < NUM_SENDER_PROFILES)
            {
                applyProfileIndex((uint8_t)idx);
            }
        }
        else if (cmd.startsWith("SET_PROFILE_NAME:"))
        {
            // Switch by brand keyword (case-insensitive)
            String name = cmd.substring(17);
            name.toUpperCase();
            if (name.indexOf("LAND") >= 0 || name.indexOf("SMITHS") >= 0)
                applyProfileIndex(0);
            else if (name.indexOf("CHEV") >= 0 || name.indexOf("GM") >= 0)
                applyProfileIndex(1);
            else if (name.indexOf("FORD") >= 0 || name.indexOf("JEEP") >= 0)
                applyProfileIndex(2);
            else if (name.indexOf("VDO") >= 0)
                applyProfileIndex(3);
            else if (name.indexOf("TOYOTA") >= 0 || name.indexOf("NISSAN") >= 0)
                applyProfileIndex(4);
            else if (name.indexOf("AUTO") >= 0 || name.indexOf("SW") >= 0)
                applyProfileIndex(5);
        }
    }
};
