# KiCad Schematic & PCB Layout Checklist:


## 1. KiCad Schematic Capture Checklist

• Partition into 4 Clear Hierarchical/Functional Sheets or Zones:
	1. Automotive Power & Load Switches (BATT+, IGN+, MP1584, AO3401A): Place the 1N5822 reverse diode and 1.5KE18CA TVS diode immediately after the rear connector pins, before any trace branches off.
	2. High-Voltage & 12V Optocoupler Bank (4N35 × 3, LTV-847 × 2): Keep automotive chassis ground (CHASSIS_GND / 12V_GND) completely separate from logic ground (SIG_GND) across the optocoupler LED/transistor barrier.
	3. 16-Bit Analog Front-End (ADS1115 @ 0x48):
		• Verify ADDR is tied hard to SIG_GND (0x48).
		• Place a 1µF X7R ceramic capacitor and a 3.3V Zener clamp diode (or BAT54S Schottky clamping pair to 3.3V/GND) on A0, A1, A2, and A3 so an accidental 12V short on a sender wire cannot destroy the ADS1115.
	4. I2C Expanders & FRAM (PCF8574 @ 0x21, PCF8574 @ 0x22, MB85RC256V @ 0x50):
		• Double-check address pins in schematic:
			• PCF8574 #1: A0 = 3V3, A1 = GND, A2 = GND (0x21).
			• PCF8574 #2: A0 = GND, A1 = 3V3, A2 = GND (0x22).
			• MB85RC256V: A0 = GND, A1 = GND, A2 = GND, WP = GND (0x50).
		• Place 100nF decoupling capacitors within 2mm of every IC's VCC/VDD pin.
• Mechanical & Connector Footprints:
	• Assign exact 3D-verified footprints for the 12-pin 1.25mm pitch JST/Molex header (mating to the Waveshare display) and the 20/24-pin rear automotive connector (Molex Micro-Fit 3.0 or Deutsch DTM/DRC right-angle header).
	• Include 4 × M2.5 or M3 mounting holes aligned with the Waveshare display's rear brass standoffs.

## 2. PCB Layout & Routing Rules


A. Physical Isolation Moat (Crucial for Ignition Noise Immunity)

• Left/Edge Zone ("Dirty 12V Automotive Side"): Rear connector, 1.5KE18CA TVS, 100µH inductor, MP1584 buck module, and the input pins (Pins 1–2 / 1–8) of all 4N35 and LTV-847 optocouplers.
• Right/Center Zone ("Clean 3.3V/5V Logic Side"): Optocoupler output pins, ADS1115, PCF8574 #1 & #2, MB85RC256V FRAM, GPS UART header, and Waveshare 12-pin header.
• Creepage Gap: Maintain at least 3.0mm of bare FR4 fiberglass (no copper pours or traces crossing underneath) between the dirty 12V input side and clean 3.3V logic side, bridging only through the optocouplers and the MP1584 ground reference.

B. Trace Widths & Copper Pours (KiCad Design Rules)

• Main Power Traces (BATT+, 5V_MAIN, 5V_SW, GND): Minimum 0.8mm – 1.2mm (32–47 mil) trace width (handles 2A with minimal voltage drop).
• RPM Coil Input Trace (COIL_MINUS): Minimum 0.5mm (20 mil) with 1.0mm clearance from adjacent traces to prevent 300V flyback arc-over; keep the 15kΩ 1W resistor right next to the connector pin so high voltage travels the shortest possible distance.
• Signal & I2C Traces (SDA, SCL, UART, ADC): 0.25mm (10 mil) trace width. Route SDA and SCL side-by-side away from the MP1584 switching inductor and 100µH EMI choke.
• Ground Plane (B.Cu Bottom Layer): Flood the entire clean logic side of the bottom layer with a solid SIG_GND copper pour stitched to top ground pads with multiple 0.3mm via holes. Keep the ADS1115 analog ground area quiet by not routing switching buck traces underneath it.

## 3. Automotive Vibration & Manufacturing Specs (JLCPCB / PCBWay)

When exporting your Gerber + Drill + CPL/BOM files from KiCad:
• Board Thickness: 1.6mm standard FR4, 2-Layer, 1 oz (or 2 oz) copper.
• Surface Finish: ENIG (Electroless Nickel Immersion Gold)—resists oxidation in humid/coastal automotive interiors (like KZN) far better than HASL.
• Silkscreen Labels: Print clear pin labels (BATT+, IGN+, COIL-, ILL+, PARK, TAIL, DIM, HI, L, R, BRK, TRL_C2, H2O_SIG, H2O_GND) directly next to the rear connector and test pads so troubleshooting in the car requires zero paper diagrams.
• Conformal Coating: After soldering and bench-testing, spray the finished PCB with acrylic or silicone conformal coating (masking off connectors) to protect against dashboard condensation and vibration.

## 4. Pre-Order KiCad DRC (Design Rule Check)

Before generating Gerbers, verify all 5 items in KiCad's Inspect → Design Rules Checker:
1. Zero unconnected nets (Unconnected Items = 0).
2. 3.3V and 5.0V rails are not shorted together (PWR_FLAG placed on BATT+, 5V, 3V3, and SIG_GND).
3. GPIO 19 (PERIPH_PWR_EN) pulls the AO3401A P-MOSFET gates LOW to turn ON and has 10kΩ pull-up resistors to 5V / 3.3V so peripherals stay OFF while the ESP32 is in deep sleep.
4. PCF8574 #1 is set to 0x21 and PCF8574 #2 is set to 0x22 (nothing on 0x20).
5. All 1W and 0.5W input resistors (15kΩ, 4.7kΩ, 2.2kΩ) have adequate courtyard spacing (>= 1.5mm) for heat dissipation.
