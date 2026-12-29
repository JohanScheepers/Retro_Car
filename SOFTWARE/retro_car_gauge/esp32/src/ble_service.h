#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "config.h"
#include "odometer_fram.h"
#include "sender_profiles.h"
#include "gauge_styles.h"

class GaugeBleService : public NimBLECharacteristicCallbacks
{
private:
    NimBLEServer *pServer = nullptr;
    NimBLECharacteristic *pTelemetryChar = nullptr;
    NimBLECharacteristic *pConfigChar = nullptr;
    OdometerStorage *odoRef = nullptr;

    const char *getActiveProfileName(uint8_t idx)
    {
        if (idx == CUSTOM_PROFILE_IDX)
            return g_custom_profile.name;
        if (idx < NUM_BUILTIN_PROFILES)
            return SENDER_PROFILES[idx].name;
        return SENDER_PROFILES[0].name;
    }

    void applyProfileIndex(uint8_t idx)
    {
        if (idx >= TOTAL_PROFILES)
            return;
        g_config.sender_profile_idx = idx;
        g_telemetry.active_profile_idx = idx;
        if (odoRef)
            odoRef->saveConfigToNVS();
        Serial.printf("[BLE] Switched sender profile to [%u]: %s\n", idx, getActiveProfileName(idx));
    }

    void applyGaugeStyleIndex(uint8_t idx)
    {
        if (idx >= GAUGE_STYLE_COUNT)
            return;
        g_config.gauge_style_idx = idx;
        g_telemetry.active_gauge_idx = idx;
        if (odoRef)
            odoRef->saveConfigToNVS();
        Serial.printf("[BLE] Switched gauge style to [%u]: %s\n", idx, GAUGE_STYLES[idx].display_name);
    }

    bool parse3PointCurve(const String &payload, CalPoint *target)
    {
        float vals[6];
        int start = 0;
        for (int i = 0; i < 6; i++)
        {
            int comma = payload.indexOf(',', start);
            if (comma < 0 && i < 5)
                return false;
            String token = (comma < 0) ? payload.substring(start) : payload.substring(start, comma);
            vals[i] = token.toFloat();
            start = comma + 1;
        }
        target[0] = {vals[0], vals[1]};
        target[1] = {vals[2], vals[3]};
        target[2] = {vals[4], vals[5]};
        return true;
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

    void onRead(NimBLECharacteristic *pCharacteristic) override
    {
        if (pCharacteristic != pConfigChar)
            return;
        uint8_t idx = g_config.sender_profile_idx;
        uint8_t g_idx = (g_config.gauge_style_idx < GAUGE_STYLE_COUNT) ? g_config.gauge_style_idx : 0;
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "{\"profile_idx\":%u,\"profile_name\":\"%s\",\"gauge_style\":%u,\"gauge_name\":\"%s\",\"ppr\":%.2f,\"r_ref\":%.1f,\"night_bl\":%u,\"srv_int\":%lu,\"mph\":%d}",
                 idx,
                 getActiveProfileName(idx),
                 g_idx,
                 GAUGE_STYLES[g_idx].id_name,
                 g_config.pulses_per_rev,
                 g_config.r_ref_ohms,
                 g_config.night_brightness,
                 (unsigned long)g_config.service_interval_km,
                 g_config.use_mph ? 1 : 0);
        pConfigChar->setValue((uint8_t *)buf, strlen(buf));
    }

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
            int idx = cmd.substring(12).toInt();
            if (idx >= 0 && idx < TOTAL_PROFILES)
            {
                applyProfileIndex((uint8_t)idx);
            }
        }
        else if (cmd.startsWith("SET_PROFILE_NAME:"))
        {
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
            else if (name.indexOf("CUSTOM") >= 0)
                applyProfileIndex(CUSTOM_PROFILE_IDX);
        }
        else if (cmd.startsWith("SET_GAUGE_STYLE:"))
        {
            int idx = cmd.substring(16).toInt();
            if (idx >= 0 && idx < GAUGE_STYLE_COUNT)
            {
                applyGaugeStyleIndex((uint8_t)idx);
            }
        }
        else if (cmd.startsWith("SET_GAUGE_NAME:"))
        {
            String name = cmd.substring(15);
            name.toUpperCase();
            if (name.indexOf("SERIES_I") >= 0 || name.indexOf("SERIES1") >= 0 || name.indexOf("JAEGER") >= 0)
                applyGaugeStyleIndex(GAUGE_LAND_ROVER_SERIES_I);
            else if (name.indexOf("SMITHS") >= 0 || name.indexOf("SERIES") >= 0)
                applyGaugeStyleIndex(GAUGE_LAND_ROVER_SMITHS);
            else if (name.indexOf("DEFENDER") >= 0)
                applyGaugeStyleIndex(GAUGE_LAND_ROVER_DEFENDER);
            else if (name.indexOf("RANGE") >= 0)
                applyGaugeStyleIndex(GAUGE_RANGE_ROVER);
            else if (name.indexOf("CHEV") >= 0 || name.indexOf("GM") >= 0)
                applyGaugeStyleIndex(GAUGE_CHEVROLET_GM);
            else if (name.indexOf("FORD") >= 0)
                applyGaugeStyleIndex(GAUGE_FORD_CLASSIC);
            else if (name.indexOf("TOYOTA") >= 0 || name.indexOf("HILUX") >= 0 || name.indexOf("LANDCRUISER") >= 0)
                applyGaugeStyleIndex(GAUGE_TOYOTA_LANDCRUISER);
            else if (name.indexOf("WILLYS") >= 0 || name.indexOf("JEEP") >= 0)
                applyGaugeStyleIndex(GAUGE_WILLYS_JEEP);
            else if (name.indexOf("GENERIC") >= 0 || name.indexOf("CUSTOM") >= 0 || name.indexOf("RETRO") >= 0 || name.indexOf("VDO") >= 0)
                applyGaugeStyleIndex(GAUGE_GENERIC);
        }
        else if (cmd.startsWith("SET_CUSTOM_CURVE:"))
        {
            // Format: SET_CUSTOM_CURVE:FUEL:240,0,103,50,33,100
            String body = cmd.substring(17);
            int sep = body.indexOf(':');
            if (sep > 0)
            {
                String sensor = body.substring(0, sep);
                String data = body.substring(sep + 1);
                bool ok = false;

                if (sensor == "FUEL")
                    ok = parse3PointCurve(data, g_custom_profile.fuel);
                else if (sensor == "COOLANT")
                    ok = parse3PointCurve(data, g_custom_profile.coolant);
                else if (sensor == "OIL")
                    ok = parse3PointCurve(data, g_custom_profile.oil);

                if (ok)
                {
                    g_config.sender_profile_idx = CUSTOM_PROFILE_IDX;
                    g_telemetry.active_profile_idx = CUSTOM_PROFILE_IDX;
                    odoRef->saveCustomCurvesToNVS();
                    Serial.printf("[BLE] Saved custom 3-point curve for %s\n", sensor.c_str());
                }
            }
        }
    }
};
