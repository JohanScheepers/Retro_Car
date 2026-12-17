# Software Architecture & Functional Specification (`SOFTWARE.md`)

**System Split:** Real-Time Embedded Firmware (`ESP32-S3` + `LVGL`) & Companion Mobile App (`Flutter` + `BLE GATT`)  
**Communication Protocol:** Bluetooth Low Energy (`BLE 5.0`) Custom Telemetry & Configuration GATT Profile  

---

## 1. Embedded Gauge Firmware (`ESP32-S3` + `LVGL`)

The on-device firmware runs on **FreeRTOS** across both Xtensa LX7 cores to separate hardware polling and BLE communication from high-frame-rate graphics rendering:
* **`Core 0` (`PRO_CPU` — Real-Time I/O & Comms):** `10Hz` UART NMEA GPS parsing, `ADS1115` ADC polling & EMA filtering, dual `PCF8574` I/O debouncing, `PCNT` hardware RPM pulse frequency calculation, `MB85RC256V` FRAM persistence, power/sleep state machine, and BLE GATT server.
* **`Core 1` (`APP_CPU` — Graphics & Touch):** Dedicated `30–60 FPS` LVGL rendering loop (`lv_timer_handler`), needle physics interpolation, theme switching, and `GT911` touch gesture processing.

---

### 1.1 Boot & Key-On Self-Test ("Bulb Check")
1. **Hardware Wake:** Wakes from `< 150 µA` deep sleep via `ext0` interrupt when `IGN+` (`GPIO 20`) goes active.
2. **Peripheral Power-Up:** Drives `PERIPH_PWR_EN` (`GPIO 19`) `LOW` to switch on the `AO3401A` P-MOSFETs (`5V` GPS RF stage + `3.3V` `ADS1115` and op-amps).
3. **Odometer Restore:** Reads `Slot A` and `Slot B` from `MB85RC256V` FRAM (`0x50`), verifies `CRC32` checksums, and loads valid mileage and service counters.
4. **1.5-Second Bulb Check:** Sweeps RPM and Speed needles from `0` to full-scale and back while illuminating all telltale icons (`Park`, `Tail`, `Dim`, `Bright`, `Left`, `Right`, `Brake`, `Trailer`, `Low Coolant`, `Low Oil`) to verify UI integrity.

---

### 1.2 Primary Analog Dial & Touch Interface
* **Smooth Needle Physics:** Interpolates `10Hz` GPS speed and `100ms` RPM pulse updates using LVGL animations so needles move fluidly without stepping.
* **Touch Gestures (`GT911` Capacitive Touch):**
  * **Short Tap (Center/Bottom Ticker):** Cycles digital readout through `Total Odometer` -> `Trip A` -> `Trip B` -> `Service Countdown` -> `Battery Voltage` -> `Coolant Temp & Oil Pressure`.
  * **Double Tap:** Resets the currently active trip counter (`Trip A` or `Trip B`) and commits immediately to FRAM.
  * **Long Press (`2.0 seconds`):** Opens a glove-friendly **Quick Settings Overlay** featuring:
    * Night Backlight Brightness Slider (`5%–50%`)
    * Reset Active Trip (`A` / `B`)
    * Reset Service Interval (with confirmation prompt)
    * Live I/O Status Grid (for roadside fuse/bulb checks without a phone)

---

### 1.3 Automated Day/Night Theme & PWM Dimming
* **Trigger:** Polls `PCF8574 #1 (0x21) P0` (`12V_ILL` optocoupler) with a **`250ms` software debounce** to ignore starter-cranking voltage dips.
* **Day Mode (`P0 = HIGH`):** High-contrast vintage cream/white dial face (`#F4F1EA`), dark numerals (`#1A1A1A`), and `100%` LEDC PWM backlight (`20 kHz` frequency to eliminate coil whine).
* **Night Mode (`P0 = LOW`):** Anti-glare matte black dial face (`#080808`), warm amber (`#FF8C00`) or vintage green (`#39FF14`) indices, and user-configured (`10%–30%`) LEDC PWM backlight.

---

### 1.4 Sensor Filtering & Critical Safety Overrides
* **Fuel Slosh Damping:** Applies a heavy Exponential Moving Average (`EMA`, $\alpha = 0.02$) to `ADS1115 A2` readings so cornering, braking, and hill climbs do not bounce the fuel needle.
* **Metal Radiator Low-Coolant Alert (`PCF8574 #1 P1`):**
  * Runs a **`5.0-second` continuous `HIGH` confirmation timer** (eliminates slosh false alarms) and a `3.0-second` `LOW` recovery timer.
  * **Alert Action:** Overrides the bottom ticker with a flashing red **`LOW COOLANT LEVEL`** warning banner, pulses the onboard buzzer (`EXIO8`) every `3 seconds`, and sets the `coolant_low` alert bit in the BLE telemetry stream.
* **Engine Threshold Alerts:** Triggers visual and audible warnings if Coolant Temp exceeds user threshold (e.g., `105°C`), Oil Pressure drops below minimum threshold while `RPM > 600`, or Battery Voltage falls below `11.8V` / exceeds `15.2V`.

---

### 1.5 Exterior & Trailer Lighting Telltales (`PCF8574 #2` @ `0x22`)
Polls `PCF8574 #2` every `20ms` to display classic dashboard indicator icons:
* **Static Lamps:** `Park (P0)`, `Tail (P1)`, `Dim / Low Beam (P2)`, `Bright / High Beam (P3)` (blue icon), and `Brake Lights (P6)`.
* **Turn Signals & Trailer (`P4`, `P5`, `P7`):** Renders flashing green left/right arrows (`P4`/`P5`). When the 4-pin trailer flasher relay's `C2` terminal (`P7`) detects trailer bulb load (`>50W`), illuminates the green **`1<->` Trailer** telltale in sync with the indicators.

---

### 1.6 Wear-Free Odometer & Deep Sleep Manager
* **Distance Integration:** Accumulates GPS distance only when `GPS Fix = Valid` (`HDOP < 2.5`) and `Speed > 2.5 km/h` (prevents stationary GPS drift from adding phantom mileage).
* **FRAM Persistence:** Writes updated `Total Odometer`, `Trip A`, and `Trip B` every **`100 meters`** driven to redundant `CRC32`-protected slots in `MB85RC256V` FRAM (`0x50`).
* **Ignition-Off Sleep Sequence (`IGN+` `LOW` for `> 3.0s`):**
  1. Commits final odometer and service values to FRAM and ESP32 NVS.
  2. Sends **`UBX-RXM-PMREQ`** over UART (`GPIO 43/44`) to put the `u-blox` GPS into Backup/Sleep Mode (`~15 µA` via `V_BCKP` for `<2s` hot-start on next drive).
  3. Drives `PERIPH_PWR_EN` (`GPIO 19`) `HIGH` to shut off `AO3401A` load switches (`5V` GPS RF & `3.3V` ADC).
  4. Enters `esp_deep_sleep_start()` (`< 150 µA` total quiescent draw).

---

## 2. Companion Mobile App (`Flutter` + `BLE GATT`)

The cross-platform Flutter app (`Android` / `iOS`) connects automatically over BLE whenever the vehicle ignition is on, offloading complex setup, calibration, and diagnostics from the compact round screen.

---

### 2.1 BLE GATT Communication Profile
* **Auto-Reconnect Engine:** Background BLE scanner filters by custom `RetroGauge` Service UUID and bonds automatically upon entering the vehicle.
* **Telemetry Characteristic (`NOTIFY` @ `10 Hz`):** Compact 24-byte binary packet containing:
  * `RPM` (`uint16`), `GPS Speed` (`uint16`, `0.1 km/h` resolution), `Coolant Temp` (`int16`), `Oil Pressure` (`uint16`), `Fuel %` (`uint8`), `Battery mV` (`uint16`).
  * `Total Odometer` (`uint32` meters), `Trip A` (`uint32` meters), `Service Remaining` (`int32` km).
  * `Status Bitmask` (`uint16`): Day/Night state, Coolant Float OK, Oil Switch OK, Handbrake, Park, Tail, Dim, Bright, Left, Right, Brake, Trailer `C2`.
* **Configuration Characteristic (`READ / WRITE`):** JSON/TLV command channel for writing persistent settings directly into the gauge's ESP32 NVS and FRAM.

---

### 2.2 App Screens & User Workflows

#### A. Live Auxiliary Dashboard
* Mirrors all primary gauges (`RPM`, `Speed`, `Coolant`, `Oil Pressure`, `Fuel`, `Volts`) in real time with landscape/portrait support.
* Displays a live miniature vehicle & trailer graphic showing which lights (`Park`, `Tail`, `Dim`, `Bright`, `Left`, `Right`, `Brake`, `Trailer`) are currently energized.
* Pops up high-visibility red alert banners if `Low Coolant` or `Over-Temp` triggers.

#### B. Engine & Sensor Calibration Wizard
* **Engine RPM Setup:**
  * Select **Petrol (`Coil -`)** with cylinder count (`2, 3, 4, 5, 6, 8, 12`) OR **Mechanical Diesel (`Alternator W`)**.
  * **Live Idle Trim Slider:** Adjusts `PULSES_PER_REV` multiplier in real time while watching live RPM against an optical tachometer or known idle speed.
* **Resistive Sender Curves:**
  * Choose built-in presets (`VDO 10–180Ω`, `Smiths 240–33Ω`, `Stewart Warner`, `Bosch NTC`) or enter custom 3-point (`Low`, `Mid`, `High`) resistance-to-value calibration tables for Coolant, Oil Pressure, and Fuel Tank senders.
* **Odometer Seeding & Units:**
  * One-time protected setup field to match the gauge's `Total Odometer` to the classic car's existing mechanical mileage.
  * Global unit toggles: `km/h` vs `mph`, `°C` vs `°F`, and `bar` vs `PSI`.

#### C. Service Interval & Maintenance Log
* Configure up to 3 independent maintenance intervals (e.g., **Oil & Filter Service** `10,000 km`, **Major / Valve Service** `40,000 km`, **Custom**).
* Displays progress bars (`km remaining`), triggers phone notifications at `< 500 km`, and provides a **Reset & Log Service** button that resets the gauge reminder and saves the date/odometer entry to an exportable local maintenance log.

#### D. Solo "Walk-Around" Lamp & Trailer Diagnostic Suite
Designed so a single person can test every exterior bulb and trailer connection without a helper:
1. **Live Raw I/O Matrix:** Displays real-time `HIGH/LOW` states for all 16 `PCF8574` inputs and raw millivolt readings for `ADS1115` channels `A0–A3` for bench testing.
2. **Walk-Around Latch Mode:**
   * User taps **Start Walk-Around Test** on the phone and plugs in the 7-pin trailer connector (or 7-pin load tester).
   * User walks around the vehicle cycling `Park`, `Tail`, `Dim`, `Bright`, `Brake` (with pedal depressor), `Left`, `Right`, and `Hazards`.
   * The app latches a green checkmark (`✓`) next to each circuit as downstream current energizes the optocouplers and confirms `C2` trailer load detection (`>50W`).

#### E. Theme, Alerts & Backup Manager
* Customize Day and Night dial color palettes (`Amber`, `Vintage Green`, `Warm White`, `Red`), set default Day/Night PWM backlight percentages, configure audio buzzer behavior (enable/disable turn-signal click or warning chimes), and export/import full gauge configurations as a `.json` backup file.
