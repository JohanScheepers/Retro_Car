#pragma once
#include <Arduino.h>
#include <Adafruit_FRAM_I2C.h>
#include <Preferences.h>
#include <esp_rom_crc.h>
#include "config.h"
#include "sender_profiles.h"
#include "gauge_styles.h"

VehicleSenderProfile g_custom_profile = {
    "Custom (3-Point)",
    {{240.0f, 0.0f}, {103.0f, 50.0f}, {33.0f, 100.0f}},
    {{287.0f, 40.0f}, {69.0f, 80.0f}, {38.5f, 100.0f}, {22.7f, 120.0f}},
    {{240.0f, 0.0f}, {103.0f, 2.5f}, {33.0f, 5.0f}}};

#pragma pack(push, 1)
struct OdoRecord
{
    uint32_t magic;
    uint32_t sequence;
    uint32_t total_odo_m;
    uint32_t trip_a_m;
    uint32_t trip_b_m;
    uint32_t next_service_km;
    uint32_t crc32;
};
#pragma pack(pop)

class OdometerStorage
{
private:
    Adafruit_FRAM_I2C fram;
    Preferences prefs;
    const uint32_t MAGIC_WORD = 0x52455452; // "RETR"
    const uint16_t SLOT_A_ADDR = 0x0000;
    const uint16_t SLOT_B_ADDR = 0x0040;
    uint32_t current_seq = 0;
    uint32_t last_saved_odo_m = 0;

    uint32_t calcCRC(const OdoRecord &rec)
    {
        return esp_rom_crc32_le(0, (const uint8_t *)&rec, sizeof(OdoRecord) - sizeof(uint32_t));
    }

    bool readSlot(uint16_t addr, OdoRecord &rec)
    {
        uint8_t *ptr = (uint8_t *)&rec;
        for (size_t i = 0; i < sizeof(OdoRecord); i++)
        {
            ptr[i] = fram.read(addr + i);
        }
        return (rec.magic == MAGIC_WORD && rec.crc32 == calcCRC(rec));
    }

    void writeSlot(uint16_t addr, const OdoRecord &rec)
    {
        const uint8_t *ptr = (const uint8_t *)&rec;
        for (size_t i = 0; i < sizeof(OdoRecord); i++)
        {
            fram.write(addr + i, ptr[i]);
        }
    }

public:
    uint32_t trip_b_m = 0;

    bool begin()
    {
        prefs.begin("retrogauge", false);
        g_config.pulses_per_rev = prefs.getFloat("ppr", 2.0f);
        g_config.night_brightness = prefs.getUChar("night_bl", 20);
        g_config.day_brightness = prefs.getUChar("day_bl", 100);
        g_config.use_mph = prefs.getBool("mph", false);
        g_config.service_interval_km = prefs.getUInt("srv_int", 10000);
        g_config.r_ref_ohms = prefs.getFloat("r_ref", 220.0f);

        if (prefs.getBytesLength("cust_fuel") == sizeof(g_custom_profile.fuel))
        {
            prefs.getBytes("cust_fuel", g_custom_profile.fuel, sizeof(g_custom_profile.fuel));
        }
        if (prefs.getBytesLength("cust_cool") == sizeof(g_custom_profile.coolant))
        {
            prefs.getBytes("cust_cool", g_custom_profile.coolant, sizeof(g_custom_profile.coolant));
        }
        if (prefs.getBytesLength("cust_oil") == sizeof(g_custom_profile.oil))
        {
            prefs.getBytes("cust_oil", g_custom_profile.oil, sizeof(g_custom_profile.oil));
        }

        uint8_t saved_prof = prefs.getUChar("profile", 0);
        g_config.sender_profile_idx = (saved_prof < TOTAL_PROFILES) ? saved_prof : 0;
        g_telemetry.active_profile_idx = g_config.sender_profile_idx;

        uint8_t saved_gauge = prefs.getUChar("gauge_style", 0);
        g_config.gauge_style_idx = (saved_gauge < GAUGE_STYLE_COUNT) ? saved_gauge : 0;
        g_telemetry.active_gauge_idx = g_config.gauge_style_idx;

        if (!fram.begin(I2C_ADDR_FRAM))
        {
            Serial.println("[FRAM] ERROR: MB85RC256V not found at 0x50!");
            return false;
        }

        OdoRecord recA, recB;
        bool validA = readSlot(SLOT_A_ADDR, recA);
        bool validB = readSlot(SLOT_B_ADDR, recB);

        if (validA && (!validB || recA.sequence >= recB.sequence))
        {
            g_telemetry.total_odo_m = recA.total_odo_m;
            g_telemetry.trip_a_m = recA.trip_a_m;
            trip_b_m = recA.trip_b_m;
            g_config.next_service_km = recA.next_service_km;
            current_seq = recA.sequence;
        }
        else if (validB)
        {
            g_telemetry.total_odo_m = recB.total_odo_m;
            g_telemetry.trip_a_m = recB.trip_a_m;
            trip_b_m = recB.trip_b_m;
            g_config.next_service_km = recB.next_service_km;
            current_seq = recB.sequence;
        }
        else
        {
            g_telemetry.total_odo_m = 0;
            g_telemetry.trip_a_m = 0;
            trip_b_m = 0;
            g_config.next_service_km = g_config.service_interval_km;
            saveNow();
        }
        last_saved_odo_m = g_telemetry.total_odo_m;
        return true;
    }

    void saveNow()
    {
        current_seq++;
        OdoRecord rec;
        rec.magic = MAGIC_WORD;
        rec.sequence = current_seq;
        rec.total_odo_m = g_telemetry.total_odo_m;
        rec.trip_a_m = g_telemetry.trip_a_m;
        rec.trip_b_m = trip_b_m;
        rec.next_service_km = g_config.next_service_km;
        rec.crc32 = calcCRC(rec);

        uint16_t targetAddr = (current_seq % 2 == 0) ? SLOT_A_ADDR : SLOT_B_ADDR;
        writeSlot(targetAddr, rec);
        last_saved_odo_m = g_telemetry.total_odo_m;
    }

    void checkPeriodicSave()
    {
        if ((g_telemetry.total_odo_m - last_saved_odo_m) >= 100)
        {
            saveNow();
        }
    }

    void saveConfigToNVS()
    {
        prefs.putFloat("ppr", g_config.pulses_per_rev);
        prefs.putUChar("night_bl", g_config.night_brightness);
        prefs.putUChar("day_bl", g_config.day_brightness);
        prefs.putBool("mph", g_config.use_mph);
        prefs.putUInt("srv_int", g_config.service_interval_km);
        prefs.putUChar("profile", g_config.sender_profile_idx);
        prefs.putUChar("gauge_style", g_config.gauge_style_idx);
        prefs.putFloat("r_ref", g_config.r_ref_ohms);
        g_telemetry.active_profile_idx = g_config.sender_profile_idx;
        g_telemetry.active_gauge_idx = g_config.gauge_style_idx;
        saveNow();
    }

    void saveCustomCurvesToNVS()
    {
        prefs.putBytes("cust_fuel", g_custom_profile.fuel, sizeof(g_custom_profile.fuel));
        prefs.putBytes("cust_cool", g_custom_profile.coolant, sizeof(g_custom_profile.coolant));
        prefs.putBytes("cust_oil", g_custom_profile.oil, sizeof(g_custom_profile.oil));
        saveConfigToNVS();
    }

    void resetServiceInterval()
    {
        uint32_t current_km = g_telemetry.total_odo_m / 1000;
        g_config.next_service_km = current_km + g_config.service_interval_km;
        saveNow();
    }
};
