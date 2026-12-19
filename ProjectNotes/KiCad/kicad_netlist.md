# KiCad Eeschema Pin-to-Pin Netlist (`kicad_netlist.md`)

**Convention:**
* **`CHASSIS_GND`:** Dirty automotive ground side (left of optocoupler barrier).
* **`SIG_GND`:** Clean logic ground plane (right of optocoupler barrier).
* **`+3V3`:** Always-on 3.3V from Waveshare `J1.6`.
* **`+3V3_SW` / `+5V_SW`:** Switched rails controlled by `GPIO 19` (`PERIPH_PWR_EN`).

---

## 1. Power Supply & Load Switch Nets

| Net Name | Connected Pins (`RefDes.Pin`) | Notes |
| :--- | :--- | :--- |
| **`BATT_RAW`** | `J3.1`, `D2.2` (Anode) | Unfiltered `12V` constant battery input |
| **`BATT_PROT`** | `D2.1` (Cathode), `D1.1`, `L1.1`, `R29.1` | Reverse-protected & TVS-clamped `12V` rail |
| **`BATT_FILT`** | `L1.2`, `C1.1` (`+`), `MOD1.1` (`VIN+`) | LC-filtered `12V` input to `MP1584` buck module |
| **`+5V`** | `MOD1.3` (`VOUT+`), `J1.2` (`VBus`), `Q1.2` (Source), `R13.1` | Main `5.0V` rail (powers Waveshare display & `Q1`) |
| **`+5V_SW`** | `Q1.3` (Drain), `J2.1` (`GPS_VCC`) | Switched `5.0V` rail (`OFF` in deep sleep) |
| **`Q1_GATE`** | `Q1.1` (Gate), `R13.2`, `R34.1` | Pulled up to `+5V` via `R13` (`10kΩ`) |
| **`+3V3`** | `J1.6`, `Q2.2` (Source), `R14.1`, `R15.1`–`R26.1`, `U2.16`, `U2.1`, `U3.16`, `U3.2`, `U4.8`, `J2.2` (`V_BCKP`), `C6.1`, `C7.1`, `C8.1`, `C9.1`, `D19.2`, `D20.2`, `D21.2`, `D22.2` | Always-on `3.3V` rail (`U2.A0=1`, `U3.A1=1`, `FRAM`, `GPS V_BCKP`, pull-ups & Schottky clamps) |
| **`+3V3_SW`** | `Q2.3` (Drain), `U1.8` (`VDD`), `R30.1`, `R31.1`, `R32.1`, `C10.1` | Switched `3.3V` rail for `ADS1115` & sender dividers |
| **`Q2_GATE`** | `Q2.1` (Gate), `R14.2`, `R35.1` | Pulled up to `+3V3` via `R14` (`10kΩ`) |
| **`CHASSIS_GND`** | `J3.3`, `D1.2`, `C1.2` (`-`), `MOD1.2` (`VIN-`), `OK1.2`, `OK2.2`, `OK3.2`, `OK4.2`, `OK4.4`, `OK4.6`, `OK4.8`, `OK5.2`, `OK5.4`, `OK5.6`, `OK5.8` | Dirty automotive ground (keep `3.0mm` moat from `SIG_GND`) |
| **`SIG_GND`** | `MOD1.4` (`VOUT-`), `J1.1`, `J1.5`, `J2.3`, `J3.10`, `U1.1` (`ADDR`), `U1.3` (`GND`), `U2.2` (`A1`), `U2.3` (`A2`), `U2.8` (`VSS`), `U3.1` (`A0`), `U3.3` (`A2`), `U3.8` (`VSS`), `U4.1` (`A0`), `U4.2` (`A1`), `U4.3` (`A2`), `U4.4` (`VSS`), `U4.7` (`WP`), `OK1.3`, `OK2.3`, `OK3.3`, `OK4.15`, `OK4.13`, `OK4.11`, `OK4.9`, `OK5.15`, `OK5.13`, `OK5.11`, `OK5.9`, `R28.2`, `C2.2`–`C12.2`, `D19.1`–`D22.1` | Clean logic ground plane (`B.Cu` flood) |

---

## 2. Core MCU Bus & Control Nets (`Waveshare J1`)

| Net Name | Connected Pins (`RefDes.Pin`) | Notes |
| :--- | :--- | :--- |
| **`PERIPH_PWR_EN`** | `J1.3` (`GPIO 19`), `R34.2`, `R35.2` | Drives `Q1` & `Q2` gates (`LOW` = ON, `HIGH` = Sleep) |
| **`IGN_WAKE_SENSE`** | `J1.4` (`GPIO 20`), `OK1.4` (Collector), `R15.2` | RTC wake-up pin (`ext0`, active `LOW`) |
| **`I2C_SCL`** | `J1.7` (`GPIO 7`), `U1.10` (`SCL`), `U2.14` (`SCL`), `U3.14` (`SCL`), `U4.6` (`SCL`) | `400 kHz` I2C Clock |
| **`I2C_SDA`** | `J1.8` (`GPIO 15`), `U1.9` (`SDA`), `U2.15` (`SDA`), `U3.15` (`SDA`), `U4.5` (`SDA`) | `400 kHz` I2C Data |
| **`GPS_UART_TX`** | `J1.9` (`GPIO 43`), `J2.5` (`GPS_RX`) | ESP32 TX $\rightarrow$ u-blox RX |
| **`GPS_UART_RX`** | `J1.10` (`GPIO 44`), `J2.4` (`GPS_TX`) | u-blox TX $\rightarrow$ ESP32 RX |
| **`RPM_PULSE_IN`** | `J1.12` (`GPIO 0`), `OK2.4` (Collector), `C12.1` | Hardware `PCNT` input (`100pF` glitch cap `C12`) |

---

## 3. Isolated Engine & Core Warning Nets (`U2` — `PCF8574 #1` @ `0x21`)

| Net Name | Connected Pins (`RefDes.Pin`) | Notes |
| :--- | :--- | :--- |
| **`IGN_12V_IN`** | `J3.2`, `R4.1` | Switched `12V` ignition input |
| **`IGN_OPTO_A`** | `R4.2`, `D3.2` (Anode) | Current-limited `IGN+` |
| **`IGN_OPTO_K`** | `D3.1` (Cathode), `OK1.1` (Anode) | Feeds `OK1` optocoupler LED |
| **`RPM_12V_IN`** | `J3.5`, `R1.1`, `R2.1` | Petrol `Coil (-)` or Diesel `Alt W` (`R1`/`R2` parallel = `7.5kΩ` or populate 1 for `15kΩ`) |
| **`RPM_OPTO_A`** | `R1.2`, `R2.2`, `D4.2` (Anode), `D15.1` (Cathode) | `D15.2` (Anode) ties to `CHASSIS_GND` for Diesel AC reverse clamp |
| **`RPM_OPTO_K`** | `D4.1` (Cathode), `OK2.1` (Anode) | Feeds `OK2` optocoupler LED |
| **`ILL_12V_IN`** | `J3.4`, `R3.1` | Dash illumination `5V–14.8V` input |
| **`ILL_OPTO_A`** | `R3.2`, `D5.2` (Anode) | `2.2kΩ` resistor ensures trigger down to `5V` rheostat dim |
| **`ILL_OPTO_K`** | `D5.1` (Cathode), `OK3.1` (Anode) | Feeds `OK3` optocoupler LED |
| **`DAY_NIGHT_SENSE`** | `U2.4` (`P0`), `OK3.4` (Collector), `R16.2` | `0` = Night Mode, `1` = Day Mode |
| **`COOLANT_LVL_RAW`** | `J3.9`, `R27.2`, `C11.1`, `R33.1` | Radiator float switch signal (`R27.1` ties to `+3V3`) |
| **`COOLANT_LVL_IN`** | `U2.5` (`P1`), `R33.2` | Filtered radiator float input (`0` = OK, `1` = Low) |
| **`WARN_OIL_EXT`** | `J3.11`, `D16.1` (Cathode) | OEM ground-switched oil pressure light wire |
| **`WARN_OIL_IN`** | `U2.6` (`P2`), `D16.2` (Anode), `R17.2` | `0` = Low Oil Pressure |
| **`WARN_BRK_EXT`** | `J3.12`, `D17.1` (Cathode) | Ground-switched handbrake / fluid switch wire |
| **`WARN_BRK_IN`** | `U2.7` (`P3`), `D17.2` (Anode), `R18.2` | `0` = Handbrake Engaged |

---

## 4. Isolated Exterior & Trailer Lighting Nets (`OK4`, `OK5` $\rightarrow$ `U3` `PCF8574 #2` @ `0x22`)

| Light Circuit | Connector Pin | Input Resistor (`4.7kΩ`) | Blocking Diode (`M7`) | Opto LED (`Anode` / `Cathode`) | Opto Output (`Collector`) | `U3` Pin & Pull-Up |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Park (`58`)** | `J3.13` | `R5.1` $\rightarrow$ `R5.2` | `D6.2` $\rightarrow$ `D6.1` | `OK4.1` / `OK4.2` | `OK4.16` | `U3.4` (`P0`), `R19.2` |
| **Tail (`58L/R`)** | `J3.14` | `R6.1` $\rightarrow$ `R6.2` | `D7.2` $\rightarrow$ `D7.1` | `OK4.3` / `OK4.4` | `OK4.14` | `U3.5` (`P1`), `R20.2` |
| **Dim (`56b`)** | `J3.15` | `R7.1` $\rightarrow$ `R7.2` | `D8.2` $\rightarrow$ `D8.1` | `OK4.5` / `OK4.6` | `OK4.12` | `U3.6` (`P2`), `R21.2` |
| **Bright (`56a`)** | `J3.16` | `R8.1` $\rightarrow$ `R8.2` | `D9.2` $\rightarrow$ `D9.1` | `OK4.7` / `OK4.8` | `OK4.10` | `U3.7` (`P3`), `R22.2` |
| **Left (`49a-L`)** | `J3.17` | `R9.1` $\rightarrow$ `R9.2` | `D10.2` $\rightarrow$ `D10.1` | `OK5.1` / `OK5.2` | `OK5.16` | `U3.9` (`P4`), `R23.2` |
| **Right (`49a-R`)** | `J3.18` | `R10.1` $\rightarrow$ `R10.2` | `D11.2` $\rightarrow$ `D11.1` | `OK5.3` / `OK5.4` | `OK5.14` | `U3.10` (`P5`), `R24.2` |
| **Brake (`54`)** | `J3.19` | `R11.1` $\rightarrow$ `R11.2` | `D12.2` $\rightarrow$ `D12.1` | `OK5.5` / `OK5.6` | `OK5.12` | `U3.11` (`P6`), `R25.2` |
| **Trailer (`C2`)** | `J3.20` | `R12.1` $\rightarrow$ `R12.2` | `D13.2` $\rightarrow$ `D13.1` | `OK5.7` / `OK5.8` | `OK5.10` | `U3.12` (`P7`), `R26.2` |

*(Note: All `R19.1`–`R26.1` pull-up resistors connect to `+3V3`; all `OK4`/`OK5` emitters `Pins 15, 13, 11, 9` connect to `SIG_GND`).*

---

## 5. 16-Bit Analog ADC Nets (`U1` — `ADS1115` @ `0x48`)

| Net Name | Connected Pins (`RefDes.Pin`) | Notes |
| :--- | :--- | :--- |
| **`ADC_COOLANT`** | `U1.4` (`AIN0`), `J3.6`, `R30.2`, `C2.1`, `D19.3` | `R30` (`220Ω`) pull-up to `+3V3_SW`; `D19` (`BAT54S`) clamps `0–3.3V` |
| **`ADC_OIL_PRESS`** | `U1.5` (`AIN1`), `J3.7`, `R31.2`, `C3.1`, `D20.3` | `R31` (`220Ω`) pull-up to `+3V3_SW`; `D20` (`BAT54S`) clamps `0–3.3V` |
| **`ADC_FUEL_LVL`** | `U1.6` (`AIN2`), `J3.8`, `R32.2`, `C4.1`, `D21.3` | `R32` (`220Ω`) pull-up to `+3V3_SW`; `D21` (`BAT54S`) clamps `0–3.3V` |
| **`ADC_BATT_V`** | `U1.7` (`AIN3`), `R29.2`, `R28.1`, `C5.1`, `D22.3` | `47kΩ / 10kΩ` divider from `BATT_PROT` (`Ratio = 5.7`) |
