# Retro Digital Car Gauge Cluster (ESP32-S3 + GNSS)

A modern, high-refresh-rate digital instrument cluster housed in a classic round form factor, designed to interface safely with older coil-ignition petrol or mechanical diesel engines alongside high-frequency GPS speed, persistent odometer/service tracking, coolant level monitoring, and BLE mobile telemetry.

---

## 1. System Overview

* **Target Vehicle:** Classic / vintage petrol (ignition coil) or mechanical diesel (alternator `W` terminal) vehicles without OBD-II and with metal (brass/aluminum) radiator tanks.
* **Primary Display:** Round capacitive touch IPS display (`480×480` or `720×720`) rendering vintage analog-style dials via LVGL.
* **Core Processor:** Dual-core ESP32-S3 with Octal PSRAM, built-in BLE 5.0, and RTC Deep Sleep.
* **Telemetry & Features:**
  * Engine RPM, Coolant Temp, Oil Pressure, Fuel Level, Battery Voltage.
  * Fail-safe Radiator Coolant Level Warning (stainless reed float switch).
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
* **Analog-to-Digital Converter:** `ADS1115` (16-Bit, 4-Channel I2C ADC) for Coolant Temp, Oil Pressure, Fuel Level, and Battery Voltage.
* **RPM Isolation:** `4N35` / `PC817` Optocoupler + `1N4007` Flyback Diode + `15kΩ (1W)` resistor.
* **Digital Inputs (`PCF8574` I2C Expander):**
  * `P0`: Headlight Illumination Sense (`12V_ILL` via optocoupler).
  * `P1`: Radiator Coolant Level Float Switch.
  * `P2–P7`: High Beam, Left/Right Indicators, Handbrake, Low Oil Pressure Switch.
* **Coolant Level Sensor:** Side-mount `304/316` Stainless Steel Magnetic Reed Float Switch (`M10` or `1/8" NPT`, rated $\ge 120^\circ\text{C}$ and $20\text{ PSI}$ with Viton/Silicone seal), oriented **Closed when wet / Open when dry**.
* **Non-Volatile Odometer Storage:** `MB85RC256V` 32KB I2C FRAM ($10^{13}$ write cycles) + ESP32-S3 NVS backup.
* **Peripheral Power Switch:** `AO3401A` P-Channel MOSFET high-side switch to cut power to the LCD, `ADS1115`, and GPS RF stage during vehicle sleep.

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
| **Buck Converter**| `MP1584` / `LM2596HV` | `5.0V @ 2A+` (Low Quiescent) | Powers ESP32-S3 RTC domain continuously (`<100 µA` sleep draw). |
| **`IGN+` Sense** | `4N35` Optocoupler | RTC-Capable Wake GPIO | Triggers `ext0` wake-up on key-on and initiates sleep sequence on key-off. |

### 3.2 Deep Sleep & GPS Power-Save Sequence
When `IGN+` drops to `0V` for >`3 seconds`:
1. Commit exact odometer, trip meters, and service counters (with `CRC32` checksum) to FRAM and NVS.
2. Transmit **`UBX-RXM-PMREQ`** over UART to place the `u-blox` GPS into **Backup/Sleep Mode** (retains satellite ephemeris via `V_BCKP` for `<2s` hot-start on next drive).
3. Drive `PERIPH_PWR_EN` high to turn off the `AO3401A` P-MOSFET (cutting power to LCD backlight, `ADS1115`, and LEDs).
4. Enter `esp_deep_sleep_start()` (total system sleep draw `< 150 µA`).

### 3.3 Headlight Day/Night Mode Sense (`12V_ILL` $\rightarrow$ `PCF8574 P0`)
* **Circuit:** `12V_ILL` $\rightarrow$ `2.2kΩ (0.5W)` resistor $\rightarrow$ `1N4007` diode $\rightarrow$ `4N35` Optocoupler $\rightarrow$ `PCF8574 P0` (active-low, `250ms` debounce).
* **Action:**
  * **Day (`HIGH`):** High-contrast vintage cream/white dial + `100%` LEDC PWM backlight.
  * **Night (`LOW`):** Matte black dial with warm amber/green indices + user-configurable (`10%–30%`) LEDC PWM backlight.

### 3.4 Metal Radiator Coolant Level Sense (`PCF8574 P1`)
* **Mounting:** Threaded into upper radiator header tank `25–40mm` below filler neck (above core tubes) with $\ge 35\text{mm}$ internal float swing clearance.
* **Circuit:** Twisted-pair wire to gauge cluster $\rightarrow$ `10kΩ` pull-up to `3.3V`, `100nF` ceramic filter capacitor to `GND`, and `1kΩ` series resistor into `PCF8574 P1`.
* **Fail-Safe Logic:** `LOW (0)` = Coolant OK | `HIGH (1)` = Low Coolant or Disconnected Sensor Wire.
* **Firmware Debounce:** `5.0s` continuous `HIGH` confirmation timer (prevents cornering/braking slosh false alarms) and `3.0s` `LOW` recovery timer; triggers high-priority red LVGL alert banner, optional piezo buzzer, and BLE alert flag.

### 3.5 RPM & Analog Senders
* **Petrol (`Coil -`):** `15kΩ (1W)` resistor + `1N4007` $\rightarrow$ `4N35` optocoupler $\rightarrow$ ESP32 `PCNT` hardware pulse counter.
* **Diesel (`Alternator W`):** `10kΩ` resistor + anti-parallel `1N4148` $\rightarrow$ `4N35` optocoupler $\rightarrow$ `PCNT` counter.
* **Analog Senders (Temp, Oil, Fuel):** `ADS1115` via voltage divider (standalone) or `LM358` high-impedance op-amp buffer (if keeping factory gauges in parallel).

---

## 4. Non-Volatile Odometer & Service Intervals

* **Wear-Leveled Dual-Slot Storage:** Odometer saved to I2C FRAM every `100 meters` driven and on `IGN+` off across two redundant slots (`Slot A` / `Slot B`) protected by `CRC32`.
* **Service Intervals:** Configurable intervals (e.g., **Oil Service** every `10,000 km`, **Major Service** every `50,000 km`) stored in NVS; displays amber wrench `< 500 km` before due and red **SERVICE DUE** banner at `0 km`.

---

## 5. Dual Control: Touch UI & Phone BLE Interface

* **On-Screen Touch Gestures (LVGL):**
  * **Short Tap:** Cycles bottom readout (`Total Odo` $\rightarrow$ `Trip A` $\rightarrow$ `Trip B` $\rightarrow$ `Service Km` $\rightarrow$ `Volts`).
  * **Double Tap:** Resets active Trip Meter (`Trip A` or `Trip B`).
  * **Long Press (`2s`):** Opens Settings Overlay (Night Brightness slider, `km/h` vs `mph`, Service Reset, BLE status).
* **BLE GATT Server (Phone App):**
  * **Telemetry (`NOTIFY` @ `10 Hz`):** Streams `RPM`, `Speed`, `Coolant Temp`, `Coolant Level OK`, `Oil Pressure`, `Fuel %`, `Battery Voltage`, `Day/Night Mode`, `Odometer`, and `Service Remaining`.
  * **Configuration (`READ / WRITE`):** Sets engine cylinders / alternator `W` ratio, initial odometer setpoint, service intervals/resets, backlight brightness, and sensor calibration curves.

---

## 6. Firmware Architecture

* **Framework:** `ESP-IDF v5.x` / `Arduino-ESP32 v3.x` (PlatformIO).
* **Core 0 (`PRO_CPU`):** `10Hz` UART NMEA GPS parser, `ADS1115` EMA filtering, `PCF8574` debouncing (headlight + coolant slosh timer), `PCNT` RPM calculation, FRAM/NVS persistence, and BLE GATT server.
* **Core 1 (`APP_CPU`):** Dedicated LVGL rendering loop (`30–60 FPS` smooth needle interpolation) and GT911 touch handling.
