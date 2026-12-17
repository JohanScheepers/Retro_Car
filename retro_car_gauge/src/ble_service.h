#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include "config.h"
#include "odometer_fram.h"

class GaugeBleService : public NimBLECharacteristicCallbacks
{
private:
    NimBLEServer *pServer = nullptr;
    NimBLECharacteristic *pTelemetryChar = nullptr;
    NimBLECharacteristic *pConfigChar = nullptr;
    OdometerStorage *odoRef = nullptr;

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
    }
};
