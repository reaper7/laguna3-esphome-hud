# Renault Laguna III (X91) 2.0 16V M4R — ESP32-S3 CAN-Bus Telemetry Cockpit

A custom, high-contrast automotive digital cockpit and CAN-Bus diagnostic console designed for the **Renault Laguna III (X91) 2.0 16V M4R** (manual 6-speed TL4 gearbox, H7 halogen headlights, Rear Park Assist UPA). Built on **ESPHome** and **LVGL 9** for the **Guition JC3248W535C** (480×320 IPS capacitive touchscreen) connected directly to the vehicle's **500 kbps CAN-HS** network via an external CAN transceiver.

---

## Key Design Principles

* **Zero Bus Overhead While Driving:** Passive CAN listening (`canbus`) decodes real-time vehicle telemetry without transmitting a single diagnostic frame while the vehicle is in motion (`vehicle_speed > 0`).
* **Smart Active Diagnostics (Standstill / Reverse Only):**
  * **OBD2 Mode `0x01` (`0x7DF` → `0x7E8`):** Polled strictly when stationary with the engine running (`vehicle_speed == 0 && engine_rpm > 300`) and while viewing the Engine page.
  * **Rear Park Assist UPA (`0x74E` → `0x76E`):** Polled (`cmd 21 02`) strictly after Reverse gear is confirmed engaged for at least `600 ms`, immediately stopping when Reverse is disengaged.
  * **ECU UDS Fault Check (`0x7E0` → `0x7E8`):** Executed once on boot and once after engine shutdown (`19 02 3B`), displaying an interactive modal dialog (`IGNORE ERR` / `CLEAN ERR`) that auto-dismisses once the engine starts (`engine_rpm > 300`).
* **Two-Stage Automotive Power Management:**
  * **Stage 1 (15 s after CAN bus silence):** Turns off display backlight and pauses LVGL rendering.
  * **Stage 2 (300 s after CAN bus silence):** Enters ESP32-S3 Deep Sleep with instant hardware wake-up on CAN bus RX activity (`GPIO18`).
* **Centralized CAN Database (`laguna_can_dbc.h`):** All CAN frame IDs, scaling factors, offsets, and bitmasks verified against `canv_v91.04` and `UPA_CAN_Sound` ECU definitions are compiled as zero-overhead `inline` C++ functions.

---

## Hardware & Wiring

* **Display Module:** Guition **JC3248W535C**
  * **MCU:** ESP32-S3 (Dual-Core 240 MHz, 16 MB Flash, 8 MB OPI PSRAM)
  * **Display:** 3.5" IPS 480×320 px, **AXS15231B** QSPI interface
  * **Touch:** Capacitive **AXS15231** I2C touch controller
* **CAN Transceiver:** External 3.3V CAN transceiver (e.g., SN65HVD230 / TJA1051T/3) wired to `GPIO17` (TX) and `GPIO18` (RX) on the vehicle's **500 kbps High-Speed CAN** bus (OBD2 pins 6 & 14).

---

### Wiring Diagram (`JC3248W535C` ↔ `CAN Transceiver` ↔ `OBD2 Port`)

```text
+--------------------------+       +-------------------------+       +-----------------------+

|   Guition JC3248W535C    |       |  3.3V CAN Transceiver   |       |  Laguna III OBD2 Port |
|        (ESP32-S3)        |       | (SN65HVD230 / TJA1051)  |       |   (500 kbps CAN-HS)   |
+--------------------------+       +-------------------------+       +-----------------------+

|                          |       |                         |       |                       |
|  3.3V  ------------------+------>| VCC (3.3V)              |       |                       |
|  GND   ------------------+------>| GND                     |<----->| Pin 4 / 5  (GND)      |
|                          |       |                         |       |                       |
|  GPIO17 (CAN TX) --------+------>| CTX / TXD          CANH |<=====>| Pin 6      (CAN-H)    |
|  GPIO18 (CAN RX) <-------+-------| CRX / RXD          CANL |<=====>| Pin 14     (CAN-L)    |
|                          |       |                         |       |                       |
|  5V / USB-C <------------+-------+-------------------------+-------| Pin 16 (+12V -> 5V*)  |
+--------------------------+       +-------------------------+       +-----------------------+
                                                                      *via 12V-to-5V DC-DC buck
```

| JC3248W535C Pin | CAN Transceiver Pin | OBD2 Connector (J1962) | Notes |
| :--- | :--- | :--- | :--- |
| **`3.3V`** | `VCC` / `3V3` | — | Use a **3.3V-compatible** transceiver (`SN65HVD230` or `TJA1051T/3` with `VIO`). |
| **`GND`** | `GND` | **Pin 4** or **Pin 5** | Common ground between display, transceiver, and vehicle chassis. |
| **`GPIO17`** | `TXD` / `CTX` | — | ESP32-S3 TWAI Transmit (`tx_pin: GPIO17`). |
| **`GPIO18`** | `RXD` / `CRX` | — | ESP32-S3 TWAI Receive (`rx_pin: GPIO18`, Deep Sleep wake-up source). |
| — | `CANH` | **Pin 6** | High-Speed CAN High (`500 kbps`). Use twisted-pair wire. |
| — | `CANL` | **Pin 14** | High-Speed CAN Low (`500 kbps`). Use twisted-pair wire. |
| **`5V` (USB-C / JST)** | — | **Pin 16** (`+12V BAT`) | Power via a step-down **12V → 5V DC-DC buck converter** (or switched ACC fuse). |

> **Termination Resistor Note:** The vehicle's CAN-HS bus is already terminated with `120 Ω` resistors inside the factory ECUs. Do **not** enable an extra `120 Ω` termination jumper on your CAN transceiver module unless bench-testing outside the car.

---

## Touch Interaction & Gestures

* **Horizontal Swipe (`Left` / `Right`, threshold `135 px`):** Cycles smoothly across the 4 primary telemetry screens:
  1. `Main Cockpit` ↔ 2. `Vehicle Dynamics` ↔ 3. `Engine & OBD2` ↔ 4. `Body & Lighting`
* **Bottom Navigation Dots:** Visual page indicator bar at the bottom of the primary views (`y: 311`).
* **Interactive Tiles & Popups:**
  * Tapping the **Fuel** card on the Main Cockpit cycles through 4 fuel/trip modes.
  * Tapping the **Speed Limit Sign** opens the **CAN Sniffer** console.
  * Engaging **Reverse Gear (`≥ 600 ms`)** automatically pops up the **Rear Park Assist Radar** overlay on the Main Cockpit and activates bumper segments on the Body view.

---

## Screen-by-Screen Reference

### 1. Main Cockpit (`main_page`)
![Main Cockpit](doc/cockpit.jpg)

Primary driving view modeled with a high-contrast dark theme and adaptive day/night brightness (`0x5EE`).

| Widget / Zone | CAN Source | Range / States | Description |
| :--- | :--- | :--- | :--- |
| **Analog + Digital Tachometer** | `0x186` | `0 – 7000 RPM` (redline `≥ 6000`) | Sweeping needle gauge + central 7-segment digital speed (`0 – 300 km/h` from `0x354`) + FreeShift indicator (`0x66A`). |
| **Gear Indicator** | `0x186`, `0x354`, `0x212`, `0x35C` | `R`, `N`, `1 – 6` | Calculated in real time from RPM/speed ratios for the 6-speed manual TL4 gearbox, plus hardware Reverse/Neutral switches. |
| **Throttle & Engine Load Bars** | `0x186` | `0 – 100%` | Vertical bar graphs (`T` = Throttle Pedal Position, `L` = Mean Effective Torque % of 195 Nm peak). |
| **Exterior Lighting Pills** | `0x5DE` | Off / Pos / Low / High / Front & Rear Fog | Tailored for **H7 halogen** headlights (Low beam icon switches to amber Position icon when High beams are active). Low beam border **pulses green every 1 s** when driving (`speed > 0`) without Low or High beams active. |
| **Status Pills** | `0x5DE`, `0x66A`, `0x35C`, `0x66F`, `0x212`, `0x653` | Active / Inactive / Warning | Doors/Tailgate open, Cruise Control / Speed Limiter state, Foot Brake, Electric Parking Brake (APB), A/C Compressor Clutch, and Seatbelt warning. |
| **Outside Temp Card** | `0x534` | `-40 °C to +85 °C` | Highlights blue (`ICE RISK`) at `≤ 3 °C`. |
| **Coolant Temp Card** | `0x5DA` | `-40 °C to +150 °C` | Status badges: `COLD` (`< 70 °C`), `OK` (`70 – 104 °C`), `HIGH` (`≥ 105 °C`). |
| **Battery Voltage Card** | `0x6F8` | `8.0 V – 18.0 V` | Alerts on `< 11.8 V` (`LOW BATT`) or overcharge (`> 15.4 V` cold / `> 15.0 V` warm). |
| **Multi-Mode Fuel Card** | `0x6FB`, `0x66A` | Tap to cycle 4 modes | **1. `FUEL`:** Tank level (`0 – 66 L`)<br>**2. `INST`:** Instant consumption (`L/100km` or `L/h` at idle via 2 s rolling window)<br>**3. `AVG`:** Trip average (`L/100km`)<br>**4. `RANGE`:** Estimated autonomy (`km`) |
| **Rear Park Assist Overlay** | `0x74E` → `0x76E` | `0 – 254 cm` (4 sensors) | Auto-popup over tachometer center when Reverse is held `≥ 600 ms`. Displays closest triangulated distance (`cm`) + 4-bar proximity columns (`ROL`, `RIL`, `RIR`, `ROR`). |
| **ECU DTC Modal Msgbox** | `0x7E0` → `0x7E8` | UDS `0x19 0x02` / `0x14` | Displays active/stored DTC codes with descriptions; offers `IGNORE ERR` and `CLEAN ERR` (engine-off safety interlock) and auto-closes upon engine start (`> 300 RPM`). |

---

### 2. Vehicle Dynamics (`dynamics_page`)
![Vehicle Dynamics](doc/dynamics.jpg)

Real-time chassis telemetry, wheel speeds, pedal inputs, and stability control intervention monitoring.

| Widget / Zone | CAN Source | Range / Units | Description |
| :--- | :--- | :--- | :--- |
| **2D G-Force Meter** | `0x12E` | `-1.0 G to +1.0 G` (Lat / Lon) | Live target dot plotting lateral cornering G and longitudinal acceleration/braking G, plus Yaw Rate (`deg/s`). |
| **Traction Control LEDs** | `0x242`, `0x666` | `ABS`, `ASR`, `ESP`, `MSR` | Live regulation indicators with a **`350 ms` visual pulse hold** so brief snow/ice interventions are clearly visible. |
| **4-Wheel Speeds** | `0x29A`, `0x29C` | `0.0 – 300.0 km/h` | Individual wheel speeds (`FL`, `FR`, `RL`, `RR`) for instant slip comparison. |
| **Steering Wheel Gauge** | `0x0C6` | `-540° to +540°` | Live steering wheel angle (`deg`) and angular rotation velocity (`deg/s`). |
| **3-Pedal Telemetry** | `0x2F8`, `0x35C`, `0x352`, `0x186` | `0 – 100%` / `0 – 127.5 bar` | **Clutch:** Hybrid potentiometer (`0x2F8`) or smooth `100 ms` animated 3-step travel (`0% / 50% / 100%`) from `min`/`max` switches (`0x35C`).<br>**Brake:** Hydraulic brake line pressure (`bar`) + brake switch LED.<br>**Throttle:** Accelerator pedal position (`%`). |

---

### 3. Engine & OBD2 Live (`engine_page`)
![Engine and OBD2](doc/engine.jpg)

Diagnostic engine view combining passive CAN torque/alternator telemetry with standstill OBD2 Mode `0x01` polling (`0x7DF` → `0x7E8`, 7 verified M4R PIDs).

| Widget / Zone | Source / PID | Normal Idle Range (M4R) | Description |
| :--- | :--- | :--- | :--- |
| **Ignition Advance Chart** | OBD2 `01 0E` | `0° to +22°` (scale `-10°..+50°`) | Scrolling waveform with subtle out-of-spec shading (`< 0°` and `> +25°`). |
| **O2 Sensor B1S1 Chart** | OBD2 `01 14` | `0.10 V – 0.85 V` oscillation | Narrowband upstream zirconia sensor voltage (`0.00 – 1.00 V`) with `0.45 V` stoichiometric reference line. |
| **Fuel Trims (`STFT` / `LTFT`)** | OBD2 `01 06`, `01 07` | `-8% to +8%` (scale `-25%..+25%`) | Symmetrical bars with out-of-spec zones beyond `±10%` (turns red if `|trim| > 10%`). |
| **Mini Sensor Tiles (`MAF`, `IAT`, `TPS`)** | OBD2 `01 10`, `01 0F`, `01 11` | `MAF`: `1.8–5.5 g/s`<br>`IAT`: `ext -6..+40 °C`<br>`TPS`: `1–6%` | Context-aware anomaly highlighting on warm idle (`coolant ≥ 70 °C`, `pedal == 0%`). |
| **Torque & Power Card** | CAN `0x186` | `0 – 195 Nm` / `HP` | Passive real-time mean effective engine torque and calculated horsepower (updates even while driving). |
| **Alternator Load Card** | CAN `0x212` | `0 – 100%` / `W` | Passive alternator duty cycle and mechanical power load in Watts (updates even while driving). |

---

### 4. Body & Lighting (`body_page`)
![Body and Lighting](doc/body.jpg)

Top-down Grandtour estate body view paired with front and rear exterior lighting schematics.

| Widget / Zone | CAN Source | States | Description |
| :--- | :--- | :--- | :--- |
| **Grandtour Top View** | `0x5DE` | Open / Closed | Individual swing-out animations for all 4 doors (`FL`, `FR`, `RL`, `RR`), tailgate bar, and blinking side mirrors. |
| **Rear Bumper Park Bars** | `0x74E` → `0x76E` | 4 color-coded segments | Appears under the rear bumper when Reverse is confirmed (`≥ 600 ms`), showing green/amber/red zones for `ROL`, `RIL`, `RIR`, `ROR`. |
| **Front Lighting View** | `0x5DE` | Off / Active | Real-time visualization of Position eyebrows, H7 Low Beams, High Beams, Front Fog lamps, and Front Turn Signals. |
| **Rear Lighting View** | `0x5DE`, `0x35C`, `0x212` | Off / Active | Real-time visualization of Tail lights, 3-lamp Brake lights (including high-mount 3rd brake light), Rear Fog, Reverse light, and Rear Turn Signals. |

---

### 5. CAN-Bus Sniffer (`sniffer_page`)
![CAN Bus Sniffer](doc/sniffer.jpg)

6-channel live CAN frame analyzer with NVS persistence and dual-color byte-change heat-mapping.

* **6 Configurable Slots:** Each slot features a dropdown populated automatically with every unique 11-bit CAN ID discovered since boot, stored in non-volatile flash (`NVS`).
* **Dual-Row Heat-Map Grid (`2 × 8` bytes):** Top row displays current hex bytes (green highlight on change); bottom row displays previous hex bytes (red decay heat-map).
* **Controls:** Per-slot `CLR` buttons, `< COCKPIT` return button, `CLR DIFF` (resets heat-map history), `RST IDS` (with modal confirmation dialog), and `DEV` console shortcut.

---

### 6. Developer & Engineering Console (`dev_page`)
![Developer Console](doc/dev.jpg)

On-device diagnostic and validation suite with an on-demand **Wi-Fi SoftAP (`Laguna-Cockpit-Dev`)** and thread-safe **HTTP BMP Screenshot Server (`http://192.168.4`)**.

* **`DEV [1/6]` ECU M4R PID Scan:** Queries supported OBD2 PID bitmasks (`01 00` & `01 20`) and saves results to NVS.
* **`DEV [2/6]` Pedals & Switches:** Live verification of Brake (`0x35C`), Clutch (`0x35C`), Reverse (`0x212`), and High Beam (`0x5DE`).
* **`DEV [3/6]` Fuel & Alt Raw CAN:** Raw hex monitor for fuel pulse counter (`0x66A`), alternator load (`0x212`), and battery voltage (`0x6F8`).
* **`DEV [4/6]` Display Sleep Test:** Tests Stage 1 backlight and LVGL sleep/wake cycle (`4 s`).
* **`DEV [5/6]` Active CAN IDs:** Scrollable live table of all active CAN IDs detected on the bus since boot (with clear/rescan support).
* **`DEV [6/6]` UPA Rear Radar:** Live diagnostic test of the Rear Park Assist module (`0x74E` → `0x76E`, `cmd 21 02`).

---

## Project File Structure

    ├── laguna-jc3248w535.yaml                 # Main ESPHome config (ESP32-S3, AXS15231B QSPI, TWAI CAN, fonts, Wi-Fi)
    ├── laguna-jc3248w535_build.bat            # Portable Windows CLI build & flash helper script
    ├── fonts/                                 # Local TTF/OTF fonts (DSEG7Classic-Bold, materialdesignicons-webfont)
    └── laguna-jc3248w535/
        ├── laguna_can_dbc.h                   # Centralized CAN IDs & inline decoders (canv_v91.04 & UPA)
        ├── can_analyzer.h                     # Sniffer CAN database & LVGL heat-map renderer
        ├── screenshot_bmp.h                   # Thread-safe HTTP BMP screenshot server (port 8080)
        └── packages/
            ├── nav_manager.yaml               # Swipe gestures, bottom page dots, RST IDS modal
            ├── power_manager.yaml             # 2-stage sleep manager (15s backlight off, 300s Deep Sleep)
            ├── cockpit_ui.yaml                # Main Cockpit layout, Rear Park Radar overlay, DTC modal
            ├── cockpit_logic.yaml             # Main Cockpit CAN decoders, 2s rolling INST fuel, H7 lights, UPA poller
            ├── cockpit_sensors.yaml           # Global telemetry state, TL4 gear calculation, UDS 0x19/0x14 scripts
            ├── dynamics_ui.yaml               # Vehicle Dynamics layout (G-force, wheels, steering, 3 pedals)
            ├── dynamics_logic.yaml            # 20 Hz dynamics updater, 350ms TC hold, hybrid clutch logic
            ├── engine_ui.yaml                 # Engine & OBD2 layout with out-of-spec chart zones
            ├── engine_logic.yaml              # Standstill-only OBD2 poller (7 PIDs) & warm-idle anomaly alerts
            ├── body_ui.yaml                   # Grandtour body & front/rear lighting schematics + UPA bars
            ├── body_logic.yaml                # Real-time door/tailgate & exterior lighting state updater
            ├── sniffer_ui.yaml                # 6-slot CAN Sniffer UI
            ├── sniffer_logic.yaml             # NVS slot persistence & background CAN ID discovery
            ├── dev_ui.yaml                    # Developer Console UI
            └── dev_logic.yaml                 # 6 hardware/CAN validation tests & Wi-Fi/BMP server toggle

---

## Building & Flashing

You can compile and flash this project using either the **ESPHome Device Builder** GUI, the included portable Windows CLI helper script, or standard **ESPHome CLI**.

### Option 1: Portable Windows CLI Script (`laguna-jc3248w535_build.bat`)
Place the repository files in your working directory (e.g., `C:\Users\<user>\esphome\`) and run **`laguna-jc3248w535_build.bat`**. The script automatically detects your local ESPHome / ESPHome Device Builder Python environment and presents an interactive menu:
* **`[1] COMPILE ONLY`:** Builds the firmware binary (`.esphome/build/laguna-jc3248w535/.pioenvs/laguna-jc3248w535/firmware.bin`) without requiring the ESP32-S3 board to be connected.
* **`[2] COMPILE & FLASH`:** Compiles the project, auto-detects the USB COM port of the **JC3248W535C**, flashes the firmware, and opens live serial logs.
* **`[3] CLEAN BUILD FILES`:** Clears the `.esphome` build cache (useful after changing `sdkconfig_options` or C++ header files).

### Option 2: ESPHome Device Builder (Desktop / Home Assistant)
1. Copy `laguna-jc3248w535.yaml`, the `fonts/` folder, and the `laguna-jc3248w535/` folder into your ESPHome configuration directory.
2. Open **ESPHome Device Builder**, locate **Laguna JC3248W535**, and click **Install** → **Plug into this computer** (first flash via USB-C) or **Manual download** (Modern format `.bin` for flashing via [ESPHome Web](https://esphome.io)).

### Option 3: Standard Command Line (Linux / macOS / Windows)
```bash
# Compile only
esphome compile laguna-jc3248w535.yaml

# Compile, flash via USB, and monitor logs
esphome run laguna-jc3248w535.yaml
```

---

## License & Disclaimer

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for details.

> **Disclaimer:** This software and hardware configuration is intended for educational and personal diagnostic purposes only. Use at your own risk. Connecting custom hardware to a vehicle's OBD2 / CAN-Bus network may interfere with vehicle systems if wired or configured improperly. The author assumes no responsibility or liability for any vehicle damage, malfunction, or safety issues arising from the use of this project. Always comply with local road safety regulations and never interact with the touchscreen while driving.

**Fonts:** `DSEG7Classic-Bold.ttf` by Keshikan (SIL OFL 1.1) and `materialdesignicons-webfont.ttf` by Pictogrammers (Apache 2.0 / SIL OFL 1.1).
