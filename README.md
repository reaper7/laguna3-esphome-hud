# Renault Laguna III (X91) 2.0 16V M4R — ESP32-S3 CAN-Bus Telemetry Cockpit

🌐 **Language:** **English** | [🇵🇱 Polski (README_PL.md)](README_PL.md)

A custom, high-contrast automotive digital cockpit and CAN-Bus diagnostic console designed for the **Renault Laguna III (X91) 2.0 16V M4R** (manual 6-speed TL4 gearbox, H7 halogen headlights, Rear Park Assist UPA). Built on **ESPHome** and **LVGL 9** for the **Guition JC3248W535C** (480×320 IPS capacitive touchscreen) connected directly to the vehicle's **500 kbps CAN-HS** network via an external CAN transceiver.

---

## Key Design Principles

* **Zero Bus Overhead While Driving:** Passive CAN listening (`canbus`) decodes real-time vehicle telemetry without transmitting a single diagnostic frame while the vehicle is in motion (`vehicle_speed > 0`).
* **Smart Active Diagnostics (Standstill / Reverse Only):**
  * **OBD2 Mode `0x01` (`0x7DF` → `0x7E8`):** Polled strictly when stationary with the engine running (`vehicle_speed == 0 && engine_rpm > 300`) and while viewing the Engine page.
  * **Rear Park Assist UPA (`0x74E` → `0x76E`):** Opens a diagnostic session (`02 10 C0` with periodic keep-alive) and polls (`02 21 02`) strictly after Reverse gear is confirmed engaged for at least `1000 ms` (`5 × 200 ms`). Filters out distant echoes beyond real sensor detection limits (`150 cm` inner, `80 cm` outer corners).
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
|  3.3V  ------------------+------>| VCC (3.3V)              |       |                       |
|  GND   ------------------+------>| GND                     |<----->| Pin 4 / 5  (GND)      |
|  GPIO17 (CAN TX) --------+------>| CTX / TXD          CANH |<=====>| Pin 6      (CAN-H)    |
|  GPIO18 (CAN RX) <-------+-------| CRX / RXD          CANL |<=====>| Pin 14     (CAN-L)    |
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
  * **Long-pressing** the central **Speed Dial** (`center_speed_dial`) on the Main Cockpit opens the **CAN Sniffer** console.
  * Engaging **Reverse Gear (`≥ 1000 ms`)** automatically pops up the **Rear Park Assist Radar** overlay on the Main Cockpit and activates bumper segments on the Body view.

---

## Screen-by-Screen Reference

### 1. Main Cockpit (`main_page`)

![Main Cockpit](doc/cockpit.jpg) ![Rear Park Assist Overlay](doc/park_radar.jpg)

Primary driving view modeled with a high-contrast dark theme and adaptive day/night brightness (`0x5EE`).

| Widget / Zone | CAN Source | Range / States | Description |
| :--- | :--- | :--- | :--- |
| **Analog + Digital Tachometer** | `0x186` | `0 – 7000 RPM` (redline `≥ 6000`) | Sweeping needle gauge + central 7-segment digital speed (`0 – 300 km/h` from `0x354`) + FreeShift indicator (`0x66A`). |
| **Speed Limit Sign (`speed_limit_sign`)** | `0x354` (derived) | `50` (`50–59 km/h`), `90` (`90–99 km/h`), hidden | Circular `34×34 px` sign (`border_width: 4`, `font_sign` 16 px, `hidden: true` by default) centered under `rpm_meter` and bottom-aligned with the bottom icon row. Automatically shown in `50–59 km/h` and `90–99 km/h` bands. |
| **Gear Indicator** | `0x186`, `0x354`, `0x212`, `0x35C` | `R`, `N`, `1 – 6` | Calculated in real time from RPM/speed ratios for the 6-speed manual TL4 gearbox, plus hardware Reverse/Neutral switches. |
| **Throttle & Engine Load Arcs** | `0x186` | `0 – 100%` | Outer `8 px` LVGL arcs hugging `rpm_meter` (symmetric angles `139–221°` and `319–41°`; `T` = Throttle Pedal Position, `L` = Mean Effective Torque % of 195 Nm peak). |
| **Exterior Lighting Pills** | `0x5DE` | Off / Pos / Low / High / Front & Rear Fog | Tailored for **H7 halogen** headlights (Low beam icon switches to amber Position icon when High beams are active). Low beam border **pulses green every 1 s** when driving (`speed > 0`) without Low or High beams active. |
| **Status Pills** | `0x5DE`, `0x66A`, `0x35C`, `0x66F`, `0x212`, `0x653` | Active / Inactive / Warning | Doors/Tailgate open, Cruise Control / Speed Limiter state, Foot Brake, Electric Parking Brake (APB), A/C Compressor Clutch, and Seatbelt warning. |
| **Outside Temp Card** | `0x534` | `-40 °C to +85 °C` | Highlights blue (`ICE RISK`) at `≤ 3 °C`. |
| **Coolant Temp Card** | `0x5DA` | `-40 °C to +150 °C` | Status badges: `COLD` (`< 70 °C`), `OK` (`70 – 104 °C`), `HIGH` (`≥ 105 °C`). |
| **Battery Voltage Card** | `0x6F8` | `8.0 V – 18.0 V` | Alerts on `< 11.8 V` (`LOW BATT`) or overcharge (`> 15.4 V` cold / `> 15.0 V` warm). |
| **Multi-Mode Fuel Card** | `0x6FB`, `0x66A` | Tap to cycle 4 modes | **1. `FUEL`:** Tank level (`0 – 66 L`)<br>**2. `INST`:** Instant consumption (`L/100km` or `L/h` at idle via 2 s rolling window)<br>**3. `AVG`:** Trip average (`L/100km`)<br>**4. `RANGE`:** Estimated autonomy (`km`) |
| **Rear Park Assist Overlay** | `0x74E` → `0x76E` | `0 – 150 cm` (inner)<br>`0 – 80 cm` (outer) | Smart auto-popup over tachometer center when Reverse is held `≥ 1000 ms` **and** an obstacle enters the real detection zone (`≤ 150 cm` inner / `≤ 80 cm` outer); auto-hides when clear. Displays closest distance (`cm`) + 4-bar proximity columns (`ROL`, `RIL`, `RIR`, `ROR`). |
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
| **Fuel Trims (`STFT` / `LTFT`)** | OBD2 `01 06`, `01 07` | `-8% to +8%` (scale `-25%..+25%`) | Symmetrical bars with out-of-spec zones beyond `±10%` (turns red if \` |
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
| **Rear Bumper Park Bars** | `0x74E` → `0x76E` | 4 color-coded segments | Appears under the rear bumper when Reverse is confirmed (`≥ 1000 ms`), showing green/amber/red zones for `ROL`, `RIL`, `RIR`, `ROR`. |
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

On-device diagnostic and validation suite with an on-demand **Wi-Fi SoftAP (`Laguna-Cockpit-Dev`)** and mutex-protected **HTTP BMP Screenshot Server** (`192.168.4.1:8080/screenshot.bmp`, returning `503 Service Unavailable` when a capture is already in progress). Flash/NVS writes are guarded with `flash_write_interval: 60min`, change-checked PID mask updates, and intentional `restore_value: true` persistence for `dtc_pending_nvs`.

* **`DEV [1/6]` ECU M4R PID Scan:** Queries supported OBD2 PID bitmasks (`01 00` & `01 20`) and saves results to NVS.
* **`DEV [2/6]` Pedals & Switches:** Live verification of Brake (`0x35C`), Clutch (`0x35C`), Reverse (`0x212`), and High Beam (`0x5DE`).
* **`DEV [3/6]` Fuel & Alt Raw CAN:** Raw hex monitor for fuel pulse counter (`0x66A`), alternator load (`0x212`), and battery voltage (`0x6F8`).
* **`DEV [4/6]` Display Sleep Test:** Tests Stage 1 backlight and LVGL sleep/wake cycle (`4 s`).
* **`DEV [5/6]` Active CAN IDs:** Scrollable live table of all active CAN IDs detected on the bus since boot (with clear/rescan support).
* **`DEV [6/6]` UPA Rear Radar:** Live diagnostic test of the Rear Park Assist module (`0x74E` → `0x76E`, `cmd 21 02`).

---

## CAN-HS Frame & Signal Reference

Complete specification of all **500 kbps CAN-HS** (11-bit standard identifier, Big-Endian / Motorola byte order) frames and diagnostic addresses implemented in `laguna_can_dbc.h`.

* **Verified Sources:** `canv_v91.04.json` (Renault X91 CAN-HS database) & `UPA_CAN_Sound_V1.1 / V1.5` (Rear Park Assist ECU).
* **Byte Indexing:** `B0..B7` denotes 0-based byte indices within the 8-byte CAN payload (`x[0]..x[7]`).

### 1. Passive Broadcast CAN Frames (Read-Only Telemetry)

| CAN ID (Hex) | Frame Name (`canv_v91.04`) | Source ECU | Byte / Bit Location | Formula / Bitmask | Unit / States | Used On Screen(s) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **`0x0C6`** | `SWA_CANHS_RNr_01` | Steering Angle Sensor (SWA) | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `(raw * 0.1) - 3276.7`<br>`(raw * 0.1) - 3276.7` | `deg` (Steering Angle)<br>`deg/s` (Rotation Speed) | `dynamics_page` |
| **`0x12E`** | `BRAKE_CANHS_RNr_04` | ABS / ESP | `B0` (8-bit)<br>`B1..B2` (16-bit)<br>`B3..B4[7:4]` (12-bit) | `((B0 * 0.05) - 10.0) / 9.80665`<br>`((raw * 0.004) - 131.068) / 9.80665`<br>`(raw * 0.1) - 204.7` | `G` (Longitudinal Accel)<br>`G` (Lateral Accel)<br>`deg/s` (Yaw Rate) | `dynamics_page` |
| **`0x186`** | `TORQUE_ECM_CANHS_RNr_01` | Engine ECU (ECM) | `B0..B1` (16-bit)<br>`B2..B3[7:4]` (12-bit)<br>`B5..B6[7:6]` (10-bit) | `raw * 0.125`<br>`(raw * 0.5) - 400.0`<br>`raw * 0.125` (clamped `0..100`) | `RPM` (Engine Speed)<br>`Nm` (Mean Eff. Torque)<br>`%` (Throttle Pedal) | `main_page`, `dynamics_page`, `engine_page` |
| **`0x212`** | `USM_CANHS_RNr_01` | Engine Bay Fusebox (USM) | `B0` (8-bit)<br>`B1[5:4]` (2-bit)<br>`B1[3:2]` (2-bit)<br>`B2[2]` (1-bit)<br>`B4` (8-bit) | `B0 * 0.390625`<br>`((B1 >> 4) & 0x03) == 2`<br>`((B1 >> 2) & 0x03) == 2`<br>`(B2 & 0x04) != 0`<br>`B4 * 40.0` | `%` (Alternator Load)<br>`bool` (Reverse Gear)<br>`bool` (Neutral Switch)<br>`bool` (A/C Clutch)<br>`W` (Alternator Power) | `main_page`, `engine_page`, `body_page`, `dev_page` |
| **`0x242`** | `BRAKE_CANHS_RNr_01` | ABS / ESP | `B0[7]` (1-bit)<br>`B0[5]` (1-bit)<br>`B0[2]` (1-bit)<br>`B0[0]` (1-bit) | `(B0 & 0x80) != 0`<br>`(B0 & 0x20) != 0`<br>`(B0 & 0x04) != 0`<br>`(B0 & 0x01) != 0` | `bool` (ABS active)<br>`bool` (ASR active)<br>`bool` (AYC/ESP active)<br>`bool` (MSR active) | `dynamics_page` |
| **`0x29A`** | `BRAKE_CANHS_RNr_02` | ABS / ESP | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `raw * 0.0417`<br>`raw * 0.0417` | `km/h` (Front-Right Wheel)<br>`km/h` (Front-Left Wheel) | `dynamics_page` |
| **`0x29C`** | `BRAKE_CANHS_RNr_03` | ABS / ESP | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `raw * 0.0417`<br>`raw * 0.0417` | `km/h` (Rear-Left Wheel)<br>`km/h` (Rear-Right Wheel) | `dynamics_page` |
| **`0x2F8`** | `APB_CANHS_R_02` | Electric Parking Brake | `B3` (8-bit) | `(B3 * 100.0) / 253.0` (`≥ 0xFE` = SNA) | `%` (Fine Clutch Travel) | `dynamics_page` |
| **`0x352`** | `BRAKE_CANHS_R_02` | ABS / ESP | `B3` (8-bit) | `B3 * 0.5` | `bar` (Brake Line Pressure) | `dynamics_page` |
| **`0x354`** | `Brake_GeneralData` | ABS / ESP | `B0..B1` (16-bit) | `raw * 0.01` | `km/h` (Vehicle Speed) | `main_page` (global) |
| **`0x35C`** | `BCM_CANHS_RNr_01` | Body Control Module (BCM) | `B5[7:5]` (3-bit)<br>`B5[4:3]` (2-bit)<br>`B5[2:1]` (2-bit) | `st == 2 \|\| st == 4`<br>`((B5 >> 3) & 0x03) == 2`<br>`((B5 >> 1) & 0x03) == 2` | `bool` (Brake Switch)<br>`bool` (Clutch Max Travel)<br>`bool` (Clutch Min Travel) | `main_page`, `dynamics_page`, `body_page`, `dev_page` |
| **`0x534`** | `DDCM_CANLSFT_R_01` | Driver Door Module | `B4` (8-bit) | `B4 - 40` | `°C` (Outside Ambient Temp) | `main_page`, `engine_page` |
| **`0x5DA`** | `ECM_CANHS_RNr_02` | Engine ECU (ECM) | `B0` (8-bit) | `B0 - 40` | `°C` (Engine Coolant Temp) | `main_page`, `engine_page` |
| **`0x5DE`** | `MMI_BCM_CANHS_R_01` | Body Control Module (BCM) | `B0[7:5]` (3-bit)<br>`B0[4]` / `B0[3]`<br>`B0[2]` / `B0[1]` / `B0[0]`<br>`B1[4:3]` / `B1[6:5]`<br>`B2[1:0]` / `B2[3:2]`<br>`B7[3:2]` | `1=L, 2=R, 3=Hazard`<br>`0x10` RearFog / `0x08` FrontFog<br>`0x04` Pos / `0x02` Low / `0x01` High<br>Doors `FL` / `FR` open<br>Doors `RL` / `RR` open<br>Tailgate / Boot open | Exterior Lighting, Turn Signals, Doors & Tailgate Status | `main_page`, `body_page`, `dev_page` |
| **`0x5EE`** | `BCM_CANHS_RNr_02` | Body Control Module (BCM) | `B5[7]` (1-bit) | `(B5 & 0x80) != 0` | `bool` (`0`=Day, `1`=Night) | Global backlight |
| **`0x653`** | `AIRBAG_CANHS_R_01` | Airbag / SRS ECU | `B1[7:6]` / `B1[5:4]` | `drv == 1..2 \|\| pas == 1..2` | `bool` (Seatbelt Reminder) | `main_page` |
| **`0x666`** | `MMI_BRAKE_CANHS_RNr_01` | ABS / ESP | `B0[7]` (1-bit) | `(B0 & 0x80) != 0` | `bool` (ESP Slip Lamp Req) | `dynamics_page` |
| **`0x66A`** | `MMI_ECM_CANHS_RNr_01` | Engine ECU (ECM) | `B0[2:0]` (3-bit)<br>`B3` (8-bit)<br>`B5[7:6]` (2-bit) | `1..2`=Limiter, `4..5`=Cruise<br>`delta * 80 mm³` (`0.00008 L/pulse`)<br>`1`=UpShift, `2`=DownShift | Cruise/Limiter State<br>`L/100km` / `L/h` (2s rolling)<br>FreeShift Gear Prompt | `main_page`, `dev_page` |
| **`0x66F`** | `MMI_APB_CANHS_R_01` | Electric Parking Brake | `B0[5:4]` (2-bit) | `st == 1 \|\| st == 3` | `bool` (Parking Brake On) | `main_page` |
| **`0x6F8`** | `USM_CANHS_RNr_02` | Engine Bay Fusebox (USM) | `B2` (8-bit) | `B2 * 0.0625` | `V` (Battery Voltage) | `main_page`, `dev_page` |
| **`0x6FB`** | `CLUSTER_CANHS_R_01` | Instrument Cluster | `B0[2]` (1-bit)<br>`B1[1:0]..B2` (10-bit)<br>`B3[7:1]` (7-bit)<br>`B5` (8-bit) | `(B0 & 0x04) != 0`<br>`(((B1 & 0x03) << 8) \| B2)`<br>`(B3 >> 1) & 0x7F`<br>`B5 * 0.2` | `bool` (Low Fuel Flag)<br>`km` (Fuel Autonomy Range)<br>`L` (Fuel Level `0..66 L`)<br>`L/100km` (Trip Average) | `main_page` |

### 2. Active Diagnostic CAN Addresses (OBD2 / UDS / ISO-TP)

| Request ID | Response ID | Target ECU | Protocol / Payload | Trigger Condition | Decoded Parameters |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`0x7DF`** | **`0x7E8`** | Engine ECU (Broadcast OBD2) | `02 01 <PID>`<br>(`0E`, `14`, `06`, `07`, `10`, `0F`, `11`) | `active_page == 2` AND `vehicle_speed == 0` AND `engine_rpm > 300` | Ignition Advance (`°`), O2 B1S1 (`V`), STFT (`%`), LTFT (`%`), MAF (`g/s`), IAT (`°C`), TPS (`%`) |
| **`0x7DF`** | **`0x7E8`** | Engine ECU (PID Discovery) | `02 01 00` & `02 01 20` | Manual trigger in `DEV [1/6]` | 32-bit supported OBD2 PID bitmasks (saved to NVS) |
| **`0x7E0`** | **`0x7E8`** | Engine ECU (Physical UDS) | `03 19 02 3B` (Read DTC)<br>`04 14 FF FF FF` (Clear DTC) | Once at boot & once after engine shutdown (`vehicle_speed == 0`) | Active / Pending / Stored DTC fault codes & descriptions |
| **`0x74E`** | **`0x76E`** | Rear Park Assist (`UPA`) | `02 21 02` + ISO-TP Flow Control `30 00 00` | `gear_reverse == true` held for `≥ 1000 ms` (`active_page == 0` or `3`) | `ROL`, `RIL`, `RIR`, `ROR` sensor distances (`cm`) + ECU-triangulated closest distance (`cm`) |

---

## Project File Structure

```text
    ├── laguna-jc3248w535.yaml                 # Main ESPHome config (ESP32-S3, AXS15231B QSPI, TWAI CAN, fonts, Wi-Fi)
    ├── laguna-jc3248w535_build.bat            # Portable Windows CLI build & flash helper script
    ├── fonts/                                 # Local TTF/OTF fonts (DSEG7Classic-Bold, materialdesignicons-webfont)
    └── laguna-jc3248w535/
        ├── default_settings.h                   # Shared UI geometry, brightness limits, and unit text color
        ├── laguna_can_dbc.h                   # Centralized CAN IDs & inline decoders (canv_v91.04 & UPA)
        ├── can_analyzer.h                     # Sniffer CAN database & LVGL heat-map renderer
        ├── screenshot_bmp.h                   # Mutex-protected HTTP BMP screenshot server (port 8080)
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
```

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