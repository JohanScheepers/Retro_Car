# Bill of Materials (BOM) — Retro Digital Car Gauge Cluster

**Target System:** Waveshare ESP32-S3-Touch-LCD-2.8C + Custom Sensor & Lighting Carrier PCB  


---

## 1. Core Display, Compute & GNSS Modules

| Item # | Qty | Component / Part Name | Key Specification | Purpose / Role |
| :--- | :--- | :--- | :--- | :--- |
| **1.1** | 1 | **Waveshare ESP32-S3-Touch-LCD-2.8C** *(or 4.0" variant)* | ESP32-S3R8, 16MB Flash, 8MB PSRAM, 480×480 Round IPS, GT911 Touch, Built-in Buzzer | Main MCU, LVGL display driver, BLE 5.0 server & RTC sleep controller |
| **1.2** | 1 | **u-blox NEO-M8N** *(or NEO-M10)* GPS Module | UART (`115200 bps`, `10Hz` UBX), with `V_BCKP` pin & SMA connector | High-refresh GPS speedometer & distance calculation |
| **1.3** | 1 | **Active GNSS Ceramic Patch Antenna** | `1575.42 MHz` / Multi-constellation, `3m` RG174 cable, SMA Male connector | Under-dash / windshield base satellite reception |

---

## 2. Integrated Circuits (ICs) & Breakout Modules

| Item # | Qty | Part Number / Module | Package / Form Factor | Purpose / Role |
| :--- | :--- | :--- | :--- | :--- |
| **2.1** | 1 | **ADS1115** 16-Bit 4-Channel ADC Module | Breakout board or MSOP-10 (`I2C: 0x48`) | Reads Coolant Temp, Oil Pressure, Fuel Level & Battery Voltage |
| **2.2** | 2 | **PCF8574** 8-Bit I2C I/O Expander | DIP-16 / SOP-16 or Breakout (`I2C: 0x21` & `0x22`) | `#1 (0x21)`: Core/Engine inputs; `#2 (0x22)`: 8 Exterior/Trailer light inputs |
| **2.3** | 1 | **MB85RC256V** 32KB I2C FRAM Module | SOP-8 or Breakout (`I2C: 0x50`, $10^{13}$ cycles) | Wear-free non-volatile storage for Odometer & Trip meters |
| **2.4** | 3 | **4N35** *(or PC817)* Single Optocoupler | DIP-6 / DIP-4 (with 6-pin DIP sockets) | Isolates `IGN+` Wake (`#1`), Engine RPM (`#2`), and `12V_ILL` Dimmer (`#3`) |
| **2.5** | 2 | **LTV-847** *(or PC847)* Quad Optocoupler | DIP-16 (with 16-pin DIP sockets) | 8 isolated `12V` channels for Park, Tail, Dim, Bright, L/R, Brake & Trailer `C2` |
| **2.6** | 1 | **LM358** Dual Op-Amp *(Optional)* | DIP-8 / SOIC-8 | Unity-gain high-impedance buffer **only** if keeping factory analog gauges in parallel |

---

## 3. Power Supply, Protection & Switching Components

| Item # | Qty | Component | Specification / Rating | Purpose / Role |
| :--- | :--- | :--- | :--- | :--- |
| **3.1** | 1 | **MP1584EN** *(or LM2596HV)* Buck Module | Input `4.5V–36V+`, Output set to **`5.0V` (`2A+`)** | Steps automotive `12V` down to regulated `5.0V` |
| **3.2** | 2 | **AO3401A** P-Channel MOSFET | `30V`, `4A`, Low $R_{DS(on)}$ (`SOT-23`) | High-side load switches cutting `5V` (GPS) and `3.3V` (ADC) during sleep |
| **3.3** | 1 | **1.5KE18CA** Bidirectional TVS Diode | `18V` Standoff, `1500W` Peak Pulse (`DO-201`) | Clamps `40V–60V` automotive alternator load-dump transients |
| **3.4** | 1 | **1N5822** Schottky Barrier Diode | `40V`, `3A` (`DO-201AD`) | Reverse-battery polarity protection with low forward voltage drop |
| **3.5** | 12 | **1N4007** Rectifier Diodes | `1000V`, `1A` (`DO-41`) | Reverse spike blocking on RPM, `IGN+`, `12V_ILL`, and all 8 light inputs |
| **3.6** | 4 | **1N4148** Fast Switching Diodes | `100V`, `200mA` (`DO-35`) | Ground-switched oil/handbrake isolation & Diesel `W` AC reverse clamp |
| **3.7** | 1 | **Power Inductor** | **`100µH`**, `2A+` shielded radial/toroid | LC input noise filter (suppresses ignition coil & alternator whine) |
| **3.8** | 1 | **Electrolytic Capacitor** | **`470µF`**, `35V` or `50V`, Low-ESR (`105°C`) | Bulk power reservoir & LC ripple filter |

---

## 4. Resistors & Ceramic Capacitors (0.25W / 0.5W / 1W)

| Item # | Qty | Value | Power / Voltage Rating | Circuit Location |
| :--- | :--- | :--- | :--- | :--- |
| **4.1** | 2 | **`15kΩ`** *(or `10kΩ`)* | **`1W`** Carbon/Metal Film | Petrol Coil `(-)` / Diesel Alternator `W` RPM optocoupler input |
| **4.2** | 1 | **`2.2kΩ`** | **`0.5W`** | Headlight illumination (`12V_ILL`) optocoupler input (`5V–14.8V` range) |
| **4.3** | 9 | **`4.7kΩ`** | **`0.5W`** | `IGN+` wake input (`1`) + 8 exterior/trailer lighting optocoupler inputs (`8`) |
| **4.4** | 16 | **`10kΩ`** | `0.25W` (`1%` Metal Film) | Optocoupler collector pull-ups (`11`), MOSFET gates (`2`), Float pull-up (`1`), `A3` divider (`1`), Spare (`1`) |
| **4.5** | 1 | **`47kΩ`** | `0.25W` (`1%` Metal Film) | Top leg of `BATT+` voltage divider (`ADS1115 A3`) |
| **4.6** | 3 | **`100Ω` / `1kΩ`** *(Match Senders)* | `0.25W` (`1%` Precision) | Reference resistors (`R_ref`) for Coolant, Oil & Fuel dividers + MOSFET gate resistors (`2`) |
| **4.7** | 1 | **`1kΩ`** | `0.25W` | Series ESD/noise protection resistor on Radiator Float input (`PCF8574 P1`) |
| **4.8** | 4 | **`1µF`** | `25V` X7R Ceramic | Analog RC smoothing caps on `ADS1115` channels `A0–A3` |
| **4.9** | 6 | **`100nF` (`0.1µF`)** | `50V` X7R Ceramic | IC power decoupling (`5`) + Radiator float switch noise filter (`1`) |
| **4.10** | 1 | **`100pF`** | `50V` C0G/NP0 Ceramic | High-frequency ignition spark glitch filter on `GPIO 0` (`RPM_IN`) |

---

## 5. Automotive Sensors, Relays & Hardware

| Item # | Qty | Component | Specification | Purpose / Role |
| :--- | :--- | :--- | :--- | :--- |
| **5.1** | 1 | **Stainless Steel Side-Mount Float Switch** | `304/316` SS, `M10` or `1/8" NPT`, Viton/Silicone seal, $\ge 120^\circ\text{C}$ / $20\text{ PSI}$, reversible float | Metal radiator header tank low-coolant sensor (wired Closed when wet) |
| **5.2** | 1 | **4-Pin Heavy-Duty Electronic Flasher Relay** | `12V`, Terminals **`49`, `49a`, `31`, `C2`** (e.g., Hella / Durite trailer flasher) | Replaces standard flasher; `C2` pin outputs `12V` pulses when trailer is connected |
| **5.3** | 1 | **24-Pin Keyed Automotive Connector Pair** | Molex Micro-Fit 3.0 (24-pin) or Deutsch DRC26-24S / DRC24-24P + crimp pins | Quick-disconnect rear gauge harness connector (20 active pins + 4 spares) |
| **5.4** | 1 | **Inline Blade Fuse Holder + `2A` Fuse** | Standard ATO/Mini automotive fuse holder | Protects constant `BATT+` feed right at the vehicle fuse box/battery |
| **5.5** | 1 | **Prototype Carrier PCB & Enclosure** | `50×70mm` double-sided perfboard (or custom KiCad PCB) + M2.5 brass standoffs | Mounts behind the Waveshare round screen inside the dash housing |
| **5.6** | 1 | **12-Pin 1.25mm Pitch JST/Molex Pigtail** | Matches Waveshare ESP32-S3-Touch-LCD-2.8C rear header (usually included in box) | Connects Waveshare display header to custom carrier PCB |
| **5.7** | 1 | **Twisted-Pair Shielded / Automotive Wire** | `0.5mm²` (`20 AWG`) thin-wall automotive FLRY wire (assorted colors) | Wiring loom between rear connector, radiator switch, and engine senders |
