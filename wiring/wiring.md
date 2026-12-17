# Complete Pin-by-Pin Wiring Diagram (`wiring.md`)

**Target Hardware:** Waveshare `ESP32-S3-Touch-LCD-2.8C` (or `4.0"` variant) + Custom Sensor & Lighting Carrier PCB  
**Engine & Vehicle Support:** Vintage Petrol (`Coil -`) or Mechanical Diesel (`Alternator W`), Metal Radiator Float Switch, Full Exterior Lighting & 7-Pin Trailer Detection  

---

## 1. Important Hardware & I2C Bus Rules

1. **Avoid I2C Address `0x20` Conflict:** The Waveshare display board includes an internal `TCA9554` I/O expander on `GPIO 7 / GPIO 15` at address **`0x20`**. Set your two external **`PCF8574`** expanders to:
   * **`PCF8574 #1` (Engine & Core Warnings):** Address **`0x21`** (`A0 = 3.3V`, `A1 = GND`, `A2 = GND`)
   * **`PCF8574 #2` (Exterior & Trailer Lights):** Address **`0x22`** (`A0 = GND`, `A1 = 3.3V`, `A2 = GND`)
2. **USB vs. GPS UART Multiplexer:** On the Waveshare 2.8C board, `GPIO 43` (`TXD`) and `GPIO 44` (`RXD`) share a USB-UART switch (`FSUSB42`). The external UART pins are active **only when the USB Type-C cable is unplugged**. Unplug USB when testing live GPS telemetry.
3. **Star Grounding:** Connect all sensor ground returns, optocoupler emitters, and module grounds to a single unified ground plane (`SIG_GND`) on the carrier PCB. Do not rely on the vehicle steel chassis as a sensor return path.

---

## 2. Master System & Power Schematic

    ====================================================================================================
                                 1. AUTOMOTIVE POWER & LOAD-SWITCH STAGE
    ====================================================================================================
    [BATT+ 12V] ──[2A Fuse]──[1N5822]──┬──[1.5KE18CA TVS]──┬──[100µH]──┬──► MP1584 Buck (VIN+)
                                       │                   │           │
                                      GND                 GND       [470µF 35V]
                                                                       │
                                                                      GND

    MP1584 Buck (VOUT = 5.0V) ──┬─────────────────────────────────────────► Waveshare Pin 2 (VBus 5V)
                                │
                                └──[ AO3401A P-MOSFET #1 ]──(Switched 5V)─► u-blox GPS VCC + Antenna
                                          ▲
                                          ├──[ 10kΩ Pull-Up ]──► 5.0V
                                          └──[ 100Ω Gate ]─────► Waveshare Pin 3 (GPIO 19)
                                                                 (LOW = Awake/ON, HIGH = Sleep/OFF)

    Waveshare Pin 6 (3V3 Out) ──┬──[ AO3401A P-MOSFET #2 ]──(Switched 3.3V)► ADS1115 VDD + LM358 Op-Amp
                                │         ▲
                                │         ├──[ 10kΩ Pull-Up ]──► 3.3V
                                │         └──[ 100Ω Gate ]─────► Waveshare Pin 3 (GPIO 19)
                                │
                                └──(Always-On 3.3V)────────────────────────► MB85RC256V FRAM VCC +
                                                                             PCF8574 #1 & #2 VCC +
                                                                             Opto Pull-Ups + GPS V_BCKP

    ====================================================================================================
                                 2. IGNITION SENSE & RTC WAKE-UP (ext0)
    ====================================================================================================
    [IGN+ 12V] ───[ 4.7kΩ 0.5W ]───[ 1N4007 ]───► 4N35 (#1) Pin 1 (Anode)
    [Chassis GND] ──────────────────────────────► 4N35 (#1) Pin 2 (Cathode)

                                                  4N35 (#1) Pin 5 (Collector) ──┬──► Waveshare Pin 4 (GPIO 20)
                                                                                └──[10kΩ]──► Always-On 3.3V
                                                  4N35 (#1) Pin 4 (Emitter) ───────► Signal GND

---

## 3. Waveshare 12-Pin Header Pinout Table

Connect the 12-pin multi-function header on the back of the Waveshare ESP32-S3 display board to your carrier PCB:

| Header Pin | Waveshare Label | ESP32-S3 GPIO | Signal Name | Destination / Connection |
| :--- | :--- | :--- | :--- | :--- |
| **1** | `GND` | `GND` | `PWR_GND` | MP1584 Buck `GND` |
| **2** | `VBus` | `5V` | `PWR_5V_IN` | MP1584 Buck `5.0V` Regulated Output |
| **3** | `D-` | `GPIO 19` | `PERIPH_PWR_EN` | Gates of `AO3401A` P-MOSFETs (`LOW` = ON, `HIGH` = Sleep) |
| **4** | `D+` | `GPIO 20` | `IGN_WAKE_SENSE` | `4N35 (#1)` Collector (`RTC` pin for `ext0` wake-up) |
| **5** | `GND` | `GND` | `SIG_GND` | Carrier PCB Star Ground Plane |
| **6** | `3V3` | `3.3V` | `ALWAYS_ON_3V3` | Always-On `3.3V` Rail & P-MOSFET #2 Source |
| **7** | `SCL` | `GPIO 7` | `I2C_SCL` | `ADS1115`, `PCF8574 #1`, `PCF8574 #2`, `MB85RC256V` (`SCL`) |
| **8** | `SDA` | `GPIO 15` | `I2C_SDA` | `ADS1115`, `PCF8574 #1`, `PCF8574 #2`, `MB85RC256V` (`SDA`) |
| **9** | `TXD` | `GPIO 43` | `GPS_UART_TX` | `u-blox NEO-M8N / M10` **RX** Pin |
| **10** | `RXD` | `GPIO 44` | `GPS_UART_RX` | `u-blox NEO-M8N / M10` **TX** Pin |
| **11** | `NC` | — | — | Leave Unconnected |
| **12** | `IO0` | `GPIO 0` | `RPM_PULSE_IN` | `4N35 (#2)` Collector (Hardware `PCNT` input; uses internal `10kΩ` pull-up) |

> **Onboard Buzzer:** The Waveshare 2.8C includes an onboard buzzer wired to internal expander pin `EXIO8`. Trigger it over I2C (`0x20`) for low-coolant alarms, overdue service alerts, or subtle turn-signal clicks without using an external GPIO.

---

## 4. Isolated Engine & Core Warning Circuits

### 4.1 Engine RPM Pickup (Petrol Coil `-` OR Diesel Alternator `W`)

    [Petrol Coil (-)] ──[ 15kΩ 1W ]──[ 1N4007 ]──┬──► 4N35 (#2) Pin 1 (Anode)
      (OR)                                       │
    [Diesel Alt (W)]  ──[ 10kΩ 1W ]──[ 1N4148 ]──┘   (Diesel AC: place reverse 1N4148 across Pins 1 & 2)

    [Chassis GND] ──────────────────────────────────► 4N35 (#2) Pin 2 (Cathode)

                                                      4N35 (#2) Pin 5 (Collector) ──┬──► Waveshare Pin 12 (GPIO 0)
                                                                                    ├──[100pF]──► Signal GND
                                                                                    └──(Internal 10kΩ Pull-Up)
                                                      4N35 (#2) Pin 4 (Emitter) ───────► Signal GND

### 4.2 Headlight Illumination Sense (`12V_ILL` -> Day/Night Mode)

    [Dash ILL+ (5V–14.8V)] ──[ 2.2kΩ 0.5W ]──[ 1N4007 ]──► 4N35 (#3) Pin 1 (Anode)
    [Chassis GND] ───────────────────────────────────────► 4N35 (#3) Pin 2 (Cathode)

                                                           4N35 (#3) Pin 5 (Collector) ──┬──► PCF8574 #1 (0x21) Pin P0
                                                                                         └──[10kΩ]──► Always-On 3.3V
                                                           4N35 (#3) Pin 4 (Emitter) ───────► Signal GND

* **Logic State:** `PCF8574 #1 P0 = HIGH (1)` -> **Day Mode** | `PCF8574 #1 P0 = LOW (0)` -> **Night Mode**.

### 4.3 Metal Radiator Coolant Level Float Switch (`PCF8574 #1 P1`)

    [Always-On 3.3V] ──[ 10kΩ Pull-Up ]──┬──[ 1kΩ Series ]───► PCF8574 #1 (0x21) Pin P1
                                         │
                                     [ 100nF ] (Ceramic Cap to Signal GND)
                                         │
    [Radiator Float Switch Wire 1] ──────┴───────────────────► Twisted-Pair Signal
    [Radiator Float Switch Wire 2] ──────────────────────────► Twisted-Pair Return to Signal GND

* **Switch Orientation:** Closed when float is lifted by coolant; Open when float drops.
* **Logic State:** `PCF8574 #1 P1 = LOW (0)` -> **Coolant OK** | `PCF8574 #1 P1 = HIGH (1)` -> **Low Coolant / Broken Wire**.

---

## 5. Exterior Lighting & Trailer Isolation (`LTV-847` Quad Optocouplers -> `PCF8574 #2`)

Use **two `LTV-847` 4-channel optocoupler ICs** (8 channels total) to isolate all exterior `12V` lighting feeds and the `C2` trailer flasher output. Every channel uses the exact same input and output topology:

    [12V Light Circuit] ──[ 4.7kΩ 0.5W ]──[ 1N4007 ]──► LTV-847 Anode (Pin 1, 3, 5, or 7)
    [Chassis GND] ────────────────────────────────────► LTV-847 Cathode (Pin 2, 4, 6, or 8)

                                                        LTV-847 Collector ──┬──► PCF8574 #2 (0x22) Pin Px
                                                                            └──[10kΩ]──► Always-On 3.3V
                                                        LTV-847 Emitter ───────► Signal GND

### 5.1 Trailer Indicator Detection Wiring (4-Pin Electronic Flasher Relay)
Replace the standard 3-pin flasher relay with a heavy-duty **4-pin trailer flasher relay (`49`, `49a`, `31`, `C2`)**:
* **`49`:** `12V` Fused Ignition/Hazard Supply
* **`49a`:** Output to Indicator Stalk Switch (`Left / Right`)
* **`31`:** Chassis Ground
* **`C2`:** Trailer Pilot Output -> Wire to **`LTV-847 #2` Channel 4** (`PCF8574 #2 P7`). Pulses `12V` only when total indicator load exceeds `~50W` (car + trailer plugged into the 7-pin SABS/ISO 1724 socket).

---

## 6. Complete I2C Bus Device Pinouts (`SDA = GPIO 15`, `SCL = GPIO 7`)

*(The Waveshare board includes onboard `4.7kΩ` I2C pull-ups; do not add extra pull-ups on the carrier PCB).*

### 6.1 `ADS1115` 16-Bit ADC (`I2C Address: 0x48`)

| ADS1115 Pin | Connection | Circuit Details |
| :--- | :--- | :--- |
| **`VDD`** | Switched `3.3V` | Powered via `AO3401A` P-MOSFET #2 (cuts power in deep sleep) |
| **`GND`** | `SIG_GND` | Star ground |
| **`ADDR`** | `SIG_GND` | Sets I2C address to **`0x48`** |
| **`SCL` / `SDA`** | `GPIO 7` / `GPIO 15` | Shared I2C bus |
| **`A0`** | Coolant Temp Sender | Voltage divider midpoint (`3.3V` -> `R_ref` -> `A0` -> Sender -> `GND`) + `1µF` cap to `GND` |
| A1 | Oil Pressure Sender | Voltage divider midpoint (3.3V -> R_ref -> A1 -> Sender -> GND) + 1µF cap to GND |
| A2 | Fuel Level Float | Voltage divider midpoint (3.3V -> R_ref -> A2 -> Sender -> GND) + 1µF cap to GND |
| A3 | Battery Voltage | Divider midpoint: [BATT+] -> 47kΩ -> A3 -> 10kΩ -> SIG_GND (0–18.8V range) |


### 6.2 PCF8574 #1 — Core & Engine Warnings (I2C Address: 0x21)


|PCF8574 #1 |Pin	|Connection	Function & Logic (0 = Active / LOW)|
| :--- | :--- | :--- |
|VCC	|Always-On 3.3V	|Continuous 3.3V rail|
|A0	|Always-On 3.3V	|Address bit 0 = 1|
|GND, A1, A2	|SIG_GND	|Address bits 1,2 = 0 -> Sets address to 0x21|
|SCL / SDA	|GPIO 7 / GPIO 15	|Shared I2C bus|
|P0	|4N35 (#3) Collector	|Headlight Illumination (0 = Night Mode, 1 = Day Mode)|
|P1	|Radiator Float Switch	|Coolant Level (0 = OK, 1 = Low Coolant / Broken Wire)|
|P2	|Low Oil Pressure Switch	|Ground-switched OEM switch via 1N4148 diode + 10kΩ pull-up (0 = Low Oil)|
|P3	|Handbrake / Brake Fluid	|Ground-switched switch via 1N4148 diode + 10kΩ pull-up (0 = Brake Engaged)|
|P4–P7	|Spare Aux Inputs	|Reserved (tie to 3.3V via 10kΩ or leave pulled high internally)|


### 6.3 PCF8574 #2 — Exterior & Trailer Lighting (I2C Address: 0x22)


|PCF8574 #2 Pin	|Connection	|Lighting Circuit & DIN Terminal (0 = Lamp ON)|
| :--- | :--- | :--- |
|VCC	|Always-On 3.3V	|Continuous 3.3V rail|
|A1	|Always-On 3.3V	|Address bit 1 = 1|
|GND, A0, A2	|SIG_GND	|Address bits 0,2 = 0 -> Sets address to 0x22|
|SCL / SDA	|GPIO 7 / GPIO 15	|Shared I2C bus|
|P0	|LTV-847 #1 Ch 1	|Park Lights (Terminal 58)|
|P1	|LTV-847 #1 Ch 2	|Tail Lights (Terminal 58L / 58R)|
|P2	|LTV-847 #1 Ch 3	|Dim / Low Beam (Terminal 56b)|
|P3	|LTV-847 #1 Ch 4	|Bright / High Beam (Terminal 56a)|
|P4	|LTV-847 #2 Ch 1	|Left Indicator (Terminal 49a-L)|
|P5	|LTV-847 #2 Ch 2	|Right Indicator (Terminal 49a-R)|
|P6	|LTV-847 #2 Ch 3	|Brake Lights (Terminal 54)|
|P7	|LTV-847 #2 Ch 4	|Trailer Indicator (Flasher Relay Terminal C2)|


### 6.4 MB85RC256V 32KB FRAM (I2C Address: 0x50)


|FRAM Pin	|Connection	|Function|
| :--- | :--- | :--- |
|VCC	|Always-On 3.3V	|Continuous 3.3V rail|
|GND, A0, A1, A2	|SIG_GND	|Sets I2C address to 0x50|
|WP	|SIG_GND	|Write-Protect disabled (allows odometer writes)|
|SCL / SDA	|GPIO 7 / GPIO 15	|Shared I2C bus|


### 7. u-blox NEO-M8N / NEO-M10 GPS Module Wiring


|GPS Module Pin	|Connects To|	Notes|
| :--- | :--- | :--- |
|VCC	|Switched 5.0V (AO3401A #1)	|Powers GPS RF engine & active antenna; shut off in deep sleep|
|V_BCKP	|Always-On 3.3V	|Powers internal RTC & ephemeris RAM (~15µA) for <2s Hot-Start
|GND	|SIG_GND	|Star ground|
|TX	|Waveshare Pin 10 (GPIO 44 / RXD)	|3.3V TTL NMEA/UBX output to ESP32|
|RX	|Waveshare Pin 9 (GPIO 43 / TXD)	|3.3V TTL UBX command input from ESP32|


### 8. Rear Housing Connector Pinout (18-Pin Automotive Connector)

Use an 18-pin keyed automotive connector (e.g., Molex MX150 18-way or Deutsch DRC/DTM 18-pin) on the rear of the gauge housing so the cluster can be unplugged cleanly from the dashboard harness:

|Pin	|Wire Function	|Harness Connection|
| :--- | :--- | :--- |
|1	|BATT+ (12V Constant)	|Fused (2A) constant battery feed|
|2	|IGN+ (12V Switched)	|Key-switched ignition feed|
|3	|GND (Main Ground)	|Clean battery/chassis ground stud|
|4	|12V_ILL (Dash Dimmer)	|Instrument panel illumination feed (5V–14.8V)|
|5	|RPM_IN	|Ignition Coil (-) OR Diesel Alternator W|
|6	|COOLANT_TEMP_SENDER	|Engine block coolant temperature NTC sender|
|7	|OIL_PRESSURE_SENDER	|Engine oil pressure variable sender|
|8	|FUEL_LEVEL_SENDER	|Fuel tank float sender|
|9	|COOLANT_LVL_SIG	|Radiator float switch signal wire (twisted pair)|
|10	|COOLANT_LVL_GND	|Radiator float switch dedicated return ground (twisted pair)|
|11	|WARN_OIL_SWITCH	|OEM low oil pressure switch (ground-switched)|
|12	|WARN_HANDBRAKE	|Handbrake / brake fluid warning switch (ground-switched)|
|13	|LIGHT_PARK (58)	|Front park lights feed (12V)|
|14	|LIGHT_TAIL (58L/R)	|Rear tail lights feed (12V)|
|15	|LIGHT_DIM (56b)	|Low-beam headlights feed (12V)|
|16	|LIGHT_BRIGHT (56a)	|High-beam headlights feed (12V)|
|17	|LIGHT_LEFT (49a-L)	|Left turn signal feed (12V)|
|18	|LIGHT_RIGHT (49a-R)	|Right turn signal feed (12V)|
|19	|LIGHT_BRAKE (54)	|Brake pedal switch output (12V)|
|20	|TRAILER_C2	|4-pin trailer flasher relay C2 pilot output (12V)|

(Note: Use a 20-pin or 24-pin Molex Micro-Fit 3.0 / Deutsch DRC connector to accommodate all 20 signals plus 4 spare pins for future expansion).