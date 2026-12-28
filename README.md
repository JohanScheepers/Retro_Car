# Retro Digital Car Gauge Cluster (ESP32-S3 + GNSS)


<p align="center">
    <img src="assets/icon.jfif" alt="Live Gauges" width="50%">
</p>

A modern, high-refresh-rate digital instrument cluster housed in a classic round form factor, designed to interface safely with vintage coil-ignition petrol or mechanical diesel engines alongside `10Hz` GPS speed, persistent odometer/service tracking, metal radiator coolant monitoring, full vehicle/trailer lighting telltales, and BLE mobile telemetry.

---

## 1. System Overview

* **Target Vehicle:** Classic / vintage petrol (ignition coil) or mechanical diesel (alternator `W` terminal) vehicles without OBD-II, fitted with a metal (brass/aluminum) radiator tank and 7-pin trailer wiring.
* **Primary Display:** Round capacitive touch IPS display (`480×480` or `720×720`) rendering vintage analog-style dials via LVGL.
* **Core Processor:** Dual-core ESP32-S3 with Octal PSRAM, built-in BLE 5.0, and RTC Deep Sleep.
* **Telemetry & Features:**
  * **Engine & Fluid Gauges:** RPM, Coolant Temp, Oil Pressure, Fuel Level, Battery Voltage.
  * **Critical Warnings:** Fail-safe Metal Radiator Coolant Level Float Switch & Low Oil Pressure Switch.
  * **Speed & Distance:** `10Hz` GPS Speedometer, Trip A/B, and CRC32-protected Non-Volatile Odometer.
  * **Lighting & Trailer Telltales:** Park, Tail, Dim (Low Beam), Bright (High Beam), Left/Right Indicators, Brake Lights, and Trailer Flasher Load Detection (`C2`).
  * **Power & Visibility:** Automatic Headlight Day/Night Theme + PWM Backlight Dimming, and `< 150 µA` Deep Sleep with GPS Backup Mode when parked.
  * **Connectivity & Diagnostics:** Two-way **BLE** phone interface for live gauges, settings, service interval resets, and a solo **Walk-Around Lamp & Trailer Diagnostic Mode**.

---

## 2. Bill of Materials (BOM) & Hardware Specification

### 2.1 Display & Compute Unit
* **Main Board:** Waveshare `ESP32-S3-Touch-LCD-2.8C` (2.8" Round, 480×480 IPS, ~71mm active area) *or* `ESP32-S3-Touch-LCD-4` (4.0" Round, 720×720 IPS).
* **MCU:** ESP32-S3R8 (Dual-core Xtensa LX7 @ 240 MHz, BLE 5.0 + Wi-Fi).
* **Memory:** 16MB Flash + **8MB Octal PSRAM** (mandatory for LVGL framebuffers).
* **Touch Controller:** GT911 Capacitive Touch (I2C).

### 2.2 Sensor Expansion, Lighting Isolation & Power Control
* **Analog-to-Digital Converter:** `ADS1115` (`0x48`, 16-Bit, 4-Channel I2C ADC) for Coolant Temp, Oil Pressure, Fuel Level, and Battery Voltage.
* **RPM & Wake Optocouplers:** `4N35` / `PC817` Optocouplers + `1N4007` Flyback Diodes (`15kΩ 1W` for Petrol `Coil -`; `10kΩ 1W` + anti-parallel `1N4148` for Diesel `Alternator W`).
* **Lighting Optocoupler Array:** Two `LTV-847` Quad-Channel Optocouplers (8 isolated 12V channels total) with `4.7kΩ (0.5W)` input resistors and `1N4007` reverse diodes.
* **I2C I/O Expander #1 (`PCF8574` @ `0x21` — Core & Engine Warnings):**
  * `P0`: Headlight Illumination Sense (`12V_ILL` for Day/Night mode).
  * `P1`: Metal Radiator Coolant Level Float Switch.
  * `P2`: OEM Low Oil Pressure Warning Switch.
  * `P3`: Handbrake / Brake Fluid Warning Switch.
  * `P4–P7`: Spare Auxiliary Inputs.
* **I2C I/O Expander #2 (`PCF8574` @ `0x22` — Exterior & Trailer Telltales):**
  * `P0`: Park Lights (`58`)
  * `P1`: Tail Lights (`58L / 58R`)
  * `P2`: Dim / Low Beam (`56b`)
  * `P3`: Bright / High Beam (`56a`)
  * `P4`: Left Indicator (`49a-L`)
  * `P5`: Right Indicator (`49a-R`)
  * `P6`: Brake Lights (`54`)
  * `P7`: Trailer Indicator Sense (`C2` terminal on 4-pin heavy-duty trailer flasher relay)
* **Coolant Level Sensor:** Side-mount `304/316` Stainless Steel Magnetic Reed Float Switch (`M10` or `1/8" NPT`, rated $\ge 120^\circ\text{C}$ and $20\text{ PSI}$ with Viton/Silicone seal), oriented **Closed when wet / Open when dry**.
* **Non-Volatile Odometer Storage:** `MB85RC256V` (`0x50`) 32KB I2C FRAM ($10^{13}$ write cycles) + ESP32-S3 NVS backup.
* **Peripheral Power Switch:** Dual `AO3401A` P-Channel MOSFET high-side load switches to completely cut `5V` and `3.3V` power to the LCD, `ADS1115`, and GPS RF stage during vehicle sleep.

### 2.3 GPS Speed & Distance Subsystem
* **GNSS Module:** `u-blox NEO-M8N` or `NEO-M10` (UART interface, `115200 bps`, `10Hz` update rate).
* **Antenna:** Active external ceramic patch antenna with SMA bulkhead mount.

---

## 3. Electrical Interface & Power Management

### 3.1 Dual-Rail Automotive Power (`BATT+` & `IGN+`)

| Rail / Stage | Component | Specification | Function |
| :--- | :--- | :--- | :--- |
| **`BATT+` Input** | `1N5822` + `1.5KE18CA` | Reverse + 18V TVS Clamp | Protects constant 12V feed from load dumps and reverse polarity. |
| **LC Filter** | `100µH` + `470µF (35V)` | EMI / Ripple Filter | Suppresses ignition coil noise and alternator whine. |
| **Buck Converter** | `MP1584` / `LM2596HV` | `5.0V @ 2A+` (Low Quiescent) | Powers ESP32-S3 RTC domain continuously (`<100 µA` sleep draw). |
| **`IGN+` Sense** | `4N35` Optocoupler | RTC-Capable Wake GPIO (`GPIO 20`) | Triggers `ext0` wake-up on key-on and initiates sleep sequence on key-off. |

### 3.2 Deep Sleep & GPS Power-Save Sequence
When `IGN+` drops to `0V` for >`3 seconds`:
1. Commit exact odometer, trip meters, and service counters (with `CRC32` checksum) to FRAM (`0x50`) and NVS.
2. Transmit **`UBX-RXM-PMREQ`** over UART to place the `u-blox` GPS into **Backup/Sleep Mode** (retains satellite ephemeris via `V_BCKP` for `<2s` hot-start on next drive).
3. Drive `PERIPH_PWR_EN` (`GPIO 19`) high to turn off the `AO3401A` P-MOSFETs (cutting power to LCD backlight, `ADS1115`, and GPS RF stage).
4. Enter `esp_deep_sleep_start()` (total system sleep draw `< 150 µA`).

### 3.3 Headlight Day/Night Mode Sense (`12V_ILL` -> `PCF8574 #1 P0`)
* **Circuit:** `12V_ILL` -> `2.2kΩ (0.5W)` resistor -> `1N4007` diode -> `4N35` Optocoupler -> `PCF8574 (0x21) P0` (active-low, `250ms` debounce, `5V–14.8V` tolerant for factory dimmer rheostats).
* **Action:**
  * **Day (`HIGH`):** High-contrast vintage cream/white dial + `100%` LEDC PWM backlight.
  * **Night (`LOW`):** Matte black dial with warm amber/green indices + user-configurable (`10%–30%`) LEDC PWM backlight.

### 3.4 Metal Radiator Coolant Level Sense (`PCF8574 #1 P1`)
* **Mounting:** Threaded into upper radiator header tank `25–40mm` below filler neck (above core tubes) with $\ge 35\text{mm}$ internal float swing clearance.
* **Circuit:** Twisted-pair wire to gauge cluster -> `10kΩ` pull-up to `3.3V`, `100nF` ceramic filter capacitor to `GND`, and `1kΩ` series resistor into `PCF8574 (0x21) P1`.
* **Fail-Safe Logic:** `LOW (0)` = Coolant OK | `HIGH (1)` = Low Coolant or Disconnected Sensor Wire.
* **Firmware Debounce:** `5.0s` continuous `HIGH` confirmation timer (prevents cornering/braking slosh false alarms) and `3.0s` `LOW` recovery timer; triggers high-priority red LVGL alert banner, onboard buzzer (`EXIO8`), and BLE alert flag.

### 3.5 Exterior & Trailer Light Detection (`PCF8574 #2` @ `0x22`)
* **Vehicle Lights (`P0–P6`):** Each downstream lighting wire (`Park`, `Tail`, `Dim`, `Bright`, `Left`, `Right`, `Brake`) passes through a `4.7kΩ (0.5W)` resistor + `1N4007` diode into an `LTV-847` optocoupler channel pulling the corresponding `PCF8574` pin `LOW` when energized.
* **Trailer Detection (`P7`):** Uses a **4-pin heavy-duty electronic trailer flasher relay** (`49`, `49a`, `31`, `C2`). Terminal `C2` outputs `12V` pulses only when total indicator load exceeds `~50W` (car + trailer plugged into the 7-pin SABS/ISO 1724 socket), flashing the green **`1<->` Trailer** telltale on the gauge.

---

## 4. Non-Volatile Odometer & Service Intervals

* **Wear-Leveled Dual-Slot Storage:** Odometer saved to I2C FRAM (`0x50`) every `100 meters` driven and on `IGN+` off across two redundant slots (`Slot A` / `Slot B`) protected by `CRC32`.
* **Service Intervals:** Configurable intervals (e.g., **Oil Service** every `10,000 km`, **Major Service** every `50,000 km`) stored in NVS; displays amber wrench `< 500 km` before due and red **SERVICE DUE** banner at `0 km`.

---

## 5. Dual Control: Touch UI & Phone BLE Interface

* **On-Screen Touch Gestures (LVGL):**
  * **Short Tap:** Cycles bottom readout (`Total Odo` -> `Trip A` -> `Trip B` -> `Service Km` -> `Volts`).
  * **Double Tap:** Resets active Trip Meter (`Trip A` or `Trip B`).
  * **Long Press (`2s`):** Opens Settings & Diagnostics Overlay (Night Brightness slider, `km/h` vs `mph`, Service Reset, and Live I/O Lamp Test).
* **BLE GATT Server (Phone App):**
  * **Telemetry (`NOTIFY` @ `10 Hz`):** Streams `RPM`, `Speed`, `Coolant Temp`, `Coolant Level OK`, `Oil Pressure`, `Fuel %`, `Battery Voltage`, `Day/Night Mode`, `Odometer`, `Service Remaining`, and live bitmask of all `Park/Tail/Dim/Bright/Left/Right/Brake/Trailer` states.
  * **Configuration (`READ / WRITE`):** Sets engine cylinders / alternator `W` ratio, initial odometer setpoint, service intervals/resets, backlight brightness, and sensor calibration curves.

---

## 6. Testing & Verification Protocol

1. **Key-On Self-Test ("Bulb Check"):** Every ignition-on triggers a `1.5s` full-scale sweep of RPM and Speed needles while illuminating all telltale icons (`Park`, `Tail`, `Dim`, `Bright`, `Left`, `Right`, `Brake`, `Trailer`, `Coolant`, `Oil`) to verify UI rendering.
2. **Bench I/O Matrix Test:** Open the **Diagnostics** screen (on LCD or BLE phone app) and touch a fused `12V` test lead sequentially to each rear harness input pin to confirm every optocoupler flips from `HIGH (1)` to `LOW (0)` cleanly.
3. **Solo "Walk-Around Latch Mode" (Car & Trailer):** Enable **Walk-Around Latch Mode** on the phone app via BLE, plug in the 7-pin trailer connector (or a 7-pin socket tester with `21W` load resistors), and cycle park, tail, dim, bright, brake, and hazard lights. The app latches a green checkmark (`✓`) for each downstream circuit and confirms `C2` trailer load detection without needing a second person.

---

## 7. Firmware Architecture

* **Framework:** `ESP-IDF v5.x` / `Arduino-ESP32 v3.x` (PlatformIO).
* **Core 0 (PRO_CPU):** 10Hz UART NMEA GPS parser, ADS1115 EMA filtering, dual PCF8574 polling & debouncing (headlight + coolant slosh timer + lighting telltales), PCNT RPM calculation, FRAM/NVS persistence, and BLE GATT server.
* **Core 1 (APP_CPU):** Dedicated LVGL UI rendering loop (30–60 FPS smooth needle interpolation) and GT911 touch handling.



⚠️ Legal, Safety & Roadworthy Disclaimer

• Intended Use: This project (hardware designs, firmware, and software) is provided for educational, DIY, off-road, and track/custom build purposes.
• Roadworthiness & Homologation: Vehicle instrumentation laws vary by region (such as the National Road Traffic Act / SANS 10047 in South Africa, DOT in the US, MOT in the UK, and ADR in Australia). Because GPS-based speedometers lose satellite lock in tunnels, underground parking, and indoor testing stations, this unit should not be relied upon as the sole primary speedometer on public roads unless permitted by your local vehicle authority or paired with a mechanical/wheel-speed sensor fallback.
• Odometer Tampering Laws: Altering or resetting vehicle odometer readings to misrepresent actual mileage is illegal in most jurisdictions. The configurable odometer setpoint feature is intended strictly for matching a replacement cluster to a vehicle's documented mileage or for fresh custom builds.
• Installation & Electrical Safety: Automotive electrical systems carry risks of short circuits, fire, and component damage. All wiring must be properly fused, insulated, and installed so that it does not obstruct the driver's line of sight or interfere with vehicle controls.
• Limitation of Liability: This project is provided "AS IS", without warranty of any kind. The authors and contributors accept no responsibility or liability for roadworthy failures, traffic violations, vehicle damage, or personal injury resulting from the construction, installation, or use of this system.