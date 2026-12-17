# Calibrating Sender

To support Land Rover (Smiths), Chev (GM), Ford, and Jeep (AMC/Chrysler)—plus the most common classic and aftermarket standards in South Africa. Adding VDO (European / VW / Mercedes / aftermarket standard), Toyota / Nissan (Japanese classics), and Stewart Warner / AutoMeter (universal aftermarket), and converting raw ADC volts into actual Ohms (Ω) first so one universal piecewise-linear lookup table handles any brand cleanly.

## 1. Why Convert ADC Volts to Ohms (Ω) First?

Because your ADS1115 reads the midpoint of a voltage divider (3.3V → R_ref → Ax → Sender → GND), calculating the sender's resistance in Ohms makes your lookup tables completely independent of supply voltage drift:

\(R_{\text{sender}}=R_{\text{ref}}\times \frac{V_{\text{ADC}}}{3.3\text{V}-V_{\text{ADC}}}\)

• Recommended R_ref Choice: Use a 220Ω (1% metal film) reference resistor on A0, A1, and A2. It keeps self-heating current low (< 15 mA) while giving high resolution across both low-ohm (0–90Ω GM/Ford) and mid-ohm (10–250Ω VDO/Smiths/AutoMeter) senders.

## 2. Recommended Brand Presets & Ohm Curves

In addition to Land Rover, Chev, Ford, and Jeep, add these three essential profiles so your gauge covers virtually every classic 4x4, muscle car, and restomod:

* 1. **VDO / Bosch (European & Aftermarket Standard):** The dominant aftermarket gauge/sender brand in South Africa, plus classic Mercedes-Benz, VW, and BMW.
* 2. **Toyota / Nissan (Classic Japanese):** Essential for Land Cruisers, Hiluxes, and Patrols (110Ω Empty → 3Ω Full on fuel).
* 3. **Stewart Warner / AutoMeter (240–33Ω):** The universal US aftermarket standard used in most replacement fuel tank floats and V8 swap kits.

**A. Fuel Level Sender Presets (Empty Ω → Full Ω)**


|Preset Name	|Vehicle / Application	|Empty (0%)	|Half (50%)	|Full (100%)	|Direction|
|:---|:---|:---|:---|:---|:---|
|Land Rover (Smiths)	|Series II/IIA/III & Early Defender (110/90)	|240 Ω	|68 Ω	|20 Ω	|High → Low|
|Chev / GM (1965–1997)	|Classic Chev V8, C10, Camaro, El Camino	|0 Ω	|45 Ω	|90 Ω	|Low → High|
|Chev / GM (Pre-1965)	|Early 1950s–1964 GM / Chev	|0 Ω	|15 Ω	|30 Ω	|Low → High|
|Ford (Pre-1987) & Jeep	|Classic Ford, Mustang, F-Series & CJ/YJ Jeep|	|73 Ω	|23 Ω	|10 Ω	|High → Low|
|Ford (1987+)	|Late 80s–90s Ford & Bronco	|16 Ω	|65 Ω	|158 Ω	|Low → High|
|VDO / European	|VDO Tube/Arm Senders, Mercedes, VW	|10 Ω	|95 Ω	|180 Ω	|Low → High|
|Toyota / Nissan	|Classic Land Cruiser, Hilux, Safari	|110 Ω	|32 Ω	|3 Ω	|High → Low|
|AutoMeter / SW	|Universal Aftermarket Float Senders	|240 Ω	|103 Ω	|33 Ω	|High → Low|


**B. Coolant Temperature Sender Presets (Cold Ω → Hot Ω)**


|Preset Name	|40°C (104°F)	|80°C (176°F)	|100°C (212°F)	|120°C (248°F)	|Notes|
|:---|:---|:---|:---|:---|:---|
|Land Rover (Smiths)	|~550 Ω	|~95 Ω	|~50 Ω	|~30 Ω	|Classic 5/8" UNF Smiths sender (Series / V8 / Tdi)|
|Chev / GM (1965–1995)	|~1,450 Ω	|~320 Ω	|~177 Ω	|~105 Ω	|Standard GM 1-wire dash NTC sender|
|Ford & Jeep (Pre-1987)	|~180 Ω	|~32 Ω	|~18 Ω	|~10 Ω	|Bimetallic-style low-ohm sender (e.g., Ford TS24 / Jeep)|
|VDO (120°C Standard)	|287 Ω	|69 Ω	|38.5 Ω	|22.7 Ω	|Most common VDO replacement sender (323-801 series)|
|Bosch / EFI NTC	|1,175 Ω	|322 Ω	|186 Ω	|112 Ω	|Standard Bosch M12 coolant sensor (2.5kΩ @ 20°C)|


**C. Oil Pressure Sender Presets (0 Bar → 5 Bar / 80 PSI)**


|Preset Name	|0 Bar (0 PSI)	|2.5 Bar (36 PSI)	|5.0 Bar (73 PSI)	|7.0 Bar (100 PSI)|
|:---|:---|:---|:---|:---|
|VDO (0–5 Bar / 0–10 Bar)	|10 Ω	|95 Ω (5b) / 52 Ω (10b)	|180 Ω (5b) / 95 Ω (10b)	|130 Ω (10b)|
|Land Rover / Smiths (PTR)	|240 Ω	|115 Ω	|45 Ω	|20 Ω|
|Chev / GM (0–80 PSI)	|0 Ω	|40 Ω	|80 Ω	|90 Ω|
|Ford & Jeep (0–80 PSI)	|73 Ω	|28 Ω	|13 Ω	|8 Ω|
