# Retro Digital Car Gauge Cluster (ESP32-S3 + GNSS)

A modern, high-refresh-rate digital instrument cluster housed in a classic round form factor, designed to interface safely with older coil-ignition petrol or mechanical diesel engines alongside high-frequency GPS speed, persistent odometer/service tracking, and BLE mobile telemetry.

---

## 1. System Overview

* **Target Vehicle:** Classic / vintage petrol (ignition coil) or mechanical diesel (alternator `W` terminal) vehicles without OBD-II.
* **Primary Display:** Round capacitive touch IPS display (`480×480` or `720×720`) rendering vintage analog-style dials via LVGL.
* **Core Processor:** Dual-core ESP32-S3 with Octal PSRAM, built-in BLE 5.0, and RTC Deep Sleep.
* **Telemetry & Features:**
  * Engine RPM, Coolant Temp, Oil Pressure, Fuel Level, Battery Voltage.
  * `10Hz` GPS Speed, Trip A/B, and CRC-protected Non-Volatile Odometer.
  * Automatic Headlight Day/Night Theme + PWM Backlight Dimming.
  * Programmable Maintenance / Service Interval Reminders.
  * Two-way **BLE** interface for live phone telemetry and remote configuration.

---

## 2. Bill of Materials (BOM) & Hardware Specification

### 2.1 Display & Compute Unit
* **Main Board:** Waveshare `ESP32-S3-Touch-LCD-2.8C` (2.8" Round, 480×480 IPS, ~71mm active area) *or* `ESP32-S3-Touch-LCD-4` (4.0" Round, 720×720 IPS).
* **MCU:** ESP32-S3R8 (Dual-core Xtensa LX7 @ 240 MHz, BLE 5.0 + Wi-Fi).
* **Memory:** 16MB Flash + **8MB Octal PSRAM** (mandatory for LVGL framebuffers).
* **Touch Controller:** GT911 Capacitive Touch (I2C).

### 2.2 Sensor Expansion & Power Control
* **Analog-to-Digital Converter:** `ADS1115` (16-Bit, 4-Channel I2C ADC) for Coolant, Oil Pressure, Fuel Level, and Battery Voltage.
* **RPM Isolation:** `4N35` / `PC817` Optocoupler + `1N4007` Flyback Diode + `15kΩ (1W)` resistor.
* **Digital Inputs (`PCF8574` I2C Expander):** Headlight Illumination Sense (`12V_ILL`), High Beam, Indicators, Handbrake, Low Oil Switch.
* **Non-Volatile Odometer Storage:** `MB85RC256V` 32KB I2C FRAM ($10^{13}$ write cycles) + ESP32-S3 NVS backup.
* **Peripheral Power Switch:** `AO3401A` P-Channel MOSFET high-side switch to completely cut `3.3V`/`5V` power to the LCD, `ADS1115`, and GPS RF stage during vehicle sleep.

### 2.3 GPS Speed & Distance Subsystem
* **GNSS Module:** `u-blox NEO-M8N` or `NEO-M10` (UART interface, `115200 bps`, `10Hz` update rate).
* **Antenna:** Active external ceramic patch antenna with SMA bulkhead mount.

---

## 3. Electrical Interface & Power Management

### 3.1 Dual-Rail Automotive Power (`BATT+` & `IGN+`)
To achieve instant wake-up and minimal battery drain when parked, wire both constant and switched 12V feeds:

| Rail / Stage | Component | Specification | Function |
| :--- | :--- | :--- | :--- |
| **`BATT+` Input** | `1N5822` + `1.5KE18CA` | Reverse + 18V TVS Clamp | Protects constant 12V feed from load dumps and reverse polarity. |
| **LC Filter** | `100µH` + `470µF (35V)` | EMI / Ripple Filter | Suppresses ignition coil noise and alternator whine. |
| **Buck Converter**| `MP1584` / `LM2596HV` | `5.0V @ 2A+` (Low Quiescent) | Powers ESP32-S3 RTC domain continuously (`<100 µA` sleep draw). |
| **`IGN+` Sense** | `4N35` Optocoupler | RTC-Capable Wake GPIO | Triggers `ext0` wake-up on key-on and initiates sleep sequence on key-off. |

### 3.2 Deep Sleep & GPS Power-Save Sequence
When `IGN+` drops to `0V` for >`3 seconds`:
1. Commit exact odometer, trip meters, and service counters (with `CRC32` checksum) to FRAM and NVS.
2. Transmit **`UBX-RXM-PMREQ`** over UART to place the `u-blox` GPS into **Backup/Sleep Mode** (retains satellite ephemeris via `V_BCKP` for `<2s` hot-start on next drive).
3. Drive `PERIPH_PWR_EN` high to turn off the `AO3401A` P-MOSFET (cutting power to LCD backlight, `ADS1115`, and LEDs).
4. Enter `esp_deep_sleep_start()` (total system sleep draw `< 150 µA`).

### 3.3 Headlight Day/Night Mode Sense (`12V_ILL`)
* **Tap Point:** Dashboard illumination / park-light wire (`5V–14.8V` tolerant to work with factory dash dimmer rheostats).
* **Circuit:** `12V_ILL` $\rightarrow$ `2.2kΩ (0.5W)` resistor $\rightarrow$ `1N4007` diode $\rightarrow$ `4N35` Optocoupler $\rightarrow$ `PCF8574 P0` (active-low, `250ms` debounce).
* **Action:**
  * **Day (`HIGH`):** High-contrast vintage cream/white dial + `100%` LEDC PWM backlight.
  * **Night (`LOW`):** Matte black dial with warm amber/green indices + user-configurable (`10%–30%`) LEDC PWM backlight.

### 3.4 RPM & Analog Senders
* **Petrol (`Coil -`):** `15kΩ (1W)` resistor + `1N4007` $\rightarrow$ `4N35` optocoupler $\rightarrow$ ESP32 `PCNT` hardware pulse counter.
* **Diesel (`Alternator W`):** `10kΩ` resistor + anti-parallel `1N4148` $\rightarrow$ `4N35` optocoupler $\rightarrow$ `PCNT` counter.
* **Analog Senders (Temp, Oil, Fuel):** `ADS1115` via voltage divider (standalone) or `LM358` high-impedance op-amp buffer (if keeping factory gauges in parallel).

---

## 4. Non-Volatile Odometer & Service Intervals

### 4.1 Wear-Leveled Dual-Slot Odometer Storage
* **Write Frequency:** Saved to I2C FRAM every `100 meters` driven and immediately upon `IGN+` off.
* **Corruption Protection:** Stored in two redundant slots (`Slot A` and `Slot B`) validated with `CRC32`. If power is lost mid-write, the valid slot automatically restores mileage on boot.
* **Initial Sync:** Total vehicle mileage can be seeded via the BLE phone interface during installation.

### 4.2 Maintenance & Service Reminders
* **Configurable Intervals:** Supports independent intervals (e.g., **Oil Service** every `10,000 km`, **Major Service** every `50,000 km`) stored in NVS.
* **Alerts:**
  * `< 500 km` remaining: Displays amber wrench indicator + remaining distance on bottom ticker.
  * `<= 0 km` remaining: Displays red **SERVICE DUE** banner on startup and highlights wrench icon.
* **Reset:** Can be reset via the on-screen touch menu or from the connected phone app (logs timestamp/odometer of last service).

---

## 5. Dual Control: Touch UI & Phone BLE Interface

All user preferences are synchronized between NVS, the LVGL touch menu, and the Bluetooth Low Energy (BLE) GATT server.

### 5.1 On-Screen Touch Gestures
* **Short Tap:** Cycles bottom digital display (`Total Odo` $\rightarrow$ `Trip A` $\rightarrow$ `Trip B` $\rightarrow$ `Service Km` $\rightarrow$ `Volts`).
* **Double Tap:** Resets active Trip Meter (`Trip A` or `Trip B`).
* **Long Press (`2s`):** Opens on-screen Settings Overlay (Night Brightness slider, Unit toggle `km/h` vs `mph`, Service Reset, and BLE Pairing status).

### 5.2 BLE GATT Profile (Phone App Interface)
* **Service UUID:** Custom RetroGauge Telemetry & Config Service.
* **Telemetry Characteristic (`NOTIFY` @ `10 Hz`):** Streams real-time `RPM`, `Speed`, `Coolant Temp`, `Oil Pressure`, `Fuel %`, `Battery Voltage`, `Day/Night State`, `Odometer`, and `Service Remaining`.
* **Configuration Characteristic (`READ / WRITE`):** Allows mobile app to read/modify:
  * Engine Type (`Petrol` / `Diesel`), Cylinder Count, or Alternator `W` Calibration Factor.
  * Initial Odometer Setpoint & Speed Units (`km/h` or `mph`).
  * Service Interval Distance & Reset Command.
  * Day/Night Backlight Brightness (`0–100%`) & Night Dial Color (`Amber` / `Green` / `Red`).
  * Sensor Resistance Calibration Curves.

---

## 6. Firmware Architecture

* **Framework:** `ESP-IDF v5.x` / `Arduino-ESP32 v3.x` (PlatformIO).
* **Core 0 (`PRO_CPU`):** `10Hz` UART NMEA GPS parser, `ADS1115` EMA sensor filtering, `PCNT` RPM calculation, FRAM/NVS odometer persistence, and BLE GATT server.
* **Core 1 (`APP_CPU`):** Dedicated LVGL UI rendering loop (`30–60 FPS` smooth needle interpolation) and GT911 touch input handling.
