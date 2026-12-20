# Bench-Testing, Flashing & Installation Guide (`TESTING_AND_FLASHING.md`)

**Target Hardware:** Waveshare `ESP32-S3-Touch-LCD-2.8C` (or `4.0"` variant) + Custom Carrier PCB + `u-blox NEO-M8N / M10` GPS  
**Safety Rule:** Always configure the buck converter voltage (`5.00V`) and flash the display over USB **before** connecting the 12-pin carrier pigtail.

---

## Phase 1: Carrier PCB Power-Rail Smoke Test (Display Unplugged)

1. **Calibrate the `MP1584` Step-Down Buck Converter (`MOD1`):**
   * Apply **`12.5V`** from a current-limited bench power supply (`500mA` limit) to `J3.1` (`BATT+`) and `J3.3` (`CHASSIS_GND`).
   * Adjust the `MP1584` trimpot until your multimeter reads **`5.00V ± 0.05V`** between `+5V` (`J1.2`) and `SIG_GND` (`J1.1`).
   * *(If your `MP1584` breakout has an `EN` pad, verify it is pulled high so the regulator stays enabled).*
2. **Verify Isolation Moat & Deep-Sleep Load Switches (`Q1`, `Q2`):**
   * Check continuity between `CHASSIS_GND` and `SIG_GND`—they should meet **only** at the `MP1584` ground plane, nowhere across the `3.0mm` isolation moat.
   * With `J1` unplugged (`GPIO 19` pulled high via `R13`/`R14`), confirm `+5V_SW` (`J2.1`) and `+3V3_SW` (`U1.8`) measure **`0.0V`** (verifies the `AO3401A` P-MOSFETs remain off during deep sleep).

---

## Phase 2: Configuring the `u-blox NEO-M8N / M10` GPS Module

Before connecting the GPS module to `J2`, configure it via a USB-to-TTL adapter using **u-blox u-center** so it runs at `10Hz` and `115200 bps`:

1. Connect the GPS (`TX`, `RX`, `VCC 5V`, `GND`) to a USB-TTL adapter and open **u-center** at `9600 bps`.
2. Open **View -> Configuration View**:
   * **`PRT (Ports)`:** Set Target = `UART1`, Protocol Out = `NMEA + UBX`, Baudrate = **`115200`**, click **Send** (reconnect u-center at `115200 bps`).
   * **`RATE (Rates)`:** Set Measurement Period = **`100 ms` (`10 Hz`)**, click **Send**.
   * **`MSG (Messages)`:** Enable `NMEA GxRMC` and `GxVTG` on `UART1` (disable unnecessary satellite-in-view sentences such as `GxGSV` to keep serial traffic lean).
   * **`CFG (Configuration)`:** Select **Save current configuration** (`BBR` + `Flash`) and click **Send** so settings persist across power cycles.

---

## Phase 3: Flashing the Waveshare ESP32-S3-Touch-LCD-2.8C

1. **Verify Project Directory Layout:**
   ```text
   retro-car-gauge/
   ├── platformio.ini
   └── src/
       ├── lv_conf.h
       ├── config.h
       ├── sender_profiles.h
       ├── odometer_fram.h
       ├── sleep_manager.h
       ├── sensors.h
       ├── ble_service.h
       ├── ui_gauge.h
       └── main.cpp
   ```
2. **Enter Bootloader Mode (First Upload):**
   * Connect the Waveshare display to your PC via **USB Type-C** (with the 12-pin carrier pigtail **unplugged**).
   * If PlatformIO does not auto-reset on the first upload, hold the **`BOOT` (`IO0`)** button on the back of the display, tap **`RESET`**, and release `BOOT`.
3. **Compile & Flash:**
   * Run `pio run --target upload` in PlatformIO.
   * Open the Serial Monitor (`115200 bps`), confirm `[BOOT] Retro Car Gauge initialized successfully.`, and verify the **1.5-second needle sweep & bulb check** animates cleanly on the round screen.

---

## Phase 4: Full Bench Integration & 6-Point I/O Verification

1. **Unplug USB Type-C:** The Waveshare board's `FSUSB42` USB-UART switch routes `GPIO 43/44` to the external GPS header **only when the USB cable is unplugged**.
2. **Connect Carrier PCB (`J1` & `J2`):** Plug the 12-pin pigtail between the Waveshare board and `J1`, and plug the configured GPS module into `J2`.
3. **Power Up via `12V` Bench Supply:**
   * Apply `12.5V` to `J3.1` (`BATT+`) and `J3.3` (`CHASSIS_GND`), and jumper `J3.2` (`IGN+`) to `12.5V`.
   * Confirm the screen wakes immediately, executes the `1.5s` needle sweep, and displays `0 KM/H` and `0 RPM`.
4. **Connect the Flutter BLE App:**
   * Open the companion app on your phone—it should automatically connect to **`RetroGauge-S3`** and show **`CONNECTED`**.
5. **Run the 6-Point Verification Checklist:**
   * **1. Exterior & Trailer Lights (Walk-Around Latch Test):** Tap **Start Solo Walk-Around Latch Test** in the Flutter app. Touch a `12V` jumper lead sequentially to `J3.13` (`Park`), `J3.14` (`Tail`), `J3.15` (`Dim`), `J3.16` (`Bright`), `J3.17` (`Left`), `J3.18` (`Right`), `J3.19` (`Brake`), and `J3.20` (`Trailer C2`). Confirm all 8 circuits latch green (`✓`) on your phone and illuminate on the round gauge.
   * **2. Headlight Day / Night Dimming:** Touch `12V` to `J3.4` (`12V_ILL`). Confirm the dial switches from the cream Day face (`100%` brightness) to the matte-black amber Night face (`20%` brightness) after `250ms`.
   * **3. Metal Radiator Low-Coolant Alert:** Jumper `J3.9` (`COOLANT_LVL_SIG`) to `J3.10` (`SIG_GND`)—screen stays normal. Disconnect the jumper—after **`5.0 seconds`**, confirm the red **`LOW COOLANT LEVEL!`** banner appears, the onboard buzzer pulses, and the Flutter app shows the red warning banner.
   * **4. Analog Senders (`A0–A2`):** Connect a `100Ω` resistor between `J3.6` (`Coolant`), `J3.7` (`Oil`), or `J3.8` (`Fuel`) and `SIG_GND`, then toggle vehicle presets (`Land Rover`, `Chev`, `VDO`, `Custom`) in the Flutter app to verify live value updates.
   * **5. Engine RPM Counter:** Tap a `12V` lead (or signal generator square wave) to `J3.5` (`RPM_IN`) and confirm the outer RPM arc and digital tachometer respond smoothly.
   * **6. Deep Sleep & Wake:** Disconnect `J3.2` (`IGN+`) from `12V`. After **`3.0 seconds`**, confirm the screen shuts off completely and bench supply current drops below **`1 mA`**. Reconnect `J3.2` to `12V`—the gauge should wake in `< 0.5s` with your seeded odometer intact.

---

## Phase 5: Final In-Vehicle Installation Checklist

* **Cranking & Charging Voltage Sweep:** Sweep your bench power supply from **`7.5V` to `15.5V`** before installation to ensure the gauge never reboots during starter cranking dips or alternator charging peaks.
* **GPS Antenna Placement:** Mount the active ceramic patch antenna face-up under the top vinyl/plastic dashboard pad (away from metal wiper linkages) or at the base of the windshield for an unobstructed sky view.
* **Conformal Coating:** Spray a light coat of **acrylic or silicone conformal coating** over the finished carrier PCB (masking off connectors `J1`, `J2`, and `J3`) to protect against dashboard condensation and vibration.
