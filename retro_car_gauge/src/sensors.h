#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <PCF8574.h>
#include <TinyGPSPlus.h>
#include <driver/pcnt.h>
#include "config.h"
#include "odometer_fram.h"
#include "sender_profiles.h"

class SensorManager
{
private:
    Adafruit_ADS1115 ads;
    PCF8574 pcfEngine{I2C_ADDR_PCF_ENGINE};
    PCF8574 pcfLights{I2C_ADDR_PCF_LIGHTS};
    TinyGPSPlus gps;

    // Filtering & Debounce Timers
    float fuel_ema = 50.0f;
    float coolant_ema = 25.0f;
    float oil_ema = 0.0f;
    uint32_t last_rpm_ms = 0;
    uint32_t last_gps_ms = 0;
    uint32_t coolant_low_timer_ms = 0;
    uint32_t headlight_debounce_ms = 0;
    bool pending_night_mode = false;

    void setupPCNT()
    {
        pcnt_config_t pcnt_config = {
            .pulse_gpio_num = PIN_RPM_PULSE_IN,
            .ctrl_gpio_num = PCNT_PIN_NOT_USED,
            .lctrl_mode = PCNT_MODE_KEEP,
            .hctrl_mode = PCNT_MODE_KEEP,
            .pos_mode = PCNT_COUNT_DIS,
            .neg_mode = PCNT_COUNT_INC, // Count falling edges from optocoupler
            .counter_h_lim = 32767,
            .counter_l_lim = 0,
            .unit = PCNT_UNIT_0,
            .channel = PCNT_CHANNEL_0,
        };
        pcnt_unit_config(&pcnt_config);
        pcnt_set_filter_value(PCNT_UNIT_0, 1000); // ~12.5us hardware glitch filter
        pcnt_filter_enable(PCNT_UNIT_0);
        pcnt_counter_pause(PCNT_UNIT_0);
        pcnt_counter_clear(PCNT_UNIT_0);
        pcnt_counter_resume(PCNT_UNIT_0);
    }

    // Converts voltage divider midpoint reading into sender resistance (Ohms)
    // Circuit: 3.3V -> R_ref -> ADC_Pin -> Sender -> GND
    float voltsToOhms(float volts)
    {
        const float v_supply = 3.30f;
        if (volts <= 0.002f)
            return 0.0f; // Short to ground (0 Ohm)
        if (volts >= (v_supply - 0.02f))
            return 9999.0f; // Open circuit / disconnected sender
        return g_config.r_ref_ohms * (volts / (v_supply - volts));
    }

    const VehicleSenderProfile &activeProfile()
    {
        uint8_t idx = (g_config.sender_profile_idx < NUM_SENDER_PROFILES)
                          ? g_config.sender_profile_idx
                          : 0;
        return SENDER_PROFILES[idx];
    }

public:
    void begin()
    {
        ads.begin(I2C_ADDR_ADS1115);
        ads.setGain(GAIN_ONE); // +/- 4.096V range
        pcfEngine.begin();
        pcfLights.begin();
        setupPCNT();
        last_rpm_ms = millis();
        last_gps_ms = millis();
    }

    void feedGpsSerial(HardwareSerial &gpsSerial)
    {
        while (gpsSerial.available() > 0)
        {
            gps.encode(gpsSerial.read());
        }
    }

    void updateRPM()
    {
        uint32_t now = millis();
        uint32_t dt = now - last_rpm_ms;
        if (dt >= 100)
        {
            int16_t pulses = 0;
            pcnt_get_counter_value(PCNT_UNIT_0, &pulses);
            pcnt_counter_clear(PCNT_UNIT_0);

            float pps = (pulses * 1000.0f) / (float)dt;
            float raw_rpm = (pps * 60.0f) / g_config.pulses_per_rev;
            g_telemetry.rpm = (uint16_t)(0.7f * g_telemetry.rpm + 0.3f * raw_rpm);
            last_rpm_ms = now;
        }
    }

    void updateGPS(OdometerStorage &odoStorage)
    {
        uint32_t now = millis();
        uint32_t dt_ms = now - last_gps_ms;
        last_gps_ms = now;

        if (gps.location.isValid() && gps.hdop.hdop() < 3.0)
        {
            g_telemetry.status_flags |= FLAG_GPS_FIX;
            double kmh = gps.speed.kmph();

            if (kmh < 2.5)
                kmh = 0.0;
            g_telemetry.speed_kmh_x10 = (uint16_t)(kmh * 10.0);

            if (kmh > 0.0 && dt_ms < 2000)
            {
                static double sub_meter_acc = 0.0;
                sub_meter_acc += (kmh / 3.6) * (dt_ms / 1000.0);
                if (sub_meter_acc >= 1.0)
                {
                    uint32_t whole_m = (uint32_t)sub_meter_acc;
                    sub_meter_acc -= whole_m;
                    g_telemetry.total_odo_m += whole_m;
                    g_telemetry.trip_a_m += whole_m;
                    odoStorage.trip_b_m += whole_m;
                }
            }
        }
        else
        {
            g_telemetry.status_flags &= ~FLAG_GPS_FIX;
        }

        int32_t current_km = g_telemetry.total_odo_m / 1000;
        g_telemetry.service_rem_km = (int32_t)g_config.next_service_km - current_km;
        if (g_telemetry.service_rem_km <= 0)
        {
            g_telemetry.status_flags |= FLAG_SERVICE_DUE;
        }
        else
        {
            g_telemetry.status_flags &= ~FLAG_SERVICE_DUE;
        }
    }

    void updateAnalogSensors()
    {
        float v0 = ads.computeVolts(ads.readADC_SingleEnded(0)); // Coolant Temp
        float v1 = ads.computeVolts(ads.readADC_SingleEnded(1)); // Oil Pressure
        float v2 = ads.computeVolts(ads.readADC_SingleEnded(2)); // Fuel Level
        float v3 = ads.computeVolts(ads.readADC_SingleEnded(3)); // Battery Voltage

        float ohms_coolant = voltsToOhms(v0);
        float ohms_oil = voltsToOhms(v1);
        float ohms_fuel = voltsToOhms(v2);

        const VehicleSenderProfile &prof = activeProfile();

        float raw_coolant = constrain(interpolateCurve(ohms_coolant, prof.coolant, 4), -20.0f, 150.0f);
        float raw_oil = constrain(interpolateCurve(ohms_oil, prof.oil, 3), 0.0f, 10.0f);
        float raw_fuel = constrain(interpolateCurve(ohms_fuel, prof.fuel, 3), 0.0f, 100.0f);

        coolant_ema = 0.90f * coolant_ema + 0.10f * raw_coolant;
        oil_ema = 0.85f * oil_ema + 0.15f * raw_oil;
        fuel_ema = 0.98f * fuel_ema + 0.02f * raw_fuel; // Heavy tank slosh damping

        g_telemetry.coolant_temp_c_x10 = (int16_t)(coolant_ema * 10.0f);
        g_telemetry.oil_pressure_bar_x10 = (uint16_t)(oil_ema * 10.0f);
        g_telemetry.fuel_pct = (uint8_t)(fuel_ema + 0.5f);

        // A3 Voltage Divider: 47k / 10k -> Ratio = 5.7
        g_telemetry.battery_mv = (uint16_t)(v3 * 5.7f * 1000.0f);
    }

    void updateDigitalIO()
    {
        uint8_t eng = pcfEngine.read8();
        uint8_t lgt = pcfLights.read8();

        // 1. Headlight Day/Night Sense (P0) with 250ms debounce
        bool raw_night = !(eng & (1 << 0));
        if (raw_night != pending_night_mode)
        {
            pending_night_mode = raw_night;
            headlight_debounce_ms = millis();
        }
        else if ((millis() - headlight_debounce_ms) > 250)
        {
            if (pending_night_mode)
                g_telemetry.status_flags |= FLAG_NIGHT_MODE;
            else
                g_telemetry.status_flags &= ~FLAG_NIGHT_MODE;
        }

        // 2. Metal Radiator Float Switch (P1: HIGH = Low Coolant) with 5.0s slosh debounce
        bool float_open = (eng & (1 << 1));
        if (float_open)
        {
            if (coolant_low_timer_ms == 0)
                coolant_low_timer_ms = millis();
            else if ((millis() - coolant_low_timer_ms) > 5000)
            {
                g_telemetry.status_flags |= FLAG_COOLANT_LOW;
            }
        }
        else
        {
            coolant_low_timer_ms = 0;
            g_telemetry.status_flags &= ~FLAG_COOLANT_LOW;
        }

        // 3. Oil Switch (P2) & Handbrake (P3)
        if (!(eng & (1 << 2)))
            g_telemetry.status_flags |= FLAG_OIL_SW_LOW;
        else
            g_telemetry.status_flags &= ~FLAG_OIL_SW_LOW;

        if (!(eng & (1 << 3)))
            g_telemetry.status_flags |= FLAG_HANDBRAKE;
        else
            g_telemetry.status_flags &= ~FLAG_HANDBRAKE;

        // 4. Exterior & Trailer Lights (PCF8574 #2 @ 0x22)
        uint16_t light_mask = 0;
        if (!(lgt & (1 << 0)))
            light_mask |= FLAG_LIGHT_PARK;
        if (!(lgt & (1 << 1)))
            light_mask |= FLAG_LIGHT_TAIL;
        if (!(lgt & (1 << 2)))
            light_mask |= FLAG_LIGHT_DIM;
        if (!(lgt & (1 << 3)))
            light_mask |= FLAG_LIGHT_BRIGHT;
        if (!(lgt & (1 << 4)))
            light_mask |= FLAG_LIGHT_LEFT;
        if (!(lgt & (1 << 5)))
            light_mask |= FLAG_LIGHT_RIGHT;
        if (!(lgt & (1 << 6)))
            light_mask |= FLAG_LIGHT_BRAKE;
        if (!(lgt & (1 << 7)))
            light_mask |= FLAG_TRAILER_C2;

        const uint16_t ALL_LIGHTS = FLAG_LIGHT_PARK | FLAG_LIGHT_TAIL | FLAG_LIGHT_DIM |
                                    FLAG_LIGHT_BRIGHT | FLAG_LIGHT_LEFT | FLAG_LIGHT_RIGHT |
                                    FLAG_LIGHT_BRAKE | FLAG_TRAILER_C2;
        g_telemetry.status_flags = (g_telemetry.status_flags & ~ALL_LIGHTS) | light_mask;
    }
};
