# KiCad Schematic Footprint & JLCPCB SMT Assembly Table

**Board Target:** 2-Layer FR4 (`50mm × 68mm` or `60mm` Round), ENIG Finish, `3.0mm` Isolation Moat  
**JLCPCB Assembly Type:** Economic / Standard Single-Sided SMT Assembly (Top Side `F.Cu`)  
*(Note: JLCPCB "Basic" parts incur $0 feeder setup fees; "Extended" parts incur a ~$3 setup fee per unique reel).*

---

## 1. Integrated Circuits (ICs) & Optocouplers

| RefDes | Qty | Part / Value | KiCad 7/8 Footprint | LCSC Part # | JLCPCB Tier | Function / Net Assignment |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **U1** | 1 | `ADS1115IDGSR` (16-Bit ADC) | `Package_SO:MSOP-10_3x3mm_P0.5mm` | **C37593** | Extended | `I2C: 0x48` (`ADDR=GND`). Reads `A0` Temp, `A1` Oil, `A2` Fuel, `A3` Batt |
| **U2** | 1 | `PCF8574T` (I/O Expander #1) | `Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm` | **C86832** | Extended | `I2C: 0x21` (`A0=3V3, A1=GND, A2=GND`). `P0=ILL`, `P1=H2O`, `P2=Oil`, `P3=BrakeSw` |
| **U3** | 1 | `PCF8574T` (I/O Expander #2) | `Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm` | **C86832** | Extended | `I2C: 0x22` (`A0=GND, A1=3V3, A2=GND`). `P0..P7` Exterior & Trailer Lights |
| **U4** | 1 | `MB85RC256VPNF` (32KB FRAM) | `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm` | **C86932** | Extended | `I2C: 0x50` (`A0..A2=GND, WP=GND`). Non-volatile odometer storage |
| **OK1, OK2, OK3** | 3 | `PC817C` / `EL817C` (SMD Opto) | `Package_DIP:SMDIP-4_W9.53mm` | **C6640** | Basic | `OK1`: `IGN+` Wake (`GPIO 20`); `OK2`: RPM (`GPIO 0`); `OK3`: `12V_ILL` (`U2.P0`) |
| **OK4, OK5** | 2 | `LTV-847S` (Quad SMD Opto) | `Package_DIP:SMDIP-16_W9.53mm` | **C111092** | Extended | 8 isolated `12V` channels (`Park, Tail, Dim, Bright, Left, Right, Brake, C2`) |
| **U5** | 1 | `LM358DR` *(Optional Buffer)* | `Package_SO:SOIC-8_3.9x4.9mm_P1.27mm` | **C7950** | Basic | Optional high-impedance op-amp buffer if keeping factory dash gauges |

---

## 2. Power Switching, TVS & Protection Diodes

| RefDes | Qty | Part / Value | KiCad 7/8 Footprint | LCSC Part # | JLCPCB Tier | Function / Net Assignment |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Q1, Q2** | 2 | `AO3401A` (`30V 4A` P-MOSFET) | `Package_TO_SOT_SMD:SOT-23` | **C15127** | Basic | High-side load switches (`Q1` = Switched `5V` GPS; `Q2` = Switched `3.3V` ADC) |
| **D1** | 1 | `SMBJ18CA` (`18V 600W` Bi-TVS) | `Diode_SMD:D_SMB` | **C22455** | Basic | Clamps `40V–60V` automotive alternator load-dump spikes on `BATT+` |
| **D2** | 1 | `SS34` (`40V 3A` Schottky) | `Diode_SMD:D_SMA` | **C8678** | Basic | Reverse-polarity protection on `BATT+` input (SMD equivalent of `1N5822`) |
| **D3–D14** | 12 | `M7` (`1000V 1A` Rectifier) | `Diode_SMD:D_SMA` | **C95872** | Basic | SMD `1N4007` equivalent: reverse spike blocking on RPM, `IGN+`, `ILL+` & 8 lights |
| **D15–D18** | 4 | `1N4148W` (`100V` Fast Diode) | `Diode_SMD:D_SOD-123` | **C81598** | Basic | Ground-switched oil/handbrake isolation & Diesel `W` AC reverse clamp |
| **D19–D22** | 4 | `BAT54S` (Dual Schottky Clamp) | `Package_TO_SOT_SMD:SOT-23` | **C37704** | Basic | Over-voltage clamps (`3.3V`/`GND`) protecting `ADS1115` inputs `A0–A3` |
| **L1** | 1 | `100µH` (`2.2A` Shielded Inductor) | `Inductor_SMD:L_12x12mm_H6mm` | **C167220** | Extended | LC EMI/ripple choke before `MP1584` buck converter |

---

## 3. SMD Resistors (`0805` & `1206` / `2512` Power Ratings)

| RefDes | Qty | Value & Rating | KiCad 7/8 Footprint | LCSC Part # | JLCPCB Tier | Circuit Location |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **R1, R2** | 2 | **`15kΩ`** (`1W`, `5%`) | `Resistor_SMD:R_2512_6332Metric` | **C25454** | Extended | Petrol `Coil (-)` / Diesel `Alt W` current-limiting resistors (`OK2` input) |
| **R3** | 1 | **`2.2kΩ`** (`0.5W`, `5%`) | `Resistor_SMD:R_1210_3225Metric` | **C17922** | Extended | Headlight illumination (`12V_ILL`) input (`OK3`, `5V–14.8V` dimmer tolerant) |
| **R4–R12** | 9 | **`4.7kΩ`** (`0.25W`, `5%`) | `Resistor_SMD:R_1206_3216Metric` | **C17936** | Basic | `IGN+` wake input (`R4`) + 8 exterior/trailer light opto inputs (`R5–R12`) |
| **R13–R28** | 16 | **`10kΩ`** (`0.125W`, `1%`) | `Resistor_SMD:R_0805_2012Metric` | **C17414** | Basic | Opto collector pull-ups (`11`), MOSFET gates (`2`), Float pull-up (`1`), `A3` (`1`) |
| **R29** | 1 | **`47kΩ`** (`0.125W`, `1%`) | `Resistor_SMD:R_0805_2012Metric` | **C17713** | Basic | Top leg of `BATT+` voltage divider (`ADS1115 A3`, `0–18.8V` scale) |
| **R30–R32** | 3 | **`220Ω`** (`0.125W`, `1%`) | `Resistor_SMD:R_0805_2012Metric` | **C17557** | Basic | Precision divider reference resistors (`R_ref`) for Coolant, Oil & Fuel (`A0–A2`) |
| **R33** | 1 | **`1kΩ`** (`0.125W`, `1%`) | `Resistor_SMD:R_0805_2012Metric` | **C17513** | Basic | Series ESD/noise filter resistor on Radiator Float input (`U2.P1`) |
| **R34, R35** | 2 | **`100Ω`** (`0.125W`, `1%`) | `Resistor_SMD:R_0805_2012Metric` | **C17408** | Basic | Gate drive damping resistors between `GPIO 19` and `Q1/Q2` MOSFET gates |

---

## 4. SMD & Bulk Capacitors

| RefDes | Qty | Value & Voltage Rating | KiCad 7/8 Footprint | LCSC Part # | JLCPCB Tier | Circuit Location |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **C1** | 1 | **`470µF` `35V`** Electrolytic | `Capacitor_SMD:CP_Elec_10x10.5` | **C72496** | Extended | Main automotive bulk reservoir & LC ripple filter capacitor |
| **C2–C5** | 4 | **`1µF` `25V`** X7R Ceramic | `Capacitor_SMD:C_0805_2012Metric` | **C28323** | Basic | Analog RC anti-aliasing filter capacitors on `ADS1115` channels `A0–A3` |
| **C6–C11** | 6 | **`100nF` `50V`** X7R Ceramic | `Capacitor_SMD:C_0805_2012Metric` | **C49678** | Basic | IC decoupling (`U1–U5`) + Radiator float switch noise filter (`C11`) |
| **C12** | 1 | **`100pF` `50V`** C0G Ceramic | `Capacitor_SMD:C_0805_2012Metric` | **C1790** | Basic | Ignition spark glitch filter on `RPM_PULSE_IN` (`GPIO 0`) |

---

## 5. Connectors & Plug-In Modules (Hand-Solder / Through-Hole)

| RefDes | Qty | Component Description | KiCad 7/8 Footprint | Notes / Mating Part |
| :--- | :--- | :--- | :--- | :--- |
| **J1** | 1 | **12-Pin `1.25mm` Pitch Header** (Right-Angle / Vertical) | `Connector_Molex:Molex_PicoBlade_53047-1210_1x12_P1.25mm_Vertical` | Connects via 12-pin pigtail to Waveshare `ESP32-S3-Touch-LCD-2.8C` |
| **J2** | 1 | **5-Pin `2.54mm` Header** (GPS UART) | `Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical` | `1:5V_SW`, `2:V_BCKP(3V3)`, `3:GND`, `4:TX(GPIO44)`, `5:RX(GPIO43)` |
| **J3** | 1 | **24-Pin Rear Automotive Header** (Dual-Row `3.0mm`) | `Connector_Molex:Molex_Micro-Fit_3.0_43045-2412_2x12_P3.00mm_Vertical` | Mates with Molex Micro-Fit 3.0 24-pin vehicle wiring harness plug |
| **MOD1** | 1 | **MP1584EN Step-Down Buck Module** (`5.0V` Out) | `Connector_PinHeader_2.54mm:PinHeader_2x04_P2.54mm_Vertical` | Soldered flat onto 4 corner pins (`IN+`, `IN-`, `OUT+`, `OUT-`) |
| **H1–H4** | 4 | **M2.5 Mounting Holes** (`2.7mm` Drill, `5.0mm` Pad) | `MountingHole:MountingHole_2.7mm_M2.5_Pad_Via` | Aligns with Waveshare rear brass standoff pattern |

---

## 6. Exporting KiCad Files for JLCPCB SMT Assembly

1. **Add JLCPCB Fields in KiCad Symbol Properties:** Add a custom field named `LCSC` to every symbol in KiCad Eeschema and paste the exact `Cxxxxx` code from the table above.
2. **Generate Fabrication Files:**
   * **Gerbers (`F.Cu`, `B.Cu`, `F.Mask`, `B.Mask`, `F.SilkS`, `B.SilkS`, `Edge.Cuts`)** + **Excellon Drill Files** $\rightarrow$ Zip into `gerbers.zip`.
   * **BOM (`bom.csv`)** with columns: `Comment`, `Designator`, `Footprint`, `LCSC`.
   * **Component Placement (`positions.csv`)** via *File $\rightarrow$ Fabrication Outputs $\rightarrow$ Component Placement (.pos)* in **millimeters**, renamed columns to `Designator`, `Mid X`, `Mid Y`, `Layer`, `Rotation`.