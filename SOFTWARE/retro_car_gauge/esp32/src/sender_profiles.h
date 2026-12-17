#pragma once
#include <Arduino.h>

struct CalPoint
{
    float ohms;
    float value;
};

struct VehicleSenderProfile
{
    const char *name;
    CalPoint fuel[3];    // Empty (0%), Half (50%), Full (100%)
    CalPoint coolant[4]; // 40C, 80C, 100C, 120C (or 3-point custom)
    CalPoint oil[3];     // 0 Bar, 2.5 Bar, 5.0 Bar
};

// Piecewise-linear interpolation helper (handles both rising and falling ohm curves)
inline float interpolateCurve(float ohms, const CalPoint *pts, int count)
{
    bool rising = (pts[count - 1].ohms > pts[0].ohms);

    if (rising)
    {
        if (ohms <= pts[0].ohms)
            return pts[0].value;
        if (ohms >= pts[count - 1].ohms)
            return pts[count - 1].value;
        for (int i = 0; i < count - 1; i++)
        {
            if (ohms >= pts[i].ohms && ohms <= pts[i + 1].ohms)
            {
                float t = (ohms - pts[i].ohms) / (pts[i + 1].ohms - pts[i].ohms);
                return pts[i].value + t * (pts[i + 1].value - pts[i].value);
            }
        }
    }
    else
    {
        if (ohms >= pts[0].ohms)
            return pts[0].value;
        if (ohms <= pts[count - 1].ohms)
            return pts[count - 1].value;
        for (int i = 0; i < count - 1; i++)
        {
            if (ohms <= pts[i].ohms && ohms >= pts[i + 1].ohms)
            {
                float t = (pts[i].ohms - ohms) / (pts[i].ohms - pts[i + 1].ohms);
                return pts[i].value + t * (pts[i + 1].value - pts[i].value);
            }
        }
    }
    return pts[0].value;
}

// ============================================================================
// BUILT-IN CLASSIC & AFTERMARKET VEHICLE SENDER PROFILES
// ============================================================================
static const VehicleSenderProfile SENDER_PROFILES[] = {
    // 0: Land Rover (Smiths Series / Defender)
    {
        "Land Rover (Smiths)",
        {{240.0f, 0.0f}, {68.0f, 50.0f}, {20.0f, 100.0f}},
        {{550.0f, 40.0f}, {95.0f, 80.0f}, {50.0f, 100.0f}, {30.0f, 120.0f}},
        {{240.0f, 0.0f}, {115.0f, 2.5f}, {45.0f, 5.0f}}},
    // 1: Chev / GM (1965-1997 Standard)
    {
        "Chev / GM (65-97)",
        {{0.0f, 0.0f}, {45.0f, 50.0f}, {90.0f, 100.0f}},
        {{1450.0f, 40.0f}, {320.0f, 80.0f}, {177.0f, 100.0f}, {105.0f, 120.0f}},
        {{0.0f, 0.0f}, {40.0f, 2.5f}, {80.0f, 5.0f}}},
    // 2: Ford (Pre-1987) & Jeep (CJ / YJ / AMC)
    {
        "Ford / Jeep (Classic)",
        {{73.0f, 0.0f}, {23.0f, 50.0f}, {10.0f, 100.0f}},
        {{180.0f, 40.0f}, {32.0f, 80.0f}, {18.0f, 100.0f}, {10.0f, 120.0f}},
        {{73.0f, 0.0f}, {28.0f, 2.5f}, {13.0f, 5.0f}}},
    // 3: VDO Standard (European / Mercedes / VW / Aftermarket 0-5 Bar)
    {
        "VDO (10-180 Ohm)",
        {{10.0f, 0.0f}, {95.0f, 50.0f}, {180.0f, 100.0f}},
        {{287.0f, 40.0f}, {69.0f, 80.0f}, {38.5f, 100.0f}, {22.7f, 120.0f}},
        {{10.0f, 0.0f}, {95.0f, 2.5f}, {180.0f, 5.0f}}},
    // 4: Toyota / Nissan (Classic Land Cruiser / Hilux / Patrol)
    {
        "Toyota / Nissan",
        {{110.0f, 0.0f}, {32.0f, 50.0f}, {3.0f, 100.0f}},
        {{310.0f, 40.0f}, {75.0f, 80.0f}, {42.0f, 100.0f}, {25.0f, 120.0f}},
        {{10.0f, 0.0f}, {95.0f, 2.5f}, {180.0f, 5.0f}}},
    // 5: AutoMeter / Stewart Warner (240-33 Ohm Universal)
    {
        "AutoMeter / SW",
        {{240.0f, 0.0f}, {103.0f, 50.0f}, {33.0f, 100.0f}},
        {{287.0f, 40.0f}, {69.0f, 80.0f}, {38.5f, 100.0f}, {22.7f, 120.0f}},
        {{240.0f, 0.0f}, {103.0f, 2.5f}, {33.0f, 5.0f}}}};

constexpr uint8_t NUM_BUILTIN_PROFILES = sizeof(SENDER_PROFILES) / sizeof(SENDER_PROFILES[0]);
constexpr uint8_t CUSTOM_PROFILE_IDX = NUM_BUILTIN_PROFILES; // Index 6 = Custom User Curve
constexpr uint8_t TOTAL_PROFILES = NUM_BUILTIN_PROFILES + 1;

extern VehicleSenderProfile g_custom_profile;
