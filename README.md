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
  * **Long-pressing** the central **Speed Dial** (`center_speed_dial`) on the Main Cockpit opens the **CAN Sniffer** console.
  * Engaging **Reverse Gear (`≥ 1000 ms`)** automatically pops up the **Rear Park Assist Radar** overlay on the Main Cockpit and activates bumper segments on the Body view.

---

## Screen-by-Screen Reference

### 1. Main Cockpit (`main_page`)
![Main Cockpit](doc/cockpit.jpg)
![Rear Park Assist Overlay](doc/park_radar.jpg)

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

    ├── laguna-jc3248w535.yaml                 # Main ESPHome config (ESP32-S3, AXS15231B QSPI, TWAI CAN, fonts, Wi-Fi)
    ├── laguna-jc3248w535_build.bat            # Portable Windows CLI build & flash helper script
    ├── fonts/                                 # Local TTF/OTF fonts (DSEG7Classic-Bold, materialdesignicons-webfont)
Dostosuj
Aktywność
Marek D
Plus
Rozmowa z Gemini

meter o 2PX do góry natomiast label t i bar t o 2PX w dół bliżej L

W default_settings.h wystarczą dwie zmiany: przesunięcie METER_Y z 7 na 5 (o 2 px w górę) oraz TL_BAR_T_Y z BOTTOM_ROW_Y + 4 na BOTTOM_ROW_Y + 6 (o 2 px w dół, bliżej L).
C++

  constexpr int METER_Y            = 5;     // było 7 -> dół tarczy na 267 (5 + 262)

  constexpr int TL_BAR_H           = 15;
  constexpr int TL_BAR_T_Y         = BOTTOM_ROW_Y + 6;  // 272..287 (było +4 / 270..285)
  constexpr int TL_BAR_L_Y         = BOTTOM_ROW_Y + 25; // 291..306 (4px przerwy od T)

Co to daje w pionie

    Dół rpm_meter: 5 + 262 = 267

    Przerwa nad paskiem T: 5 px (267 .. 272)

    Górny wiersz T (15 px): 272 .. 287

    Przerwa między T a L: 4 px (287 .. 291)

    Dolny wiersz L (15 px): 291 .. 306 (równo z dołem ikon)

W packages/cockpit_ui.yaml nie musisz nic zmieniać — zarówno rpm_meter, jak i nakładki oraz etykieta/pasek T pobiorą nowe współrzędne automatycznie po kompilacji.

jutro zamienimy kolejność ikon, dtc pójdzie na sam koniec dolnego rzędu, przed nim będzie słońce/księżyc zabrany z pierwszego rzędu, na  miejsce słońca /księżyca wejdzie cruise control. później zostaje na swoim miejscu clutch a na miejsce dtc wchodzi doors

Rozkład na jutro jest spójny — zamieniacie wyłącznie pozycje x/y samych kontenerów pill_*, więc ich id (i wszystkie powiązania w cockpit_logic.yaml) zostają bez zmian.
Nowe przypisanie slotów

    Lewa kolumna, dół (LEFT_MARGIN, pill_row_y(5)): pill_cruise (zamiast pill_light_mode)

    Dolny rząd, start (CLUTCH_PILL_X / 52): bez zmian — pill_ac_clutch

    Dolny rząd, po sprzęgle (DTC_PILL_X / 100): pill_doors (zamiast pill_dtc_pending_badge)

    Środek dolnego rzędu: piętrowe poziome bary T i L (bez zmian)

    Dolny rząd, przed końcem (DOORS_PILL_X / 268): pill_light_mode (zamiast pill_doors)

    Dolny rząd, sam koniec (CRUISE_PILL_X / 316): pill_dtc_pending_badge (zamiast pill_cruise)

1. Porządek w default_settings.h

Warto zaktualizować nazwy/komentarze stałych dla dolnego rzędu (bez duplikowania definicji), żeby za kilka dni nie myliło, co stoi pod jakim X:
C++

  constexpr int CLUTCH_PILL_X      = 52;
  constexpr int DOORS_PILL_X       = 100; // było DTC_PILL_X
  constexpr int LIGHT_MODE_PILL_X  = 268; // było DOORS_PILL_X
  constexpr int DTC_PILL_X         = 316; // było CRUISE_PILL_X

2. Zmiany w packages/cockpit_ui.yaml

    pill_cruise: x: !lambda 'return hud_defaults::LEFT_MARGIN;', y: !lambda 'return hud_defaults::pill_row_y(5);'

    pill_doors: x: !lambda 'return hud_defaults::DOORS_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

    pill_light_mode: x: !lambda 'return hud_defaults::LIGHT_MODE_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

    pill_dtc_pending_badge: x: !lambda 'return hud_defaults::DTC_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

Na co zwrócić uwagę przy wgraniu

    pill_light_mode na dole: ma font_tile_icons (\U000F05A8), a pill_cruise u góry ma font_car_icons (\U000F0D60) — przy przenoszeniu pilnuj, żeby nie zgubić ich własnych text_font ani kolorów domyślnych (0x8B949E vs 0x484F58).

    Odległość do fuel_card: pill_dtc_pending_badge na 316 (przy szerokości 40 kończy się na 356), więc odstęp do fuel_card (364) zostaje taki sam jak wcześniej.

przypomnij mi jutro że mamy wprowadzić te zmiany, oraz na kafelkach wyrównać wartości bo są po staremu wyrównane prawdopodobnie do lewej z powodu tego że jednostki miary miały większą czcionkę, teraz wartości można wyśrodkować lub przemyśleć inne ułożenie bo niepotrzebnie i nieestetycznie cisną się po lewwych stronach kafelków

Ustawiłem przypomnienie w Google Tasks na jutro (24 grudnia 2026 o 10:00) — „JC3248W535: zamiana ikon w dolnym rzędzie i wyrównanie wartości na kafelkach”.

W opisie zadania zapisałem oba tematy:

    Zamiana kolejności ikon (pill_cruise na dół pierwszej kolumny, a w dolnym rzędzie: clutch → doors → bary T/L → light_mode → dtc_pending_badge).

    Wyrównanie wartości na kafelkach (OUTSIDE, COOLANT, BATTERY, FUEL) — faktycznie w cockpit_ui.yaml mają one ujemne przesunięcia x (ext_temp_label i coolant_temp_label na -10, a batt_label i fuel_label na -14), przez co przy mniejszej czcionce jednostek (font_small) liczby niepotrzebnie uciekają w lewo.
    cockpit_ui.yaml

Jeśli chcesz zmienić godzinę przypomnienia, daj znać.

    Google Tasks
    JC3248W535: zamiana ikon w dolnym rzędzie i wyrównanie wartości na kafelkach
    czw., 24 gru 2026, 10:00

godzinę ustaw na 17tą

Gotowe — przesunąłem przypomnienie na 24 grudnia 2026 o 17:00.

    Google Tasks
    JC3248W535: zamiana ikon w dolnym rzędzie i wyrównanie wartości na kafelkach
    czw., 24 gru 2026, 17:00

mzpvfR3H.jpg

tak obecnie wygląda ekran główny, zanim przystąpimy do zapowiedzianych zmian, chciałbym jeszcze dodac, że ostatnia zmiana dotycząca sterowania jasnością w trybie nocnym nie działa poprawnie, poprzednia wersja działała dużo lepiej, miała tylko taki mankament że dolny próg był ustawiony za wysoko. obecnie jest tak że tylko lekkie zmniejszenie jasności na pokrętle ustawia tak małą jasność że nie można na wyświetlaczy nic dostrzeć mimo iż to dopiero początek zakresy potencjometru, może on nie ma liniowej charakterystyki ?

Na screenie widać, że geometria już bardzo ładnie siadła: rpm_meter jest wyśrodkowany i nie wchodzi w dolny rząd, T i L mają ładne obramowania i równe odstępy, a w kafelkach faktycznie widać to, o czym pisałeś wcześniej — szczególnie w FUEL (68 jest mocno dociśnięte do ikony dystrybutora), a w BATTERY (14.6) i OUTSIDE/COOLANT też brakuje swobodnego wycentrowania.
mzpvfR3H.jpg

Co do jasności w trybie nocnym — objaw, który opisujesz, klasycznie wskazuje na nieliniowość po stronie krzywej/mapowania lub samego podświetlenia, a niekoniecznie na „nieliniowy potencjometr” w aucie (choć w fabrycznych instalacjach reostat/potencjometr deski często też nie jest idealnie liniowy).
Dlaczego tak się dzieje (najczęstsze przyczyny)

    Podwójna krzywa / gamma: jeśli w kodzie (np. przy zmianie z poprzedniej wersji) doszło mapowanie nieliniowe (gamma / krzywa pow / tabela) albo LEDC/PWM ma już ustawioną korekcję jasności, to przy zejściu z max w dół wartość potrafi spaść zbyt gwałtownie już w pierwszej części ruchu.

    Zbyt agresywne zejście przy niskim duty: w podświetleniu LCD/LED (szczególnie na małych wypełnieniach PWM) ludzkie oko odbiera spadek z np. 20% → 3% jako „czarno”, a jeśli jeszcze przeskalowano zakres tak, że początek regulacji zjeżdża od razu do dolnego clampu albo za mocno ścina min_brightness, to pokrętło sprawia wrażenie „zero-jedynkowego”.

    Za szeroki lub odwrócony zakres wejścia z CAN / ADC: jeśli poprzednia wersja miała po prostu zbyt wysoki próg minimalny (np. min = 25–30%), a w nowej ktoś próbował to naprawić przez przeskalowanie całego zakresu w dół albo użycie krzywej wykładniczej w złą stronę, to dół robi się nieużywalny.

Co warto sprawdzić jutro (przed grzebaniem w UI)

    Logi wartości surowej vs wyjściowej: podejrzyj w logach/ekranie dev wartość wejściową z magistrali/czujnika (np. 0..100% lub surowy bajt) i policzoną jasność docelową (brightness / duty PWM) dla kilku położeń pokrętła.

    Porównanie „stary próg vs nowa krzywa”: jeśli poprzednia wersja była dobra poza zbyt wysokim minimum, najbezpieczniej wrócić do prostego, liniowego mapowania (albo łagodnego gamma w drugą stronę, jeśli LCD ma „ścięty” dół) i obniżyć wyłącznie dolny clamp (np. testowo zejść z progiem stopniowo co kilka procent, aż znajdziesz realne minimum czytelne w nocy).

    Częstotliwość / tryb PWM: upewnij się, że przy niskich wartościach nie wpada w tryb, który gubi impulsy albo drastycznie obniża skuteczne wypełnienie.

Jeśli wkleisz fragment logiki sterowania jasnością (albo powiesz, czy to idzie z CAN, czy z ADC), od razu wskażę, gdzie jest podwójne mapowanie lub za ostry próg.

"Za szeroki lub odwrócony zakres wejścia z CAN / ADC: jeśli poprzednia wersja miała po prostu zbyt wysoki próg minimalny (np. min = 25–30%), a w nowej ktoś próbował to naprawić przez przeskalowanie całego zakresu w dół albo użycie krzywej wykładniczej w złą stronę, to dół robi się nieużywalny." no Ty wczoraj zszedłeś z progiem minimalnym do constexpr float BRIGHT_NIGHT_MIN = 0.06f;

Fakt, mea culpa — 0.06f (6%) to w praktyce dla podświetlenia LCD/LED na jc3248w535 często już „prawie czarno”, zwłaszcza jeśli ten próg jest użyty jako dolny punkt mapowania albo w połączeniu z nieliniowym sterowaniem.

Dlaczego to daje dokładnie taki efekt, jaki opisujesz:

    6% to za nisko na start: jeśli BRIGHT_NIGHT_MIN = 0.06f jest dolnym końcem lerp / remap (albo clampem), to już lekkie zejście z maksimum potrafi wciągnąć ekran w okolice kilkunastu procent, gdzie oko widzi gwałtowny zjazd — a przy samym dole (6%) nie ma już prawie nic.

    Przetwornica / driver podświetlenia: wiele płyt z podświetleniem PWM ma nieliniowy próg zapłonu/jasności i „martwą strefę” poniżej ~15–25%. To nie musi być potencjometr, tylko sama charakterystyka LED + PWM.

Co najrozsądniej zrobić jutro w default_settings.h (i miejscu, gdzie BRIGHT_NIGHT_MIN jest używane):

    Podnieść próg startowy: zamiast 0.06f zacznij testy od np. 0.15f–0.22f (i sprawdź, czy to w ogóle jest clamp, czy dolna granica remap).

    Sprawdzić krzywą: jeśli w logice jest pow(..., gamma) lub gamma_correct: true po stronie światła/PWM, to w połączeniu z niskim minimum „zjada” środek i dół zakresu.

    Zalogować 3 punkty: wartość wejściową pokrętła, wyliczony brightness (float) i finalne PWM/duty — wtedy od razu widać, czy winny jest próg, czy złe skalowanie.

Chcesz, żebym dopisał ten punkt do jutrzejszego zadania w Tasks, czy zostawiamy to na żywo przy kodzie?

zaczynają się święta, nie będę miał jutro czasu, jak najwięcej zmian chcę zrobić dzisiaj żeby później testować

Czy na pewno chcesz usunąć „JC3248W535: zamiana ikon w dolnym rzędzie i wyrównanie wartości na kafelkach”?
Usuń zadanie

JC3248W535: zamiana ikon w dolnym rzędzie i wyrównanie wartości na kafelkach ⸱ czw., 24 gru, 17:00
Anuluj
Potwierdź

Anuluj

Dobrze, zostawiam wszystko bez zmian.

    Google Tasks

właśnie nie, róbmy dzisiaj zmiany

Jasne, robimy to dzisiaj — masz komplet gotowych zmian w jednym miejscu, bez duplikatów i z zachowaniem aktualnego układu z ekranu.
1. default_settings.h — kolejność ikon + próg jasności nocnej

Uporządkuj stałe dolnego rzędu (żeby nazwy odpowiadały temu, co faktycznie tam stoi) i podnieś BRIGHT_NIGHT_MIN z 0.06f na start do 0.18f–0.20f:
C++

  // Bottom horizontal row: clutch -> doors -> [T/L] -> light_mode -> dtc
  constexpr int CLUTCH_PILL_X      = 52;
  constexpr int DOORS_PILL_X       = 100;
  constexpr int LIGHT_MODE_PILL_X  = 268;
  constexpr int DTC_PILL_X         = 316;

  // Night backlight floor (0.06f was too dark / near-off on PWM)
  constexpr float BRIGHT_NIGHT_MIN = 0.18f;

(Jeśli w cockpit_logic.yaml albo konfiguracji podświetlenia jest jeszcze mapowanie z krzywą/gamma, na pierwszy test zostaw prostą interpolację liniową między BRIGHT_NIGHT_MIN a maksimum — łatwiej ocenisz, czy pokrętło znowu zachowuje się jak w poprzedniej wersji.)
2. packages/cockpit_ui.yaml — zamiana ikon na main_page

W sekcjach FIRST LEFT COLUMN i SECOND LEFT COLUMN przestaw wyłącznie x, y oraz pilnuj zachowania fontów i kolorów bazowych:

    pill_cruise (na dół pierwszej kolumny, font_car_icons, \U000F0D60, bazowo 0x484F58):
    x: !lambda 'return hud_defaults::LEFT_MARGIN;', y: !lambda 'return hud_defaults::pill_row_y(5);'

    pill_ac_clutch (bez zmian pozycji):
    x: !lambda 'return hud_defaults::CLUTCH_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

    pill_doors:
    x: !lambda 'return hud_defaults::DOORS_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

    pill_light_mode (na dole, font_tile_icons, \U000F05A8, bazowo 0x8B949E):
    x: !lambda 'return hud_defaults::LIGHT_MODE_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

    pill_dtc_pending_badge (na sam koniec rzędu):
    x: !lambda 'return hud_defaults::DTC_PILL_X;', y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'

3. packages/cockpit_ui.yaml — wyśrodkowanie wartości w kafelkach po prawej

Na zdjęciu najbardziej rzuca się w oczy FUEL (68 dociśnięte do ikony) oraz lekkie ściągnięcie w lewo w BATTERY (14.6), OUTSIDE i COOLANT. Najprościej zdjąć ujemne x i oprzeć się na wyśrodkowaniu z lekkim zapasem na jednostkę po prawej:

    ext_temp_label / coolant_temp_label: align: CENTER, x: 0 (albo -4, jeśli °C jest za blisko), y: 3.

    batt_label / fuel_label: align: CENTER, x: -2 lub 0 (zamiast -14), a dla fuel_unit_label / batt_unit_label zostaw align: RIGHT_MID, x: -5 / -6.

    Alternatywa dla FUEL (gdy pojawia się TANK na dole): jeśli fuel_warn_label (TANK) wchodzi blisko cyfr, daj fuel_label lekko w górę (y: 0 zamiast 3) i text_align: CENTER.

Kolejność testów na dziś

    1.

    Kompilacja po zmianach w default_settings.h i cockpit_ui.yaml (upewnij się, że nie ma redefinicji *_PILL_X).
    2.

    Na ekranie głównym sprawdź kolejność ikon i odstęp pill_dtc_pending_badge od fuel_card.
    3.

    Na końcu w aucie/na stole sprawdź dół pokrętła jasności — jeśli 0.18f nadal jest za ciemne lub za jasne, skorygujesz już tylko tę jedną stałą.

cockpit_logic.yaml

zweryfikuj do punktu 1

W cockpit_logic.yaml (ramka 0x5EE) winna nie jest tylko sama wartość BRIGHT_NIGHT_MIN, ale podwójne ścięcie charakterystyki reostatu:
C++

float raw_scale = can_dbc::decode_rheostat_percent(x) / 100.0f;
float linear_scale = (raw_scale <= 0.50f) ? 0.0f : ((raw_scale - 0.50f) * 2.0f);
id(rheostat_scale) = linear_scale * linear_scale;

Co tu się dokładnie dzieje

    Martwa strefa 0–50%: wszystko poniżej 0.50f jest zerowane do 0.0f, więc cały zakres regulacji mieści się w drugiej połowie pokrętła.

    Kwadrat na górze (linear_scale * linear_scale): po zejściu z maksimum rheostat_scale spada bardzo szybko, więc ekran błyskawicznie wpada w okolice BRIGHT_NIGHT_MIN (i dalej jest jeszcze tłumiony przez backlight / PWM).

Najprostszy powrót do przewidywalnego sterowania

Zamiast ucinać połowę zakresu i podnosić do kwadratu, zacznij od prostego mapowania liniowego (albo łagodnego sqrt / lekkiej gammy dopiero po testach na aucie):
C++

float raw_scale = can_dbc::decode_rheostat_percent(x) / 100.0f;
if (raw_scale < 0.0f) raw_scale = 0.0f;
if (raw_scale > 1.0f) raw_scale = 1.0f;
id(rheostat_scale) = raw_scale;

Jeśli na aucie dolny koniec reostatu faktycznie jest „martwy” (np. 0–15% albo 0–20%), lepiej zrobić delikatny clamp na raw_scale (np. przeskalować z [deadzone .. 1.0]), a dopiero potem dobrać BRIGHT_NIGHT_MIN w default_settings.h — bez linear_scale * linear_scale, które zjada środek skali.
cockpit_logic.yaml

pamiętaj przy wrzucaniu markdown o zachowaniu odpowiednich wcięć, zgodnych z plikiem oryginalnym

Jasne, trzymam dokładnie 2-spacyjowe wcięcia YAML-a (zgodne z cockpit_ui.yaml) i 4-spacyjowe wcięcia bloków lambda (zgodne z cockpit_logic.yaml).
cockpit_ui.yaml+ 1
1. cockpit_ui.yaml — zamiana ikon (wcięcia jak w oryginale)
YAML

        - obj:
            id: pill_light_mode
            x: !lambda 'return hud_defaults::LIGHT_MODE_PILL_X;'
            y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'
            width: !lambda 'return hud_defaults::PILL_SIZE;'
            height: !lambda 'return hud_defaults::PILL_SIZE;'
            bg_color: 0x161B22
            border_width: 1
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::PILL_RADIUS;'
            pad_all: 0
            widgets:
              - label:
                  id: lbl_light_mode
                  align: CENTER
                  text_font: font_tile_icons
                  text_color: 0x8B949E
                  text: "\U000F05A8"

        - obj:
            id: pill_dtc_pending_badge
            x: !lambda 'return hud_defaults::DTC_PILL_X;'
            y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'
            width: !lambda 'return hud_defaults::PILL_SIZE;'
            height: !lambda 'return hud_defaults::PILL_SIZE;'
            bg_color: 0x161B22
            border_width: 1
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::PILL_RADIUS;'
            pad_all: 0
            widgets:
              - label:
                  id: lbl_dtc_pending_badge
                  align: CENTER
                  text_font: font_tile_icons
                  text_color: 0x484F58
                  text: "\U000F1814"

        - obj:
            id: pill_doors
            x: !lambda 'return hud_defaults::DOORS_PILL_X;'
            y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'
            width: !lambda 'return hud_defaults::PILL_SIZE;'
            height: !lambda 'return hud_defaults::PILL_SIZE;'
            bg_color: 0x161B22
            border_width: 1
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::PILL_RADIUS;'
            pad_all: 0
            widgets:
              - label:
                  id: lbl_doors
                  align: CENTER
                  text_font: font_car_icons
                  text_color: 0x484F58
                  text: "\U000F0B6B"

        - obj:
            id: pill_cruise
            x: !lambda 'return hud_defaults::LEFT_MARGIN;'
            y: !lambda 'return hud_defaults::pill_row_y(5);'
            width: !lambda 'return hud_defaults::PILL_SIZE;'
            height: !lambda 'return hud_defaults::PILL_SIZE;'
            bg_color: 0x161B22
            border_width: 1
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::PILL_RADIUS;'
            pad_all: 0
            widgets:
              - label:
                  id: lbl_cruise
                  align: CENTER
                  text_font: font_car_icons
                  text_color: 0x484F58
                  text: "\U000F0D60"

        - obj:
            id: pill_ac_clutch
            x: !lambda 'return hud_defaults::CLUTCH_PILL_X;'
            y: !lambda 'return hud_defaults::BOTTOM_ROW_Y;'
            width: !lambda 'return hud_defaults::PILL_SIZE;'
            height: !lambda 'return hud_defaults::PILL_SIZE;'
            bg_color: 0x161B22
            border_width: 1
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::PILL_RADIUS;'
            pad_all: 0
            widgets:
              - label:
                  id: lbl_ac_clutch
                  align: CENTER
                  text_font: font_car_icons
                  text_color: 0x484F58
                  text: "\U000F1936"

2. cockpit_ui.yaml — wyśrodkowanie wartości w kafelkach po prawej
YAML
Tree
Kod

              - label:
                  id: ext_temp_label
                  align: CENTER
                  x: 0
                  y: 3
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"

YAML
Tree
Kod

              - label:
                  id: coolant_temp_label
                  align: CENTER
                  x: 0
                  y: 3
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"

YAML
Tree
Kod

              - label:
                  id: batt_label
                  align: CENTER
                  x: -2
                  y: 3
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--.-"

YAML
Tree
Kod

              - label:
                  id: fuel_label
                  align: CENTER
                  x: -2
                  y: 0
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"

3. cockpit_logic.yaml — ramka 0x5EE (wcięcia jak w oryginale)
YAML
Tree
Kod

      # 12. Ambient Light Sensor (Day / Night) & Dashboard Rheostat - ID 0x5EE
      - can_id: 0x5EE
        then:
          - lambda: |-
              id(last_can_rx) = millis();
              id(is_night_mode) = can_dbc::decode_night_mode(x);
              float raw_scale = can_dbc::decode_rheostat_percent(x) / 100.0f;
              if (raw_scale < 0.0f) raw_scale = 0.0f;
              if (raw_scale > 1.0f) raw_scale = 1.0f;
              id(rheostat_scale) = raw_scale;

              float night_span = hud_defaults::BRIGHT_NIGHT_MAX - hud_defaults::BRIGHT_NIGHT_MIN;
              float target_b = id(is_night_mode)
                  ? (hud_defaults::BRIGHT_NIGHT_MIN + night_span * id(rheostat_scale))
                  : hud_defaults::BRIGHT_DAY;

              static float last_b = -1.0f;
              if (!id(display_sleeping) && fabsf(target_b - last_b) >= 0.015f) {
                last_b = target_b;
                auto call = id(backlight).turn_on();
                call.set_brightness(target_b);
                call.perform();
              }

a co z wyrównaniem wartości w wielomodowym kafelku fuel? on poza litrami pokazuje po naciśnięciu jeszcze 4 pozostałe opcje

W kafelku fuel_card tryby przełączają się w cockpit_logic.yaml (mode = 0..3: FUEL w L, INST i AVG w L/100, RANGE w km), więc samo x: -2 na fuel_label przy INST/AVG (00.0, --.-) może jeszcze lekko dopychać wartość w stronę ikony dystrybutora albo jednostki po prawej.
mzpvfR3H.jpg+ 1

Najczyściej ogarnąć to bez rozjeżdżania żadnego z 4 trybów przez dynamiczne przesunięcie x (lub align) w zależności od mode / długości tekstu albo przez wspólne okno dla wartości + jednostki w cockpit_ui.yaml:
1. Dynamiczne x w cockpit_logic.yaml (w bloku if (fuel_sig != last_fuel_sig || force_redraw))

Zamiast sztywnego offsetu w UI, w cockpit_logic.yaml możesz korygować fuel_label i fuel_unit_label pod szerokość aktualnego trybu:
mzpvfR3H.jpg+ 1
YAML

                  int val_x = -2;
                  int unit_x = -5;
                  if (mode == 1 || mode == 2) {
                    val_x = -10;
                    unit_x = -4;
                  } else if (mode == 3) {
                    val_x = -6;
                    unit_x = -6;
                  }

                  lv_obj_set_pos(id(fuel_label), val_x, 0);
                  lv_obj_set_pos(id(fuel_unit_label), unit_x, 0);

2. cockpit_ui.yaml — baza pod fuel_label i fuel_unit_label

W fuel_card zostaw fuel_label na align: CENTER (z text_align: CENTER), a fuel_unit_label na align: RIGHT_MID, żeby lv_obj_set_pos() działało przewidywalnie po przełączeniu trybu:
mzpvfR3H.jpg+ 1
YAML
Tree
Kod
0:
Copy path
label:
Copy path
id: fuel_label
Copy path
align: CENTER
Copy path
x: -2
Copy path
y: 0
Copy path
text_font: font_card_val
Copy path
text_color: 0xF0F6FC
Copy path
text: --
Copy path
1:
Copy path
label:
Copy path
id: fuel_unit_label
Copy path
align: RIGHT_MID
Copy path
x: -5
Copy path
y: 0
Copy path
text_font: font_small
Copy path
text_color: 0x8B949E
Copy path
text: L
Copy path
Na co zwrócić uwagę w trybach INST / AVG

    Jeśli w mode == 1 (00.0 / --.-) i mode == 2 (L/100) napis nadal zahacza o ikonę dystrybutora po lewej, zejdź z val_x na -6 albo zmniejsz lekko fuel_unit_label (np. L/100 ciaśniej przy prawej krawędzi, przy zachowaniu font_small).
    mzpvfR3H.jpg+ 1

    W mode == 3 (RANGE, np. 650 + km) krótka jednostka km daje więcej luzu, więc val_x = -6 zwykle trzyma środek bez wpychania cyfr w ikonę.
    cockpit_logic.yaml

zostawmy tylko label dla wartości głównej w "L" w trzech pozostałych trybach nie ma potrzeby stosować tego labela ponieważ u dołu kafelka jest on również zapisany (w przeciwieństwie do głównego trybu gdzie jest tam napis "TANK"

Zgadza się — w trybach 1, 2 i 3 dolny fuel_warn_label już podaje jednostkę (L/100km, km), więc górny fuel_unit_label ma sens wyłącznie w mode == 0 (L). Po jego ukryciu w pozostałych trybach fuel_label może po prostu usiąść na środku (x: 0), bez dopychania w stronę prawej krawędzi.
cockpit_logic.yaml
1. cockpit_logic.yaml — blok fuel_card (wcięcia jak w oryginale)
YAML

                  int val_x = -8;
                  if (mode == 0) {
                    val_x = -8;
                    lv_obj_set_hidden(id(fuel_unit_label), false);
                    lv_label_set_text(id(fuel_unit_label), "L");
                    lv_obj_set_style_text_color(id(fuel_unit_label), lv_color_hex(hud_defaults::UNIT_TEXT_COLOR), 0);
                  } else {
                    val_x = 0;
                    lv_label_set_text(id(fuel_unit_label), "");
                    lv_obj_set_hidden(id(fuel_unit_label), true);
                  }

                  lv_obj_set_pos(id(fuel_label), val_x, 0);
                  lv_label_set_text(id(fuel_title), title_txt);
                  lv_label_set_text(id(fuel_label), val_buf);
                  lv_label_set_text(id(fuel_warn_label), sub_txt);[cite: 2]

2. cockpit_ui.yaml — baza pod fuel_label i fuel_unit_label
YAML
Tree
Kod

              - label:
                  id: fuel_label
                  align: CENTER
                  x: -8
                  y: 0
                  text_align: CENTER
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"
              - label:
                  id: fuel_unit_label
                  align: RIGHT_MID
                  x: -5
                  y: 0
                  text_font: font_small
                  text_color: 0x8B949E
                  text: "L"

Na co zerknąć po wgraniu

    W mode == 0 (FUEL + L) sprawdź, czy val_x = -8 nie zbliża 68 zbyt mocno do ikony dystrybutora — jeśli tak, zejdź do -4 albo -6.

    W mode == 1 i 2 (00.0 / --.-) przy val_x = 0 zyskujesz pełną szerokość kafelka, więc nie powinno już być ścisku przy krawędziach.
    cockpit_logic.yaml

podaj mi szerszy kontekst dla punktu 1 bo nie mogę odnaleźć

Najpewniej chodzi o punkt 1 z zestawu zmian (czyli default_settings.h — stałe dolnego rzędu ikon oraz BRIGHT_NIGHT_MIN), bo w załączonym fragmencie cockpit_logic.yaml nie ma definicji namespace hud_defaults (są tam tylko odwołania typu hud_defaults::UNIT_TEXT_COLOR, BRIGHT_NIGHT_MIN oraz BRIGHT_NIGHT_MAX).
cockpit_logic.yaml
Szerszy kontekst w default_settings.h

W tym pliku zmiany siedzą wewnątrz namespace hud_defaults — szukaj sekcji z geometrią dolnego rzędu (BOTTOM_ROW_Y, PILL_SIZE, LEFT_MARGIN) oraz stałymi podświetlenia (BRIGHT_DAY, BRIGHT_NIGHT_MAX, BRIGHT_NIGHT_MIN):
C++

namespace hud_defaults {
  // Lewa kolumna i pigułki ikon
  constexpr int LEFT_MARGIN        = 4;
  constexpr int PILL_SIZE          = 40;
  constexpr int PILL_RADIUS        = 6;

  // Dolny rząd na main_page
  constexpr int BOTTOM_ROW_Y       = 266;
  constexpr int BOTTOM_GAP         = 8;

  // Zamieniona kolejność ikon w dolnym rzędzie:
  // clutch (52) -> doors (100) -> [T/L] -> light_mode (268) -> dtc (316)
  constexpr int CLUTCH_PILL_X      = 52;
  constexpr int DOORS_PILL_X       = 100;
  constexpr int LIGHT_MODE_PILL_X  = 268;
  constexpr int DTC_PILL_X         = 316;

  // Podświetlenie (używane m.in. w ramce 0x5EE w cockpit_logic.yaml)
  constexpr float BRIGHT_DAY       = 1.0f;
  constexpr float BRIGHT_NIGHT_MAX = 0.85f; // orientacyjnie — zostaw swoją wartość z pliku
  constexpr float BRIGHT_NIGHT_MIN = 0.18f; // było 0.06f
}

Jak to szybko namierzyć w repozytorium

    Przeszukaj default_settings.h po frazach BRIGHT_NIGHT_MIN, BOTTOM_ROW_Y albo CLUTCH_PILL_X.

    Jeśli w pliku masz jeszcze stare nazwy (DTC_PILL_X na 100 albo CRUISE_PILL_X na 316), najbezpieczniej zaktualizować wartości w miejscu ich obecnej definicji, żeby nie zostawić duplikatów (kompilator xtensa-esp32s3-elf-g++ zatrzyma się na redefinicji constexpr).

    Gdyby w cockpit_logic.yaml chodziło jednak o punkt 1 z ostatniej wiadomości (blok fuel_card), to siedzi on w interval: 500ms tuż po snprintf(buf, sizeof(buf), "%.0f", ...) i sub_txt = low_f ? "LOW FUEL" : "TANK";, przed lv_label_set_text(id(fuel_title), title_txt);.
    cockpit_logic.yaml

nie, o ostatni dotyczący labeli na kafelku paliwa

Chodzi o blok aktualizacji fuel_card w cockpit_logic.yaml (wewnątrz interval: 500ms, tuż po wyliczeniu fuel_sig). Poniżej masz szerszy kontekst z oryginalnymi wcięciami, w którym fuel_unit_label jest widoczny wyłącznie w trybie 0 (FUEL / L), a w trybach 1–3 jest ukrywany i fuel_label centruje się bez niego:
cockpit_logic.yaml
YAML

                int fuel_sig = (mode << 24) ^ ((low_f ? 1 : 0) << 22) ^ (val_hash & 0x3FFFFF);
                if (fuel_sig != last_fuel_sig || force_redraw) {
                  last_fuel_sig = fuel_sig;
                  char val_buf[16];
                  const char* title_txt = "FUEL";
                  const char* unit_txt = "L";
                  const char* sub_txt = "";
                  int val_x = -8;
                  bool show_unit = false;

                  if (mode == 0) {
                    title_txt = "FUEL";
                    unit_txt = "L";
                    show_unit = true;
                    val_x = -8;
                    if (id(fuel_liters) >= 0.0f) snprintf(val_buf, sizeof(val_buf), "%.0f", id(fuel_liters));
                    else snprintf(val_buf, sizeof(val_buf), "--");
                    sub_txt = low_f ? "LOW FUEL" : "TANK";
                  } else if (mode == 1) {
                    title_txt = "INST";
                    unit_txt = "";
                    val_x = 0;
                    if (spd_now < 5) snprintf(val_buf, sizeof(val_buf), "--.-");
                    else if (fuel_cut) snprintf(val_buf, sizeof(val_buf), "00.0");
                    else snprintf(val_buf, sizeof(val_buf), "%.1f", smooth_inst_l100);
                    sub_txt = low_f ? "LOW FUEL" : "L/100km";
                  } else if (mode == 2) {
                    title_txt = "AVG";
                    unit_txt = "";
                    val_x = 0;
                    if (id(fuel_avg_l100) >= 0.0f) snprintf(val_buf, sizeof(val_buf), "%.1f", id(fuel_avg_l100));
                    else snprintf(val_buf, sizeof(val_buf), "--.-");
                    sub_txt = low_f ? "LOW FUEL" : "L/100km";
                  } else {
                    title_txt = "RANGE";
                    unit_txt = "";
                    val_x = 0;
                    if (id(fuel_range_km) >= 0) snprintf(val_buf, sizeof(val_buf), "%d", id(fuel_range_km));
                    else snprintf(val_buf, sizeof(val_buf), "---");
                    sub_txt = low_f ? "LOW FUEL" : "km";
                  }

                  lv_obj_set_pos(id(fuel_label), val_x, 0);
                  lv_obj_set_hidden(id(fuel_unit_label), !show_unit);
                  lv_label_set_text(id(fuel_title), title_txt);
                  lv_label_set_text(id(fuel_label), val_buf);
                  lv_label_set_text(id(fuel_unit_label), unit_txt);
                  lv_label_set_text(id(fuel_warn_label), sub_txt);

                  lv_obj_set_style_bg_color(id(fuel_card), lv_color_hex(low_f ? 0x2E1F05 : 0x161B22), 0);
                  lv_obj_set_style_border_color(id(fuel_card), lv_color_hex(low_f ? 0xF59E0B : 0x8B949E), 0);
                  lv_obj_set_style_text_color(id(fuel_label), lv_color_hex(low_f ? 0xF59E0B : 0xF0F6FC), 0);
                  lv_obj_set_style_text_color(id(fuel_unit_label), lv_color_hex(hud_defaults::UNIT_TEXT_COLOR), 0);
                  lv_obj_set_style_text_color(id(fuel_icon_label), lv_color_hex(low_f ? 0xF59E0B : 0x484F58), 0);
                  lv_obj_set_style_text_color(id(fuel_warn_label), lv_color_hex(low_f ? 0xF59E0B : 0x8B949E), 0);
                }

Jeśli w cockpit_ui.yaml fuel_label ma align: CENTER, to lv_obj_set_pos(id(fuel_label), val_x, 0) przesuwa go względem środka kafelka — w razie potrzeby możesz skorygować samo val_x (-8 dla L, 0 dla pozostałych trybów).
cockpit_logic.yaml

Failed config

 

packages: [source laguna-jc3248w535.yaml:59]

 

  Error including file 'laguna-jc3248w535/packages/cockpit_ui.yaml': while parsing a block collection

    in "laguna-jc3248w535\packages\cockpit_ui.yaml", line 711, column 15

  expected <block end>, but found '<block sequence start>'

    in "laguna-jc3248w535\packages\cockpit_ui.yaml", line 726, column 16

  In: packages->cockpit_ui in laguna-jc3248w535.yaml 62:3.

  nav_manager: IncludeFile(laguna-jc3248w535/packages/nav_manager.yaml)

  power_manager: IncludeFile(laguna-jc3248w535/packages/power_manager.yaml)

  cockpit_sensors: IncludeFile(laguna-jc3248w535/packages/cockpit_sensors.yaml)

  cockpit_ui: IncludeFile(laguna-jc3248w535/packages/cockpit_ui.yaml)

  cockpit_logic:

    interval:

      - interval: 33ms

        then:

 

Press any key to continue . . .

Błąd w cockpit_ui.yaml (linie 711–726) to klasyczne rozjechanie wcięcia YAML podczas edycji listy widgets: — parser spodziewa się końca bieżącego bloku na kolumnie 15, a na linii 726 napotyka nowy element listy (- ...) wcięty na kolumnie 16.
Co dokładnie sprawdzić i poprawić

Najczęściej dzieje się tak w jednym z dwóch miejsc po przenoszeniu pigułek ikon lub edycji kafelków:

    Niespójne wcięcie widgets: albo - obj:/- label:: w sekcji widgets: wszystkie kolejne elementy (- obj: lub - label:) muszą mieć dokładnie ten sam poziom wcięcia co element otwierający (np. 14 spacji dla myślnika, 16 dla pól wewnątrz obiektu).

    Zbyt głęboko wcięty element po align: / text: / radius:: jeśli wklejałeś fragment z innego poziomu zagnieżdżenia (np. pill_cruise przeniesiony z kolumny lewej albo fuel_label w kafelku), jeden - potrafi zostać przesunięty o 1–2 spacje.

Szybka naprawa w packages/cockpit_ui.yaml

    1.

    Otwórz plik na liniach 705–732 i włącz pokazywanie białych znaków / prowadnic wcięć (np. w VS Code / Notepad++), żeby zobaczyć, czy nie ma tam tabulatorów (\t) albo mieszanych spacji.
    2.

    Wyrównaj wszystkie kolejne - obj: / - label: w tym bloku do kolumny poprzedniego elementu listy (bez spacji między - a nazwą klucza).
    3.

    Sprawdź, czy bezpośrednio nad linią 726 nie brakuje widgets: albo czy nie ma zbędnego pustego wiersza z mniejszym wcięciem przerywającego sekwencję.

Weryfikacja: uruchom ponownie walidację/kompilację ESPHome (esphome config lub esphome compile); błąd while parsing a block collection w cockpit_ui.yaml powinien zniknąć i przejść dalej do kompilacji C++.
Wklej linie 700–735 z cockpit_ui.yaml, a wskażę dokładne wcięcie
Tak
cockpit_ui.yaml

W załączonym cockpit_ui.yaml w kafelku fuel_card jest dokładnie jedna zbędna spacja przed - label: dla fuel_label (15 spacji zamiast 14, co rozbija sekwencję widgets:).
cockpit_ui.yaml
Poprawka w fuel_card (packages/cockpit_ui.yaml)

Usuń jedną spację przed - label: przy fuel_label:
YAML

              - label:
                  id: fuel_icon_label
                  align: LEFT_MID
                  x: 2
                  y: 2
                  text_font: font_tile_icons
                  text_color: 0x484F58
                  text: "\U000F0298"
              - label:
                  id: fuel_label
                  align: CENTER
                  x: -8
                  y: 0
                  text_align: CENTER
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"
```[cite: 3]

*Weryfikacja:* po zapisaniu pliku uruchom ponownie walidację/kompilację ESPHome (`esphome config` lub `esphome compile`) — błąd `while parsing a block collection` powinien zniknąć i przejść do kompilacji C++.

<FollowUp label="Chcesz jeszcze zweryfikować cały plik cockpit_logic.yaml pod kątem kompilacji?" query="Zweryfikuj cały plik cockpit_logic.yaml pod kątem błędów składni i kompilacji ESPHome."/>

kompilacja ok, wydaje się że będzie dobrze

Super, że kompilacja przeszła bez zająknięcia — wszystkie zmiany (kolejność ikon, fuel_card, wyśrodkowanie kafelków i liniowe mapowanie reostatu 0x5EE) są już spięte w jednym buildzie.
cockpit_logic.yaml+ 1
Szybka checklista do testów po wgraniu

    Ekran główny (main_page): potwierdź nową kolejność ikon (w tym pill_cruise na dole pierwszej kolumny oraz clutch → doors → bary T/L → light_mode → dtc_pending_badge na dole) i odstęp pill_dtc_pending_badge od fuel_card.
    cockpit_ui.yaml

    Kafelki po prawej: sprawdź OUTSIDE, COOLANT, BATTERY oraz przełączanie FUEL (mode = 0..3) — czy L pojawia się tylko w trybie głównym, a INST/AVG/RANGE nie przycinają się przy krawędziach.
    cockpit_logic.yaml+ 1

    Jasność nocna: sprawdź płynność przy powolnym kręceniu pokrętłem od góry w dół; jeśli BRIGHT_NIGHT_MIN (0.18f) nadal będzie za niski lub za wysoki na auto, skorygujesz już tylko tę jedną stałą w default_settings.h.
    cockpit_logic.yaml

Spokojnych świąt — jak wrócisz do testów, daj znać, czy coś jeszcze trzeba dopieścić.
Chcesz zapisać krótką notatkę z wynikami testów na po świętach?
Tak

poza jasnością nocną w aucie, 2 pierwsze rzeczy sprawdzone

Zaktualizowałem przypomnienie w Google Tasks na 24 grudnia 2026 o 17:00 — pierwsze dwa punkty (kolejność ikon oraz wyrównanie wartości na kafelkach / tryby FUEL) są już odhaczone jako sprawdzone, a na liście został wyłącznie test jasności nocnej w aucie (BRIGHT_NIGHT_MIN i charakterystyka reostatu 0x5EE).

Daj znać, czy chcesz coś jeszcze dopisać albo zostawiamy tak do testów po świętach.

    Google Tasks
    JC3248W535: test jasności nocnej w aucie
    czw., 24 gru 2026, 17:00

kolejna sprawa, wrzucę Ci zrzuty ekranu z innego wątku gdzie dyskutowałem na temat zabezpieczenia pamięci nonvolative przez zniszczeniem przy zbyt częstych zapisach zmiennych, oraz o wykorzystaniu pamięci PSRAM do dużych obiektów, przeanalizuj tą rozmowę i porozmawiamy o tym, zapewne będziesz chciał przeglądnąć moje pliki i zweryfikowac gdzie są deklarowane zmienne, oraz jak ustawić kompilator i esp-idf aby korzystało z psram

Zrzuty ekranu nie dotarły jeszcze do tej wiadomości — wrzuć je śmiało, a od razu przeanalizuję wątek. Do tego dorzuć pliki konfiguracyjne i źródłowe (laguna-jc3248w535.yaml, default_settings.h, cockpit_logic.yaml oraz ewentualne pliki z definicjami zmiennych/buforów), jeśli chcesz, żebym sprawdził konkretne deklaracje.

Kiedy prześlesz materiały, skupimy się na trzech rzeczach:

    Ochrona pamięci nieulotnej (NVS / Flash): wyłapanie zmiennych zapisywanych cyklicznie lub w pętlach CAN, dodanie progów zmian (delta), histerezy, debounce oraz zapisu dopiero przy wyłączeniu zapłonu lub zmianie stanu.

    Konfiguracja ESP-IDF i kompilatora pod PSRAM: weryfikacja opcji sdkconfig / menuconfig (tryb OCT/QSPI, taktowanie, mapowanie PSRAM do przestrzeni adresowej oraz alokacja MALLOC_CAP_SPIRAM / LVGL).

    Lokalizacja dużych obiektów i zmiennych: sprawdzenie, które tablice, bufory ramek lub struktury siedzą w DRAM/SRAM i które można bezpiecznie przenieść do PSRAM bez łamania wymagań DMA/ISR.

Chcesz najpierw wrzucić zrzuty ekranu z tamtej rozmowy?
Tak

będę wrzucał po trzy screene a gdy skończę napiszę JUŻ

Jasne, wrzucaj śmiało po trzy zrzuty — będę je zbierał na bieżąco, a pełną analizę i plan zmian dla NVS, PSRAM oraz deklaracji w plikach zrobię, jak napiszesz JUŻ.
Gotowy — wrzuć pierwszą paczkę trzech zrzutów ekranu
Tak
xn_ISn3r.jpg
1Esj4jOu.jpg
IO0tmKgk.jpg

Zebrałem pierwszą paczkę trzech zrzutów ekranu — główne wątki z tamtej rozmowy są czytelne i pokrywają się z architekturą Twojego kokpitu:

    Ochrona Flash/NVS przed zużyciem: zapisy slotów/ID w snifferze powinny iść wyłącznie na akcję użytkownika (nie w pętli CAN), zmienne telemetryczne w globals muszą mieć jawne restore_value: no, a preferences: flash_write_interval: 60min ma ograniczyć cykliczne zrzuty w trakcie jazdy.
    xn_ISn3r.jpg+ 2

    Deep Sleep i power_manager.yaml: wyjście/wejście w uśpienie nie powinno wymuszać bezsensownych zapisów NVS, a przed snem warto zapisywać tylko te wartości, które realnie się zmieniły (z kontrolą nvs_set_* / różnicy).
    1Esj4jOu.jpg

    Wykorzystanie 8 MB PSRAM: duże struktury i bufory (np. can_analyzer.h, wykresy LVGL, bufor zrzutu BMP w screenshot_bmp.h) powinny trafiać do PSRAM (heap_caps_malloc(..., MALLOC_CAP_SPIRAM)), co odciąża SRAM i zmniejsza ryzyko panic/coredump.
    IO0tmKgk.jpg

Zapisuję to jako bazę do audytu — czekam na kolejne zrzuty (albo JUŻ, jeśli to koniec).
Gotowy — wrzuć kolejną paczkę trzech zrzutów ekranu
Tak
l18ycys-.jpg
xAxGi8AZ.jpg
EJ2YVqGn.jpg

Kolejna paczka zrzutów jest już zapisana — w tej części pojawia się kilka konkretów, które warto od razu zweryfikować z rzeczywistym ESP-IDF / ESPHome (bo zrzuty z AI bywają tu częściowo optymistyczne):

    Wyłączenie coredump we Flashu: propozycja ustawienia CONFIG_ESP_COREDUMP_ENABLE_TO_NONE: "y" w sdkconfig_options jest sensowna jako ochrona sektorów Flash podczas testów, ale w realnym projekcie warto najpierw sprawdzić, czy nie tracisz wtedy diagnostyki przy twardych restartach na aucie.
    l18ycys-.jpg+ 1

    Konfiguracja PSRAM (8 MB OPI): na screenach widać zestaw opcji dla esp32 / framework (CONFIG_SPIRAM, CONFIG_SPIRAM_MODE_OCT, CONFIG_SPIRAM_SPEED_80M, CONFIG_SPIRAM_USE_MALLOC, CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL, CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY, CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP) oraz sekcję psram: mode: octal, speed: 80MHz. Część tych flag ma w ESP-IDF / ESPHome konkretne haczyki (np. nazwy kluczy sdkconfig_options zależne od wersji IDF i ryzyko stabilności przy stosach FreeRTOS / DMA / Wi-Fi w PSRAM), więc na końcu zrobimy pełny audyt po Twoich plikach.
    EJ2YVqGn.jpg

    Bezpieczny NVS w C++: wniosek o wywoływaniu nvs_commit() tylko przy akcjach użytkownika (zamiast w pętlach on_frame / interval) jest dobry.
    l18ycys-.jpg

Czekam na kolejne zrzuty albo na JUŻ, jeśli to wszystko.
Gotowy — wrzuć kolejną paczkę trzech zrzutów ekranu
Tak
ZzaTq086.jpg
tsXn5zrz.jpg
scq6NtW3.jpg

Trzecia paczka zrzutów jest już zebrana — tu dochodzi jeszcze kilka bardzo konkretnych rzeczy, które trzeba będzie zweryfikować na żywym ESPHome + ESP-IDF (bo zrzuty z tamtej rozmowy mieszają prawdziwe API z HAL-ucynacjami składniowymi):
ZzaTq086.jpg+ 2

    Bufory LVGL (buffer_size: 100%): na zrzucie pojawia się uproszczony snippet lvgl: buffer_size: 100% oraz wzmianka o CONFIG_LV_USE_STDLIB_MALLOC — w realnym ESPHome trzeba to sprawdzić względem używanej wersji komponentu lvgl i sterownika panelu axs15231, żeby nie wywalić walidacji schematu.
    ZzaTq086.jpg

    Jawna alokacja w C++ (heap_caps_malloc): kierunek z MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT dla dużych struktur (np. tablic sniffera czy buforów BMP) jest właściwy, pod warunkiem że wskaźniki nie trafiają do ISR ani buforów DMA bez wsparcia SPIRAM.
    tsXn5zrz.jpg+ 1

    Diagnostyka w logach: wpis [I][psram:033]: PSRAM initialized, size: 8192 KB oraz sensor platform: debug (free / psram) to dobry punkt odniesienia do potwierdzenia, czy OPI PSRAM faktycznie wstało i nie drenuje wewnętrznego SRAM.
    scq6NtW3.jpg

Czekam na kolejne zrzuty albo na JUŻ, jeśli to koniec — wtedy przejdziemy do audytu Twoich plików i ustawień kompilatora.
Gotowy — wrzuć kolejne zrzuty lub napisz JUŻ, by zacząć audyt
Tak

JUŻ

Zrzuty ekranu z tamtego wątku zawierają kilka sensownych intuicji architektonicznych, ale też sporo nieprecyzyjnych lub nieaktualnych dla ESPHome + ESP-IDF 6.1.1 sugestii, których nie wolno wdrażać w ciemno. Poniżej masz podsumowanie tego, co jest tam prawdziwe, co jest błędne/ryzykowne oraz jak zaplanować audyt Twoich plików.
xn_ISn3r.jpg+ 8
Co z tamtej rozmowy ma sens (i warto sprawdzić)

    Brak zapisów NVS w pętlach CAN i interwałach: sniffer/analizator i diagnostyka nie powinny robić nvs_commit() ani zapisów do Flasha przy każdym nowym ID lub ramce.
    xn_ISn3r.jpg+ 1

    Jawna alokacja dużych struktur w PSRAM: duże tablice i bufory (np. bazy ramek, zrzuty BMP) powinny iść przez heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) z kontrolą nullptr, poza ISR i buforami DMA niewspierającymi SPIRAM.
    l18ycys-.jpg+ 2

    Weryfikacja w logach i debug: potwierdzenie wykrycia PSRAM przy starcie oraz śledzenie wolnego SRAM i PSRAM pozwala wyłapać wycieki i fragmentację.
    scq6NtW3.jpg

Gdzie tamta rozmowa mija się z rzeczywistością (błędy i pułapki)

    Mieszanie nazw i API: w zrzutach pojawiają się skróty/założenia, które trzeba zweryfikować w kodzie (np. preferences: flash_write_interval: 60min, restore_value: no, lvgl: buffer_size: 100% oraz nazwy opcji CONFIG_SPIRAM_* w sdkconfig_options — w ESP-IDF nazwy i zależności potrafią się różnić między wersjami, a część flag potrafi nie przejść walidacji lub pogorszyć stabilność).
    1Esj4jOu.jpg+ 5

    Wyłączenie coredump do Flasha (CONFIG_ESP_COREDUMP_ENABLE_TO_NONE): chroni sektory Flash przed zapisem zrzutu, ale na aucie utrudnia diagnostykę twardych restartów — lepiej traktować to jako świadomy kompromis testowy, nie domyślny odruch.
    l18ycys-.jpg+ 2

    Stosy FreeRTOS i Wi-Fi/lwIP w PSRAM: wrzucanie wszystkiego do zewnętrznej pamięci bywa ryzykowne przy przerwaniach, wybudzaniu i timingach magistrali; najpierw należy sprawdzić realne zużycie SRAM.
    EJ2YVqGn.jpg+ 1

Plan audytu Twoich plików (krok po kroku)

    1.

    Konfiguracja bazowa (laguna-jc3248w535.yaml): zweryfikować sekcję esp32 / framework (ESP-IDF), psram, preferences oraz ewentualne sdkconfig_options.
    2.

    Zmienne i trwałość (cockpit_sensors.yaml, power_manager.yaml, sniffer_logic.yaml, dev_logic.yaml): oddzielić telemetrię ulotną od ustawień użytkownika, sprawdzić restore_value i miejsca wywołań nvs_* / preferences.
    3.

    Duże obiekty i C++ (can_analyzer.h, screenshot_bmp.h, default_settings.h): znaleźć statyczne tablice i bufory w DRAM/SRAM, ocenić, które można przenieść do PSRAM, a które muszą zostać w pamięci wewnętrznej.
    4.

    LVGL i ekran (cockpit_ui.yaml, cockpit_logic.yaml): dopasować bufory rysowania do możliwości sterownika wyświetlacza i aktualnej wersji komponentu, bez kopiowania „gotowców” z innych wątków.
    cockpit_logic.yaml+ 2

Wrzuć laguna-jc3248w535.yaml i listę plików z packages/ do audytu
Tak
laguna-…248w535.yaml

krok 1

W laguna-jc3248w535.yaml baza pod PSRAM i LVGL stoi już na sensownych fundamentach, ale jest kilka miejsc do doprecyzowania przed przejściem do pakietów i nagłówków C++:
1. PSRAM i ESP-IDF

    Aktywny tryb OPI: masz już psram: mode: octal, speed: 80MHz oraz CONFIG_SPIRAM_MODE_OCT: "y" i CONFIG_SPIRAM_SPEED_80M: "y" w sdkconfig_options.

    Uwaga na duplikat/nadmiarowość opcji: w ESPHome komponent psram sam generuje konfigurację pamięci zewnętrznej dla frameworka ESP-IDF, więc jeśli po aktualizacji IDF/ESPHome pojawią się ostrzeżenia Kconfig, w pierwszej kolejności sprawdź logi sdkconfig, zamiast dopisywać kolejne flagi „na zapas” z tamtego wątku.

    Brak sdkconfig dla coredump: w tym pliku nie ma na razie CONFIG_ESP_COREDUMP_ENABLE_TO_NONE — i dobrze, dopóki nie potwierdzisz w logach, skąd biorą się ewentualne restarty.

2. LVGL i pamięć graficzna

    buffer_size: 100%: w Twojej konfiguracji lvgl ma już buffer_size: 100% (wbrew wcześniejszym obawom z tamtego wątku nie jest to zmyślony parametr, o ile nie koliduje z alokacją przy wybranej rotacji i mipi_spi).

    Kontrola w logach: po starcie warto zweryfikować faktyczny wolny SRAM i PSRAM (np. przez debug lub logi startowe), bo przy dużym buforze LVGL + web_server + esp32_can kluczowe jest, czy wewnętrzny SRAM ma zapas pod DMA i kolejki ramek.

3. NVS, preferences i globals

    Brak jawnej sekcji preferences:: nie ma tu ustawionego flash_write_interval, więc ewentualne zapisy preferences (np. z pakietów) działają na ustawieniach domyślnych ESPHome.

    Global w głównym pliku: last_can_rx (uint32_t, initial_value: '0') nie ma jawnego restore_value, co dla licznika czasu pracy/ramki jest bezpieczne, ale resztę globals trzeba sprawdzić w cockpit_sensors.yaml i pozostałych pakietach.

    on_boot (priorytet -200): przy starcie wywołujesz preload_saved_ids(id(selected_ids)) oraz sync_all_dropdowns — upewnij się w sniffer_logic.yaml, że ten odczyt nie uruchamia przy okazji zapisu/kompresji NVS.

4. Nagłówki C++ w includes:

    default_settings.h, laguna_can_dbc.h, can_analyzer.h i screenshot_bmp.h są wpinane globalnie — to właśnie w dwóch ostatnich najprędzej kryją się duże tablice statyczne/bufory do przeniesienia do PSRAM oraz bezpośrednie wywołania NVS.

laguna-jc3248w535.yaml
Krok 2: wrzuć can_analyzer.h i screenshot_bmp.h (lub cockpit_sensors.yaml)
Tak
dev_logic.yaml
power_manager.yaml
sniffer_logic.yaml
cockpit_sensors.yaml

krok 2

Audyt kroku 2 dla czterech pakietów pokazuje jeden realny kandydat na niepotrzebne zapisy NVS (dtc_pending_nvs), dwa świadome zapisy NVS w trybie serwisowym/sniffera (które są akceptowalne, ale wymagają kontroli) oraz bezpieczny power_manager.yaml.
Co wynika z plików (krok 2)

    cockpit_sensors.yaml: dtc_pending_nvs ma restore_value: true (w ESPHome to równoważnik yes), podczas gdy cała reszta telemetrii (temp_ext, engine_rpm, vehicle_speed, fuel_liters, battery_volt, rheostat_scale, upa_last_rx_ms) nie utrwala się w NVS.
    cockpit_sensors.yaml

    dev_logic.yaml: saved_pid_mask_00 i saved_pid_mask_20 mają restore_value: yes i są nadpisywane w dev_confirm_operator po potwierdzeniu przez operatora — nie ma tu zapisu w pętli on_frame ani interval.
    dev_logic.yaml

    sniffer_logic.yaml: selected_ids ma restore_value: yes i zmienia się tylko przy wyborze slotu lub resecie (on_slot_selected, reset_saved_ids); new_id_discovered i updating_dropdowns mają restore_value: no.
    sniffer_logic.yaml

    power_manager.yaml: display_sleeping ma restore_value: no, a wejście w deep_sleep nie wywołuje ręcznego zrzutu preferences, więc nie dokłada dodatkowej pętli zapisu przy wybudzeniach.
    power_manager.yaml

Co warto zmienić teraz (najmniejszym kosztem)

    1.

    dtc_pending_nvs w cockpit_sensors.yaml: jeśli flaga oczekującego błędu nie musi przetrwać odłączenia zasilania (albo ma być odświeżana przez UDS po starcie/zatrzymaniu), zmień restore_value: true na restore_value: no (albo usuń ten wiersz), żeby nie generować zbędnego zapisu przy zmianie statusu DTC.
    cockpit_sensors.yaml
    2.

    Sprawdzenie dev_confirm_operator: w dev_logic.yaml przypisanie saved_pid_mask_* następuje tylko na kliknięcie potwierdzenia, ale upewnij się, że nie klikasz go wielokrotnie bez zmiany maski (ESPHome i tak filtruje część duplikatów przez preferences, ale jawny warunek if (id(saved_pid_mask_00) != id(dev_pid_mask_00)) jest czytelniejszy).
    dev_logic.yaml
    3.

    Brak twardych „bomb NVS” w interval: żadna z pętli 50ms, 150ms, 200ms ani 1s w tych plikach nie dotyka bezpośrednio NVS.
    dev_logic.yaml+ 3

Weryfikacja: po zmianie restore_value w cockpit_sensors.yaml uruchom esphome config / kompilację i w logach startowych sprawdź, czy nie ma błędów walidacji schematu.
cockpit_sensors.yaml
Krok 3: wrzuć can_analyzer.h i screenshot_bmp.h do audytu PSRAM
Tak
H
can_analyzer.h
H
default_settings.h
H
screenshot_bmp.h

krok 3

Audyt kroku 3 pokazuje, że screenshot_bmp.h ma już poprawnie przeniesione duże bufory do PSRAM, default_settings.h nie zużywa pamięci runtime, a głównym punktem uwagi w can_analyzer.h jest dynamiczna mapa std::map poza PSRAM (oraz kilka ryzyk współbieżności przy zrzutach BMP).
Wnioski z plików (krok 3)

    screenshot_bmp.h — PSRAM OK, ryzyko wyścigu: cap_fb oraz row_buf są alokowane przez heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) i zwalniane przez heap_caps_free, ale globalne cap_fb, cap_w, cap_h i orig_flush_cb nie mają ochrony przed równoczesnymi żądaniami HTTP.
    screenshot_bmp.h

    can_analyzer.h — brak NVS, uwaga na std::map: nie ma tu żadnych zapisów do NVS/Flash, lecz can_db (std::map<uint32_t, CanSlotData>) alokuje węzły domyślnym alokatorem (poza PSRAM), a seen_id_bits (256 B) oraz siatki cell_box / cell_lbl są na tyle małe, że mogą zostać w SRAM.
    can_analyzer.h

    default_settings.h — neutralny: zawiera wyłącznie stałe constexpr i funkcje inline, więc nie generuje narzutu na SRAM/PSRAM ani zapisów NVS.
    default_settings.h

Rekomendowane poprawki (od najmniej inwazyjnych)

    1.

    Zabezpieczenie /screenshot.bmp przed wyścigiem: dodaj prosty mutex (lub flagę zajętości capture_in_progress) wokół handle_screenshot_bmp, aby dwa równoległe pobrania nie nadpisały cap_fb ani nie wywołały podwójnego heap_caps_free.
    screenshot_bmp.h
    2.

    Ograniczenie alokacji w can_analyzer.h: przy skanowaniu magistrali w tle (discover_id_only) mapa can_db rośnie dynamicznie dla każdego nowego ID; jeśli zależy Ci na przewidywalnym zużyciu SRAM, rozważ albo własny alokator SPIRAM dla std::map, albo stałą tablicę/limit wpisów.
    can_analyzer.h
    3.

    Weryfikacja w logach: po wgraniu sprawdź w logach startowych brak błędów alokacji heap_caps_malloc oraz monitoruj wolny INTERNAL i SPIRAM heap przy włączonym serwerze BMP.

Chcesz gotowy patch mutexa dla screenshot_bmp.h albo podsumowanie całego audytu?
Tak
cockpit_logic.yaml
cockpit_ui.yaml

krok 4

Audyt kroku 4 (cockpit_logic_2.yaml i cockpit_ui_2.yaml) zamyka przegląd warstwy głównego ekranu — oba pliki są czyste pod kątem NVS i alokacji, a wcięcie w fuel_card jest już poprawione.
cockpit_logic.yaml+ 1
Co wynika z plików (krok 4)

    cockpit_ui_2.yaml: poprawione wcięcie fuel_label (brak nadmiarowej spacji rozbijającej listę widgets:), zachowana nowa kolejność ikon (pill_cruise na dole lewej kolumny oraz clutch → doors → T/L → light_mode → dtc_pending_badge na dole) i brak alokacji poza LVGL.
    cockpit_ui.yaml

    cockpit_logic_2.yaml: pętle 33ms, 100ms, 200ms i 500ms nie wykonują zapisów NVS ani alokacji na stercie; ramka 0x5EE ma już liniowe mapowanie reostatu (0.0f..1.0f), a fuel_card ukrywa fuel_unit_label poza trybem 0 (val_x = -8 dla L, 0 dla pozostałych trybów).
    cockpit_logic.yaml

    Jedyny ślad NVS w tym kroku: obsługa 0x7E8 ustawia w pamięci dtc_pending_nvs, więc realny koszt zapisu do Flasha zależy wyłącznie od tego, czy w cockpit_sensors.yaml zostawisz restore_value: true dla tej flagi.
    cockpit_sensors.yaml+ 1

Domknięcie całego audytu (wnioski końcowe)

    1.

    NVS / Flash: wyłącz restore_value dla dtc_pending_nvs (jeśli nie musi przetrwać odcięcia zasilania) i trzymaj się zasady: zero nvs_commit() / zapisów w pętlach CAN.
    sniffer_logic.yaml+ 2
    2.

    PSRAM / SRAM: zostaw psram: mode: octal, speed: 80MHz oraz heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) w screenshot_bmp.h, ale dodaj ochronę przed równoległym wywołaniem /screenshot.bmp i oceń zużycie pamięci przez can_db (std::map) w logach.
    laguna-jc3248w535.yaml+ 2
    3.

    Konfiguracja ESP-IDF: nie dopisuj w ciemno flag z zewnętrznego wątku (szczególnie CONFIG_ESP_COREDUMP_ENABLE_TO_NONE ani agresywnego przenoszenia stosów/Wi-Fi do PSRAM), dopóki nie potwierdzisz zapasu SRAM w logach na żywym układzie.
    l18ycys-.jpg+ 3

Chcesz przygotować krótki zestaw docelowych poprawek (NVS + mutex BMP)?
Tak

chcę wprowadzić wszystkie wymagane i celowe zmiany

Poniżej masz kompletny zestaw docelowych, celowych zmian wynikających z całego audytu — bez zbędnego dokładania niezweryfikowanych flag sdkconfig_options, ale z pełnym zabezpieczeniem NVS, ochroną przed wyścigiem w serwerze BMP i porządną konfiguracją pamięci.
1. laguna-jc3248w535.yaml — ochrona NVS podczas jazdy (preferences:)

Dodaj na poziomie głównym pliku sekcję preferences, aby ograniczyć ewentualne cykliczne zapisy do Flasha podczas normalnej jazdy:
YAML
Tree
Kod

preferences:
  flash_write_interval: 60min

(Sekcję psram: mode: octal, speed: 80MHz oraz lvgl: buffer_size: 100% zostawiamy bez zmian — są już poprawne.)
laguna-jc3248w535.yaml
2. packages/cockpit_sensors.yaml — wyłączenie zbędnego utrwalania dtc_pending_nvs

Skoro moduł i tak odpytuje ECU przez UDS po starcie oraz po zgaszeniu silnika, zmiana flagi oczekującego błędu nie musi generować zapisu do Flasha:
YAML
Tree
Kod

  - id: dtc_pending_nvs
    type: bool
    restore_value: no
    initial_value: 'false'

(Jeśli jednak chcesz, aby ikonka błędu świeciła się zaraz po włączeniu zapłonu przed odpowiedzią z 0x7E8, zostaw restore_value: true — w praktyce zapis nastąpi tylko przy realnej zmianie stanu błędu.)
3. packages/dev_logic.yaml — jawny warunek przed zapisem maski PID-ów

W skrypcie dev_confirm_operator dodaj porównanie, aby saved_pid_mask_00 / saved_pid_mask_20 były nadpisywane wyłącznie wtedy, gdy nowa maska faktycznie różni się od zapisanej:
dev_logic.yaml
YAML
Tree
Kod

  - id: dev_confirm_operator
    then:
      - lambda: |-
          if (id(dev_pid_got_00) && id(saved_pid_mask_00) != id(dev_pid_mask_00)) {
            id(saved_pid_mask_00) = id(dev_pid_mask_00);
          }
          if (id(dev_pid_got_20) && id(saved_pid_mask_20) != id(dev_pid_mask_20)) {
            id(saved_pid_mask_20) = id(dev_pid_mask_20);
          }

4. screenshot_bmp.h — mutex chroniący przed wyścigiem i podwójnym free

Dodaj flagę cap_in_progress oraz mutex FreeRTOS w handle_screenshot_bmp, aby równoległe żądania HTTP (np. odświeżanie przeglądarki podczas pobierania zrzutu) nie nadpisały cap_fb ani nie wywołały podwójnego heap_caps_free:
screenshot_bmp.h
C++

static SemaphoreHandle_t cap_mutex = nullptr;

static esp_err_t handle_screenshot_bmp(httpd_req_t *req) {
  lv_display_t *disp = lv_display_get_default();
  if (!disp) {
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  if (cap_mutex == nullptr) {
    cap_mutex = xSemaphoreCreateMutex();
  }
  if (cap_mutex == nullptr || xSemaphoreTake(cap_mutex, pdMS_TO_TICKS(1500)) != pdTRUE) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    httpd_resp_sendstr(req, "Capture in progress");
    return ESP_FAIL;
  }

  if (cap_done_sem == nullptr) {
    cap_done_sem = xSemaphoreCreateBinary();
  }

  uint32_t w = (uint32_t)lv_display_get_horizontal_resolution(disp);
  uint32_t h = (uint32_t)lv_display_get_vertical_resolution(disp);
  cap_w = w;
  cap_h = h;
  cap_fb = (uint16_t *)heap_caps_malloc(w * h * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!cap_fb) {
    xSemaphoreGive(cap_mutex);
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }
  memset(cap_fb, 0, w * h * sizeof(uint16_t));

  // Request capture on main LVGL thread and wait up to 1000ms
  xSemaphoreTake(cap_done_sem, 0);
  cap_requested = true;
  if (xSemaphoreTake(cap_done_sem, pdMS_TO_TICKS(1000)) != pdTRUE) {
    cap_requested = false;
    heap_caps_free(cap_fb);
    cap_fb = nullptr;
    xSemaphoreGive(cap_mutex);
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  // ... (reszta wysyłania nagłówka BMP i chunków bez zmian) ...

  httpd_resp_send_chunk(req, nullptr, 0);
  heap_caps_free(cap_fb);
  cap_fb = nullptr;
  xSemaphoreGive(cap_mutex);
  return ESP_OK;
}

5. Weryfikacja po wdrożeniu

Po zapisaniu zmian i skompilowaniu sprawdź w logach startowych:

    czy ESP-IDF poprawnie zgłasza pełne 8192 KB PSRAM,

    czy handle_screenshot_bmp przy szybkim odświeżaniu strony w przeglądarce zwraca poprawny obraz (albo 503 zamiast crasha/panic).

krok 1, podaj większy kontekst i prawidłowe wcięcia

W laguna-jc3248w535.yaml sekcja preferences: jest komponentem najwyższego poziomu (0 spacji wcięcia), więc najlepiej wstawić ją tuż obok psram: / logger::
laguna-jc3248w535.yaml
YAML

esp32:
  board: esp32-s3-devkitc-1
  variant: esp32s3
  cpu_frequency: 240MHZ
  framework:
    type: esp-idf
    advanced:
      flash_chip: boya
    sdkconfig_options:
      CONFIG_SPIRAM_MODE_OCT: "y"
      CONFIG_SPIRAM_SPEED_80M: "y"

psram:
  mode: octal
  speed: 80MHz

preferences:
  flash_write_interval: 60min

logger:
  level: INFO
```[cite: 11]

### Na co zwrócić uwagę przy wklejaniu
* Brak wcięcia przed `preferences:` (musi być na tym samym poziomie co `esp32:`, `psram:` i `logger:`)[cite: 11].
* Dokładnie 2 spacje przed `flash_write_interval: 60min`.
* Po zapisaniu uruchom `esphome config laguna-jc3248w535.yaml`, żeby potwierdzić, że schemat ESPHome w tej wersji akceptuje `flash_write_interval: 60min` bez ostrzeżeń.

czy 60 min to ok? jeśli najcześciej dojeżdzam do pracy okolo 5min, raz czy dwa razy w tygodniu jadę około 2h

Tak, flash_write_interval: 60min jest jak najbardziej w porządku — a przy Twoim profilu jazdy (krótkie dojazdy po ~5 minut plus 1–2 trasy po ~2 godziny w tygodniu) jest wręcz optymalne.
Dlaczego to działa dobrze w Twoim przypadku

    Krótkie trasy (5 min): po 5 minutach od ruszenia układ nie wywoła jeszcze interwału 60min, więc w trakcie samej jazdy nie będzie żadnych okresowych zapisów do Flasha. Jeśli w ogóle coś zmieniłeś w ustawieniach (np. sloty w snifferze), zapisze się to przy wejściu w deep_sleep po zgaszeniu silnika — tylko wtedy, gdy faktycznie nastąpiła zmiana.

    Dłuższe trasy (2 h): przez 2 godziny zegar 60min pozwoli na maksymalnie 1–2 automatyczne sprawdzenia, zamiast zapisywać co minutę. A jeśli nic nie zostało zmodyfikowane (bo telemetria nie ma restore_value: true), fizyczny zapis do NVS i tak zostanie pominięty.

    Brak ryzyka utraty ważnych danych: wszystkie Twoje ustawienia utrwalane (selected_ids, saved_pid_mask_00, saved_pid_mask_20) zmieniasz wyłącznie ręcznie w trybie serwisowym/sniffera, a nie w trakcie codziennego dojazdu do pracy.

Kiedy warto byłoby to zmienić?

    Gdybyś ustawił flash_write_interval: 60min, a zdarzało Ci się zmienić slot w snifferze i natychmiast (bez czekania 5 min na deep_sleep) odłączyć zasilanie z kostki — wtedy zmiana mogłaby się nie zdążyć zapisać.

    Przy normalnym gaszeniu auta (gdzie układ po 300 s bezczynności CAN wchodzi w deep_sleep i zrzuca oczekujące zmiany preferences) 60min w pełni chroni Flash i zachowuje pełną spójność ustawień.

Chcesz przejść do kroku 2 i 3 (dtc_pending_nvs oraz mutex w screenshot_bmp.h)?
Tak

punkt 2, zostawiam na true w przypadku DTC

Zostawiasz dtc_pending_nvs z restore_value: true w packages/cockpit_sensors.yaml — w tym pliku nie wprowadzasz żadnych zmian.
cockpit_sensors.yaml

Przy ustawieniu flash_write_interval: 60min w głównym pliku ten kompromis jest bezpieczny: ikonka oczekującego błędu ECU przetrwa odłączenie zasilania, a fizyczny zapis do NVS i tak nie będzie się mielić w pętlach CAN.
sniffer_logic.yaml+ 2

Weryfikacja: w packages/cockpit_sensors.yaml wiersz dtc_pending_nvs nadal ma restore_value: true, a esphome config przechodzi bez ostrzeżeń.
cockpit_sensors.yaml
Chcesz teraz przejść do kroku 3 (warunek w dev_logic.yaml i mutex w screenshot_bmp.h)?
Tak

2gi właśnie załatwiliśmy, teraz 3

W packages/dev_logic.yaml krok 3 polega na dodaniu warunku porównania w skrypcie dev_confirm_operator, aby nadpisywać saved_pid_mask_00 i saved_pid_mask_20 tylko wtedy, gdy nowa maska faktycznie różni się od zapisanej.
dev_logic.yaml
Docelowy blok w packages/dev_logic.yaml
YAML

  - id: dev_confirm_operator
    then:
      - lambda: |-
          if (id(dev_pid_got_00) && id(saved_pid_mask_00) != id(dev_pid_mask_00)) {
            id(saved_pid_mask_00) = id(dev_pid_mask_00);
          }
          if (id(dev_pid_got_20) && id(saved_pid_mask_20) != id(dev_pid_mask_20)) {
            id(saved_pid_mask_20) = id(dev_pid_mask_20);
          }

          const char *cur_txt = lv_label_get_text(id(dev_console_lbl));
          if (cur_txt != nullptr) {
            ESP_LOGI("DEV_TEST", "CONFIRMED:\n%s", cur_txt);
            id(dev_web_report).publish_state(std::string(cur_txt));
          }
          id(dev_running) = false;
          lv_label_set_text(id(dev_status_badge), "SAVED TO NVS");
          lv_obj_set_style_text_color(id(dev_status_badge), lv_color_hex(0x3FB950), 0);
          id(dev_test_idx) = (id(dev_test_idx) + 1) % 6;
      - script.execute: dev_init_test
```[cite: 12]

### Na co zwrócić uwagę i jak to zweryfikować
* **Zachowaj wcięcia i brak zmian w logowaniu/raporcie:** reszta lambdy (`ESP_LOGI`, `dev_web_report`, przejście do `dev_init_test`) zostaje bez zmian[cite: 12].
* **Weryfikacja:** uruchom walidację lub kompilację ESPHome (`esphome config` / `esphome compile`), a po wgraniu w ekranie `DEV [1/6]` potwierdź dwa razy tę samą maskę PID — nie powinno być błędu kompilacji ani zbędnego oznaczania masek do zapisu.

<FollowUp label="Chcesz przejść do kroku 4 (mutex dla /screenshot.bmp w screenshot_bmp.h)?" query="Pokaż pełny blok z mutexem dla handle_screenshot_bmp w screenshot_bmp.h."/>

krok 4, podaj szerszy kontekst

W screenshot_bmp.h krok 4 dodaje mutex FreeRTOS wokół handle_screenshot_bmp, aby dwa równoległe żądania /screenshot.bmp nie nadpisały cap_fb ani nie wywołały podwójnego heap_caps_free (przy zachowaniu alokacji w PSRAM i pętli wysyłania wierszy BMP).
Docelowy kontekst w screenshot_bmp.h
C++

static uint16_t *cap_fb = nullptr;
static uint32_t cap_w = 0;
static uint32_t cap_h = 0;
static volatile bool cap_requested = false;
static SemaphoreHandle_t cap_done_sem = nullptr;
static SemaphoreHandle_t cap_mutex = nullptr;
static lv_display_flush_cb_t orig_flush_cb = nullptr;

// ... capture_flush_cb() oraz service_bmp_screenshot_capture() bez zmian ...

static esp_err_t handle_screenshot_bmp(httpd_req_t *req) {
  lv_display_t *disp = lv_display_get_default();
  if (!disp) {
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  if (cap_mutex == nullptr) {
    cap_mutex = xSemaphoreCreateMutex();
  }
  if (cap_mutex == nullptr || xSemaphoreTake(cap_mutex, pdMS_TO_TICKS(1500)) != pdTRUE) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    httpd_resp_sendstr(req, "Capture in progress");
    return ESP_FAIL;
  }

  if (cap_done_sem == nullptr) {
    cap_done_sem = xSemaphoreCreateBinary();
  }

  uint32_t w = (uint32_t)lv_display_get_horizontal_resolution(disp);
  uint32_t h = (uint32_t)lv_display_get_vertical_resolution(disp);
  cap_w = w;
  cap_h = h;
  cap_fb = (uint16_t *)heap_caps_malloc(w * h * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!cap_fb) {
    xSemaphoreGive(cap_mutex);
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }
  memset(cap_fb, 0, w * h * sizeof(uint16_t));

  // Request capture on main LVGL thread and wait up to 1000ms
  xSemaphoreTake(cap_done_sem, 0);
  cap_requested = true;
  if (xSemaphoreTake(cap_done_sem, pdMS_TO_TICKS(1000)) != pdTRUE) {
    cap_requested = false;
    heap_caps_free(cap_fb);
    cap_fb = nullptr;
    xSemaphoreGive(cap_mutex);
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  uint32_t row_bytes = (w * 3 + 3) & ~3U;
  uint32_t img_size = row_bytes * h;
  uint32_t file_size = 54 + img_size;

  uint8_t header[54] = {0};
  header[0] = 'B';
  header[1] = 'M';
  header[2] = file_size & 0xFF;
  header[3] = (file_size >> 8) & 0xFF;
  header[4] = (file_size >> 16) & 0xFF;
  header[5] = (file_size >> 24) & 0xFF;
  header[10] = 54;
  header[14] = 40;
  header[18] = w & 0xFF;
  header[19] = (w >> 8) & 0xFF;
  header[22] = h & 0xFF;
  header[23] = (h >> 8) & 0xFF;
  header[26] = 1;
  header[28] = 24;
  header[34] = img_size & 0xFF;
  header[35] = (img_size >> 8) & 0xFF;
  header[36] = (img_size >> 16) & 0xFF;
  header[37] = (img_size >> 24) & 0xFF;

  httpd_resp_set_type(req, "image/bmp");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_send_chunk(req, (const char *)header, 54);

  uint8_t *row_buf = (uint8_t *)heap_caps_malloc(row_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (row_buf) {
    memset(row_buf, 0, row_bytes);
    for (int y = (int)h - 1; y >= 0; y--) {
      const uint16_t *src = &cap_fb[y * w];
      for (uint32_t x = 0; x < w; x++) {
        uint16_t c = src[x];
        c = (uint16_t)((c >> 8) | (c << 8));
        uint8_t r = ((c >> 11) & 0x1F) * 255 / 31;
        uint8_t g = ((c >> 5) & 0x3F) * 255 / 63;
        uint8_t b = (c & 0x1F) * 255 / 31;
        row_buf[x * 3 + 0] = b;
        row_buf[x * 3 + 1] = g;
        row_buf[x * 3 + 2] = r;
      }
      httpd_resp_send_chunk(req, (const char *)row_buf, row_bytes);
    }
    heap_caps_free(row_buf);
  }

  httpd_resp_send_chunk(req, nullptr, 0);
  heap_caps_free(cap_fb);
  cap_fb = nullptr;
  xSemaphoreGive(cap_mutex);
  return ESP_OK;
}

Weryfikacja po zmianie

    Kompilacja: uruchom esphome compile laguna-jc3248w535.yaml — brak błędów dotyczących cap_mutex lub xSemaphoreGive.

    Test obciążeniowy: po włączeniu Wi-Fi AP w trybie DEV odświeżaj /screenshot.bmp szybko w 2 kartach przeglądarki; druga karta powinna dostać 503 Service Unavailable albo poczekać i pobrać obraz bez restartu ESP32-S3.

Chcesz teraz podsumować wszystkie wprowadzone zmiany i listę testów?
Tak

rozumiem że końcówka pozostaje bez zmian?

Tak — końcówka handle_screenshot_bmp (wysyłanie wierszy BMP, httpd_resp_send_chunk(req, nullptr, 0), zwolnienie cap_fb i xSemaphoreGive(cap_mutex)) pozostaje bez zmian.
screenshot_bmp.h

Jedyna różnica to zwolnienie mutexa na wszystkich ścieżkach wyjścia z funkcji (również przy błędach heap_caps_malloc lub timeoutu cap_done_sem), żeby nie zablokować na stałe kolejnych zrzutów ekranu. Po zapisaniu pliku sprawdź po prostu kompilację esphome compile laguna-jc3248w535.yaml, czy nie ma ostrzeżeń o nieużytych zmiennych lub braku zwolnienia semafora.
screenshot_bmp.h
Chcesz jeszcze dodać krótką flagę statusu 503 dla równoległych pobrań BMP?
Tak

static httpd_handle_t bmp_httpd = nullptr;

 

inline void start_bmp_screenshot_server() {

  if (bmp_httpd != nullptr) return;

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();

  config.server_port = 8080;

  config.ctrl_port = 32769;

  if (httpd_start(&bmp_httpd, &config) == ESP_OK) {

    httpd_uri_t uri = {

      .uri = "/screenshot.bmp",

      .method = HTTP_GET,

      .handler = handle_screenshot_bmp,

      .user_ctx = nullptr

    };

    httpd_register_uri_handler(bmp_httpd, &uri);

  }

}

 

inline void stop_bmp_screenshot_server() {

  if (bmp_httpd != nullptr) {

    httpd_stop(bmp_httpd);

    bmp_httpd = nullptr;

  }

}

Ten fragment na samym końcu screenshot_bmp.h (bmp_httpd, start_bmp_screenshot_server() oraz stop_bmp_screenshot_server()) zostaje bez zmian — nie wymaga modyfikacji pod kątem mutexa ani alokacji w PSRAM.
screenshot_bmp.h
Szybka uwaga operacyjna

    Kolejność przy wyłączaniu Wi-Fi / Deep Sleep: stop_bmp_screenshot_server() zamyka instancję httpd na porcie 8080 i zeruje bmp_httpd, co dobrze współgra z wcześniejszym zwolnieniem cap_mutex w handle_screenshot_bmp (nie ma wiszącego uchwytu serwera).
    screenshot_bmp.h

    Weryfikacja: po wklejeniu pełnego pliku uruchom kompilację ESPHome i sprawdź, czy nie ma ostrzeżeń o nieużywanych funkcjach start_bmp_screenshot_server / stop_bmp_screenshot_server.

Chcesz teraz podsumować wszystkie zmiany z audytu NVS i PSRAM?
Tak

Connected to ESP32-S3 on COM16:

Chip type:          ESP32-S3 (QFN56) (revision v0.2)

Features:           Wi-Fi, BT 5 (LE), Dual Core + LP Core, 240MHz, Embedded PSRAM 8MB (AP_3v3)

Crystal frequency:  40MHz

USB mode:           USB-Serial/JTAG

MAC:                28:84:85:53:aa:2c

 

Stub flasher running.

Changing baud rate to 460800...

Changed.

 

Configuring flash size...

Auto-detected flash size: 16MB

Flash parameters set to 0x024f.

SHA digest in image updated.

Flash will be erased from 0x00000000 to 0x00134fff...

Compressed 1262736 bytes to 819224...

Wrote 1262736 bytes (819224 compressed) at 0x00000000 in 6.0 seconds (1690.1 kbit/s).

Hash of data verified.

 

Hard resetting via RTS pin...

INFO Successfully uploaded program.

INFO Starting log output from COM16 with baud rate 115200

[21:12:15.401]I (236) esp_image: segment 3: paddr=0011f580 vaddr=3fc99d04 size[I][logger:159]: Log initialized

[21:12:15.895][I][app:077]: Running through setup()

[21:12:15.896][I][i2c:301]: Performing bus recovery

[21:12:15.900][D][spi_device:402]: mode 0, data_rate 40000kHz

[21:12:15.902][D][display.mipi_spi:165]: Delay 10ms

[21:12:15.912][D][display.mipi_spi:233]: Command BB, length 8, bytes 00:00:00:00:00:00:5A:A5

[21:12:15.912][D][display.mipi_spi:233]: Command C1, length 1, bytes 33

[21:12:15.913][D][display.mipi_spi:233]: Command BB, length 8, bytes 00:00:00:00:00:00:00:00

[21:12:15.913][D][display.mipi_spi:233]: Command 3A, length 1, bytes 55

[21:12:15.913][D][display.mipi_spi:233]: Command 20, length 0, bytes

[21:12:15.913][D][display.mipi_spi:165]: Delay 108ms

[21:12:16.023][D][display.mipi_spi:233]: Command 11, length 0, bytes

[21:12:16.023][D][display.mipi_spi:165]: Delay 10ms

[21:12:16.033][D][display.mipi_spi:233]: Command 29, length 0, bytes

[21:12:16.033][D][display.mipi_spi:165]: Delay 10ms

[21:12:16.044][D][display.mipi_spi:233]: Command 20, length 0, bytes

[21:12:16.045][D][display.mipi_spi:310]: Setting MADCTL for rotation 0, value 0

[21:12:16.045][D][display.mipi_spi:233]: Command 36, length 1, bytes 00

[21:12:16.045][C][component:164]: Setup display took 144ms

[21:12:16.063][D][touchscreen:016]: Attach Touch Interrupt

[21:12:16.063][D][lvgl:805]: Setting resolution to 480 x 320 (rotation 270)

[21:12:16.238][C][component:164]: Setup lvgl took 175ms

[21:12:16.243][D][deep_sleep:029]: Not scheduling; no run duration configured

[21:12:16.244][I][app:134]: setup() finished successfully!

[21:12:16.244][W][touchscreen:032]: Touch Polling Stopped. You can safely remove the 'update_interval:' variable from the YAML file.

[21:12:16.667][W][component:447]: lvgl took a long time for an operation (420 ms), max is 50 ms

[21:12:16.668][I][app:167]: ESPHome version 2026.12.2 compiled on 2026-12-23 21:09:42 +0100

[21:12:16.668][I][app:174]: ESP32 Chip: ESP32-S3 rev0.2, 2 core(s)

[21:12:16.668][C][logger:410]: Logger:

[21:12:16.668][C][logger:410]:   Max Level: DEBUG

[21:12:16.668][C][logger:410]:   Initial Level: DEBUG

[21:12:16.668][C][logger:417]:   Log Baud Rate: 115200

[21:12:16.668][C][logger:417]:   Hardware UART: USB_SERIAL_JTAG

[21:12:16.668][C][logger:426]:   Task Log Buffer Size: 768 bytes

[21:12:17.052][W][component:447]: a scheduled task took a long time for an operation (383 ms), max is 50 ms

[21:12:17.153][C][i2c:174]: I2C Bus:

[21:12:17.154][C][i2c:175]:   SDA Pin: GPIO4

[21:12:17.154][C][i2c:175]:   SCL Pin: GPIO8

[21:12:17.154][C][i2c:175]:   Frequency: 50000 Hz

[21:12:17.154][C][i2c:191]:   Recovery: bus successfully recovered

[21:12:17.246][C][spi:066]: SPI bus:

[21:12:17.246][C][spi:184]:   CLK Pin: GPIO47

[21:12:17.247][C][spi:184]:   SDI Pin:

[21:12:17.247][C][spi:184]:   SDO Pin:

[21:12:17.247][C][spi:071]:   Data pin 0: GPIO21

[21:12:17.247][C][spi:071]:   Data pin 1: GPIO48

[21:12:17.247][C][spi:071]:   Data pin 2: GPIO40

[21:12:17.247][C][spi:071]:   Data pin 3: GPIO39

[21:12:17.247][C][spi:077]:   Using HW SPI: SPI2_HOST

[21:12:17.355][C][canbus:021]: config standard id=0x7e0

[21:12:17.371][C][template.sensor:017]: Template Sensor 'Laguna Vehicle Speed'

[21:12:17.371][C][template.sensor:017]:   State Class: ''

[21:12:17.371][C][template.sensor:017]:   Unit of Measurement: 'km/h'

[21:12:17.371][C][template.sensor:017]:   Accuracy Decimals: 0

[21:12:17.371][C][template.sensor:214]:   Icon: 'mdi:speedometer'

[21:12:17.371][C][template.sensor:368]:   Update Interval: 0.500s

[21:12:17.464][C][template.sensor:017]: Template Sensor 'Laguna Engine RPM'

[21:12:17.464][C][template.sensor:017]:   State Class: ''

[21:12:17.464][C][template.sensor:017]:   Unit of Measurement: 'RPM'

[21:12:17.464][C][template.sensor:017]:   Accuracy Decimals: 0

[21:12:17.464][C][template.sensor:214]:   Icon: 'mdi:engine'

[21:12:17.464][C][template.sensor:368]:   Update Interval: 0.500s

[21:12:17.480][C][template.sensor:017]: Template Sensor 'Laguna Current Gear'

[21:12:17.480][C][template.sensor:017]:   State Class: ''

[21:12:17.480][C][template.sensor:017]:   Unit of Measurement: ''

[21:12:17.480][C][template.sensor:017]:   Accuracy Decimals: 0

[21:12:17.480][C][template.sensor:214]:   Icon: 'mdi:car-shift-pattern'

[21:12:17.480][C][template.sensor:368]:   Update Interval: 0.100s

[21:12:17.554][C][template.text_sensor:206]: Template Sensor 'Dev Console Report'

[21:12:17.556][C][ledc.output:269]: Output:

[21:12:17.556][C][ledc.output:269]:   Channel: 0

[21:12:17.556][C][ledc.output:269]:   PWM Frequency: 1000.0 Hz

[21:12:17.556][C][ledc.output:269]:   Phase angle: 0.0°

[21:12:17.556][C][ledc.output:269]:   Bit depth: 14

[21:12:17.556][C][ledc.output:184]:   Pin GPIO1

[21:12:17.722][C][light:106]: Light 'Backlight'

[21:12:17.722][C][light:116]:   Default Transition Length: 0.5s

[21:12:17.722][C][light:116]:   Gamma Correct: 2.80

[21:12:17.802][C][psram:015]: PSRAM:

[21:12:17.802][C][psram:018]:   Available: YES

[21:12:17.803][C][psram:020]:   Size: 8192 KB

[21:12:17.818][C][display.mipi_spi:010]: MIPI_SPI Display

[21:12:17.818][C][display.mipi_spi:010]:   Model: JC3248W535

[21:12:17.818][C][display.mipi_spi:010]:   Width: 320

[21:12:17.818][C][display.mipi_spi:010]:   Height: 480

[21:12:17.818][C][display.mipi_spi:010]:   Swap X/Y: NO

[21:12:17.818][C][display.mipi_spi:010]:   Mirror X: NO

[21:12:17.818][C][display.mipi_spi:010]:   Mirror Y: NO

[21:12:17.818][C][display.mipi_spi:010]:   Hardware rotation: NO

[21:12:17.818][C][display.mipi_spi:010]:   Invert colors: NO

[21:12:17.818][C][display.mipi_spi:010]:   Color order: RGB

[21:12:17.818][C][display.mipi_spi:010]:   Display pixels: 16 bits

[21:12:17.818][C][display.mipi_spi:010]:   Endianness: Big

[21:12:17.818][C][display.mipi_spi:010]:   SPI Mode: 0

[21:12:17.818][C][display.mipi_spi:010]:   SPI Data rate: 40MHz

[21:12:17.818][C][display.mipi_spi:010]:   SPI Bus width: 4

[21:12:17.818][C][display.mipi_spi:184]:   CS Pin: GPIO45

[21:12:17.882][C][ax15231.touchscreen:048]: AXS15231 Touchscreen:

[21:12:17.882][C][ax15231.touchscreen:049]:   Address: 0x3B

[21:12:17.882][C][ax15231.touchscreen:184]:   Interrupt Pin: GPIO3

[21:12:17.882][C][ax15231.touchscreen:184]:   Reset Pin: GPIO41

[21:12:17.882][C][ax15231.touchscreen:052]:   Width: 320

[21:12:17.882][C][ax15231.touchscreen:052]:   Height: 480

[21:12:21.396][C][lvgl:166]: LVGL:

[21:12:21.396][C][lvgl:166]:   Display width/height: 320 x 480

[21:12:21.396][C][lvgl:166]:   Buffer size: 100%

[21:12:21.396][C][lvgl:166]:   Rotation: 270

[21:12:21.396][C][lvgl:166]:   Draw rounding: 8

[21:12:21.396][C][lvgl:182]:   Rotation type: software

[21:12:21.398][C][network:052]: Network:

[21:12:21.398][C][network:052]:   TCP send buffer: 5760 bytes

[21:12:21.406][C][wifi:1817]: WiFi:

[21:12:21.406][C][wifi:1817]:   Local MAC: 28:84:85:53:AA:2C

[21:12:21.406][C][wifi:1817]:   Connected: NO

[21:12:21.406][C][wifi:1823]:   Disabled

[21:12:21.408][C][web_server:340]: Web Server:

[21:12:21.408][C][web_server:340]:   Address: laguna-jc3248w535.local:80

[21:12:21.422][C][mdns:336]: mDNS:

[21:12:21.422][C][mdns:336]:   Hostname: laguna-jc3248w535

[21:12:21.429][C][deep_sleep:073]: Deep sleep:

Wgranie i start na COM16 poszły czysto — brak paniców, resetów ani błędów pamięci, a pełne 8 MB PSRAM oraz bufor LVGL 100% są aktywne.
Co jest OK w logu

    Flash & boot: weryfikacja SHA OK, setup() zakończone, esp32_can (0x7E0), I2C (GPIO4/GPIO8), QSPI (40 MHz), web_server oraz deep_sleep wstały poprawnie.

    PSRAM i LVGL: [C][psram]: Available: YES, Size: 8192 KB, rozdzielczość logiczna 480 x 320 (rotacja 270, programowa), Buffer size: 100%.

Drobiazgi do odnotowania

    Ostrzeżenie touchscreen: Touch Polling Stopped. You can safely remove the 'update_interval:' variable from the YAML file. — jeśli gdzieś w pakietach lub bazie zostało update_interval dla dotyku w trybie przerwań (GPIO3), można je usunąć dla porządku.

    Opóźnienia tuż po starcie: lvgl took a long time (420 ms) oraz scheduled task (383 ms) przy starcie są typowe przy inicjalizacji sceny i run_boot_sweep; jeśli będą wracać w trakcie jazdy, wtedy warto doregulować interwały.

Zostaje Ci już w zasadzie tylko test jasności nocnej w aucie i ewentualnie szybki test równoległego /screenshot.bmp w trybie DEV.

update_interval mam tylko w sekcji display nie w touchscren

To ostrzeżenie z touchscreen nie dotyczy update_interval: w display: — w Twoim laguna-jc3248w535.yaml w display: masz update_interval: never, co jest zupełnie poprawne dla LVGL.
laguna-jc3248w535.yaml

Wpis update_interval dla dotyku najpewniej siedzi w którymś z pakietów *_ui.yaml (np. przy definicji touchscreen lub rozszerzeniu komponentu axs15231 przez !extend) albo jest dopisywany domyślnie przez sam komponent axs15231 w ESPHome 2026.12.2, gdy działa na przerwaniu (interrupt_pin: GPIO3).
laguna-jc3248w535.yaml
Jak to szybko sprawdzić i zamknąć

    1.

    Przeszukaj pozostałe pliki YAML (szczególnie packages/*_ui.yaml i packages/nav_manager.yaml) pod kątem touchscreen lub update_interval — jeśli gdzieś tam jest update_interval: przy dotyku, usuń ten wiersz.
    laguna-jc3248w535.yaml
    2.

    Jeśli nigdzie go nie ma: możesz to potraktować jako niegroźny komunikat informacyjny komponentu (w logu widać, że AXS15231 Touchscreen ma Interrupt Pin: GPIO3 i działa normalnie).
    laguna-jc3248w535.yaml
    3.

    Weryfikacja: po ewentualnym usunięciu wiersza uruchom esphome config laguna-jc3248w535.yaml — ostrzeżenie zniknie tylko wtedy, gdy pochodziło z YAML-a; jeśli pochodzi z wnętrza komponentu, zniknie dopiero przy kolejnej aktualizacji ESPHome.

Chcesz sprawdzić w pozostałych pakietach, czy nie ma tam nadpisania touchscreen?
Tak

display:

  - platform: mipi_spi

    id: main_display

    model: JC3248W535

    spi_id: display_qspi

    cs_pin:

      number: 45

      ignore_strapping_warning: true

    data_rate: 40MHz

    auto_clear_enabled: false

    update_interval: never

Ten blok display: jest już w porządku i nie wymaga zmian — update_interval: never jest tu dokładnie tym, czego oczekuje LVGL.
laguna-jc3248w535.yaml

W logu z COM16 ostrzeżenie [W][touchscreen:032]: Touch Polling Stopped. You can safely remove the 'update_interval:' variable from the YAML file. pochodzi z samego komponentu axs15231 (lub jego wewnętrznego schematu w ESPHome 2026.12.2), który sam wyłącza polling po podpięciu przerwania na GPIO3.
laguna-jc3248w535.yaml
Co z tym zrobić

    1.

    W laguna-jc3248w535.yaml zostaw sekcję display: bez zmian.
    2.

    Jeśli chcesz się upewnić w 100%, uruchom w konsoli wyszukiwanie update_interval po katalogu laguna-jc3248w535/packages/ — jeśli nic nie zwróci, zignoruj to ostrzeżenie (dotyk i przerwanie GPIO3 działają poprawnie).

laguna-jc3248w535.yaml
Chcesz teraz sprawdzić wygenerowany plik sdkconfig lub logi z /screenshot.bmp?
Tak

wróćmy jeszcze do kafelka paliwa (głównego z litrami w baku) skoro to dwucyfrowa wartość to niepotrzebnie jest tak blisko lewej strony kafelka (pozostałe 3 opcje tego kafelka mają wartości odpowiednio wyśrodkowane, tylko litry zbiornika nie) wyrównaj zatem tą dwucyfrową wartość tak jak w kafalkach outside i coolant

Wyrównanie trybu FUEL (litry w baku) do układu z OUTSIDE i COOLANT wymaga zmiany w dwóch miejscach: początkowego pozycjonowania w cockpit_ui.yaml oraz nadpisywania pozycji w pętli 500ms w cockpit_logic.yaml. W kartach ext_temp_card i coolant_temp_card wartość ma align: CENTER, x: 0, y: 3, a jednostka align: RIGHT_MID, x: -6, y: 4.
cockpit_logic.yaml+ 1
1. packages/cockpit_ui.yaml — kafelek fuel_card
YAML

        - obj:
            id: fuel_card
            x: !lambda 'return hud_defaults::CARD_X;'
            y: 236
            width: !lambda 'return hud_defaults::CARD_WIDTH;'
            height: !lambda 'return hud_defaults::CARD_HEIGHT;'
            bg_color: 0x161B22
            border_width: 2
            border_color: 0x8B949E
            radius: !lambda 'return hud_defaults::CARD_RADIUS;'
            pad_all: 0
            on_click:
              - lambda: |-
                  id(fuel_tile_mode) = (id(fuel_tile_mode) + 1) % 4;
            widgets:
              - label:
                  id: fuel_title
                  align: TOP_MID
                  y: 3
                  text_font: font_small
                  text_color: 0x8B949E
                  text: "FUEL"
              - label:
                  id: fuel_icon_label
                  align: LEFT_MID
                  x: 2
                  y: 2
                  text_font: font_tile_icons
                  text_color: 0x484F58
                  text: "\U000F0298"
              - label:
                  id: fuel_label
                  align: CENTER
                  x: 0
                  y: 3
                  text_align: CENTER
                  text_font: font_card_val
                  text_color: 0xF0F6FC
                  text: "--"
              - label:
                  id: fuel_unit_label
                  align: RIGHT_MID
                  x: -6
                  y: 4
                  text_font: font_small
                  text_color: !lambda 'return lv_color_hex(hud_defaults::UNIT_TEXT_COLOR);'
                  text: "L"
              - label:
                  id: fuel_warn_label
                  align: BOTTOM_MID
                  y: -2
                  text_font: font_tiny
                  text_color: 0x8B949E
                  text: ""

cockpit_logic.yaml+ 1
2. packages/cockpit_logic.yaml — logika trybu 0 (FUEL)

W pętli 500ms zmień val_x = 0 dla mode == 0 oraz lv_obj_set_pos(id(fuel_label), val_x, 3); (aby nie cofało wartości na y: 0 i x: -8 przy każdym odświeżeniu):
cockpit_logic.yaml
C++

                  if (mode == 0) {
                    title_txt = "FUEL";
                    unit_txt = "L";
                    show_unit = true;
                    val_x = 0;
                    if (id(fuel_liters) >= 0.0f) snprintf(val_buf, sizeof(val_buf), "%.0f", id(fuel_liters));
                    else snprintf(val_buf, sizeof(val_buf), "--");
                    sub_txt = low_f ? "LOW FUEL" : "TANK";
                  } else if (mode == 1) {
                    title_txt = "INST";
                    unit_txt = "";
                    val_x = 0;
                    if (spd_now < 5) snprintf(val_buf, sizeof(val_buf), "--.-");
                    else if (fuel_cut) snprintf(val_buf, sizeof(val_buf), "00.0");
                    else snprintf(val_buf, sizeof(val_buf), "%.1f", smooth_inst_l100);
                    sub_txt = low_f ? "LOW FUEL" : "L/100km";
                  } else if (mode == 2) {
                    title_txt = "AVG";
                    unit_txt = "";
                    val_x = 0;
                    if (id(fuel_avg_l100) >= 0.0f) snprintf(val_buf, sizeof(val_buf), "%.1f", id(fuel_avg_l100));
                    else snprintf(val_buf, sizeof(val_buf), "--.-");
                    sub_txt = low_f ? "LOW FUEL" : "L/100km";
                  } else {
                    title_txt = "RANGE";
                    unit_txt = "";
                    val_x = 0;
                    if (id(fuel_range_km) >= 0) snprintf(val_buf, sizeof(val_buf), "%d", id(fuel_range_km));
                    else snprintf(val_buf, sizeof(val_buf), "---");
                    sub_txt = low_f ? "LOW FUEL" : "km";
                  }

                  lv_obj_set_pos(id(fuel_label), val_x, 3);
                  lv_obj_set_hidden(id(fuel_unit_label), !show_unit);

cockpit_logic.yaml
Weryfikacja po wgraniu

    Przełącz kafelek FUEL przez wszystkie 4 tryby (FUEL → INST → AVG → RANGE) i sprawdź, czy dwucyfrowa liczba litrów nie zahacza o literę L po prawej ani o ikonę dystrybutora po lewej.
    cockpit_logic.yaml+ 1

    Jeśli przy 2-cyfrowej wartości litra L będzie zbyt blisko prawej krawędzi, zostaw fuel_label na x: -3 lub x: 0 i skoryguj tylko fuel_unit_label (x: -4), bez ruszania OUTSIDE i COOLANT.
    cockpit_logic.yaml+ 1

Chcesz jeszcze dopasować lekko X dla litery L albo sprawdzić zrzut BMP?
Tak

jest OK

Super, to zamyka cały pakiet zmian w tym wątku — od ochrony NVS i mutexa BMP, przez potwierdzony start z 8 MB PSRAM na COM16, aż po wyrównanie kafelka paliwa.

Przy kolejnym wgrywaniu w aucie warto już tylko rzucić okiem na dwa drobiazgi:

    Szybki test równoległego /screenshot.bmp w trybie DEV (czy nie ma restartu pod obciążeniem).

    Sprawdzenie jasności nocnej po zmianach w cockpit_logic.yaml.

Chcesz na koniec krótką checklistę do testów drogowych w aucie?
Tak

screenshot działa ok

Świetnie — zrzuty ekranu przez serwer BMP działają stabilnie z mutexem FreeRTOS i buforami w PSRAM, więc cała ścieżka audytu NVS/PSRAM oraz poprawek UI (laguna-jc3248w535.yaml, dev_logic.yaml, screenshot_bmp.h, cockpit_ui.yaml, cockpit_logic.yaml) jest domknięta.
laguna-jc3248w535.yaml+ 4
Co warto jeszcze odnotować na przyszłość

    Zostaw na razie bez zmian: konfigurację preferences: flash_write_interval: 60min, restore_value: true dla dtc_pending_nvs oraz bufor LVGL 100% — w Twoim profilu jazdy to dobry balans między trwałością Flasha a zachowaniem stanu.
    laguna-jc3248w535.yaml+ 1

    Przy kolejnych testach w aucie: zweryfikuj jasność nocną (reostat 0x5EE) i reakcję na równoległe żądania /screenshot.bmp (czy w razie kolizji wraca 503 bez restartu).
    screenshot_bmp.h+ 1

Chcesz krótką checklistę do testów drogowych w aucie?
Tak

[21:25:47.931][D][wifi:1547]: Enabling

[21:25:47.940][C][wifi:748]: Starting

[21:25:48.041][C][wifi:1171]: Setting up AP:

[21:25:48.041][C][wifi:1171]:   AP SSID: 'Laguna-Cockpit-Dev'

[21:25:48.041][C][wifi:1171]:   AP Password: 'laguna1234'

[21:25:48.041][C][wifi:1171]:   IP Address: 192.168.4.1

[21:25:48.042][I][web_server:304]: AP mode: serving the web interface as captive portal at http://192.168.4.1/

[21:26:33.577][W][component:447]: interval took a long time for an operation (239 ms), max is 50 ms

[21:26:51.651][W][component:447]: interval took a long time for an operation (243 ms), max is 240 ms

AP Laguna-Cockpit-Dev i web_server wstały czysto na 192.168.4.1, a ostrzeżenia interval took a long time z końcówki logu nie są groźne — to po prostu naturalny koszt włączonego Wi-Fi AP i/lub obsługi /screenshot.bmp (mutex + kodowanie i wysyłanie wierszy BMP z PSRAM po HTTP).
Co mówi ten log

    Sieć i serwer: AP Laguna-Cockpit-Dev wystartowało w ~110 ms, portal/interfejs na [http://192.168.4.1/](http://192.168.4.1/) działa poprawnie.

    239 ms (max 50 ms): pojedynczy skok w pętli interwałów — typowy, gdy w tle przeplata się stos Wi-Fi/lwIP, LVGL albo wywołanie service_bmp_screenshot_capture().

    243 ms (max 240 ms): bardzo blisko limitu 240 ms; dopiero jeśli zacznie się powtarzać przy każdym zrzucie lub w trakcie normalnej jazdy (np. kaskadowe spadki FPS / opóźnienia CAN), warto coś przyciąć.

Co z tym zrobić (tylko jeśli chcesz to wygładzić)

    W trybie DEV / podczas zrzutów BMP: zignoruj pojedyncze wpisy — w trakcie pobierania BMP z PSRAM i tak priorytetem jest brak wyścigu i stabilność.

    Jeśli po wyłączeniu Wi-Fi AP dalej wyskakują skoki: w dev_logic.yaml pętla 50ms wywołująca service_bmp_screenshot_capture() jest aktywna dopóki dev_wifi_on == true (co jest OK), a w cockpit_logic.yaml możesz ewentualnie lekko rozciągnąć cięższe odświeżenia (200ms / 500ms) lub zostawić jak jest, jeśli na ekranie nie ma lagów.

Sprawdź czy w logach pojawia się 503 przy równoległym /screenshot.bmp
Tak
MD
README.md
MD
README_PL.md

zweryfikuj poprawność plików readme względem obecnej wersji

Oba pliki (README.md oraz README_PL.md) są w dużej mierze spójne z obecnym kodem, ale mają kilka realnych rozbieżności względem aktualnej wersji (głównie w opisie UPA, struktury plików oraz szczegółów wdrożonych poprawek).
laguna-jc3248w535.yaml+ 11
1. Błędy i rozbieżności merytoryczne (w obu plikach)

    Czas potwierdzenia wstecznego dla UPA (600 ms vs 1000 ms): README podaje ≥ 600 ms, natomiast w cockpit_logic.yaml pętla ma 200ms i wymaga rev_ticks >= 5, co daje 1000 ms.
    cockpit_logic.yaml+ 2

    Brak default_settings.h w drzewie plików: w strukturze katalogu laguna-jc3248w535/ brakuje default_settings.h, który jest jawnie dołączany w includes: (i trzyma m.in. geometrię UI, jasność oraz UNIT_TEXT_COLOR).
    laguna-jc3248w535.yaml+ 3

    Niepełny opis screenshot_bmp.h / dev_page: README wspomina o „thread-safe HTTP BMP screenshot server”, ale nie odnotowuje mechanizmu 503 Service Unavailable przy równoległym żądaniu ani braku zmian w stop_bmp_screenshot_server() przy deep_sleep.
    power_manager.yaml+ 3

    Opis preferences / NVS: w sekcjach o NVS i dev_page brakuje wzmianki o flash_write_interval: 60min oraz o tym, że dtc_pending_nvs ma celowo restore_value: true (w cockpit_sensors.yaml), a maski PID w dev_logic.yaml są zapisywane tylko przy faktycznej zmianie.
    dev_logic.yaml+ 3

2. Drobne rozbieżności z plikiem głównym (laguna-jc3248w535.yaml)

    Nazwa płytki / ekranu: w README pojawia się Guition JC3248W535C (i AXS15231B), podczas gdy w YAML-u jest model: JC3248W535 i touchscreen: axs15231.
    laguna-jc3248w535.yaml+ 2

    Wyzwalacz CAN Sniffera: w README stoi „Tapping the Speed Limit Sign opens the CAN Sniffer console”, co warto zweryfikować z cockpit_ui.yaml (tam długie przytrzymanie na center_speed_dial otwiera sniffer_page, a znak B-33 ma clickable: false).
    cockpit_ui.yaml+ 2

3. Spójność README.md ↔ README_PL.md

    Oba pliki są względem siebie lustrzane (te same tabele CAN-HS, adresy diagnostyczne, opisy 6 ekranów i opcje kompilacji), więc nie ma między nimi różnic w tłumaczeniu — poprawki należy nanieść równolegle w obu plikach.
    README.md+ 1

Minimum do zaktualizowania przed kolejnym commitem

    1.

    Zmień 600 ms → 1000 ms dla potwierdzenia wstecznego UPA.
    cockpit_logic.yaml+ 2
    2.

    Dopisz default_settings.h do drzewa laguna-jc3248w535/.
    laguna-jc3248w535.yaml+ 3
    3.

    Krótko doprecyzuj w opisie DEV / screenshot_bmp.h ochronę przed równoległym pobieraniem (503) oraz politykę NVS (60min, dtc_pending_nvs z restore_value: true).
    dev_logic.yaml+ 4
    4.

    Ujednolić opis otwierania Sniffera względem cockpit_ui.yaml.
    cockpit_ui.yaml+ 2

Chcesz gotowe fragmenty do wklejenia do README.md i README_PL.md?
Tak

Przygotuj gotowe poprawki dla README.md i README_PL.md obejmujące UPA 1000ms, default_settings.h, NVS/BMP oraz otwieranie Sniffera.

Poniżej masz gotowe fragmenty do podmiany w README.md i README_PL.md, dopasowane do aktualnego stanu repozytorium (UPA 1000 ms, default_settings.h, NVS/BMP z 503 oraz otwieranie Sniffera długim przytrzymaniem na tarczy prędkościomierza).
power_manager.yaml+ 8
README.md (gotowe podmiany)
1. UPA (1000 ms) — sekcja Key Design Principles
Markdown

  * **Rear Park Assist UPA (`0x74E` → `0x76E`):** Opens a diagnostic session (`02 10 C0` with periodic keep-alive) and polls (`02 21 02`) strictly after Reverse gear is confirmed engaged for at least `1000 ms` (`5 × 200 ms`). Filters out distant echoes beyond real sensor detection limits (`150 cm` inner, `80 cm` outer corners).

2. Gest otwierania Sniffera — sekcja Touch Interaction & Gestures
Markdown

  * **Long-pressing** the central **Speed Dial** (`center_speed_dial`) on the Main Cockpit opens the **CAN Sniffer** console.
  * Engaging **Reverse Gear (`≥ 1000 ms`)** automatically pops up the **Rear Park Assist Radar** overlay on the Main Cockpit and activates bumper segments on the Body view.

3. Main Cockpit (1000 ms + default_settings.h / NVS) — tabele Screen-by-Screen Reference
Markdown

| **Rear Park Assist Overlay** | `0x74E` → `0x76E` | `0 – 150 cm` (inner)<br>`0 – 80 cm` (outer) | Smart auto-popup over tachometer center when Reverse is held `≥ 1000 ms` **and** an obstacle enters the real detection zone (`≤ 150 cm` inner / `≤ 80 cm` outer); auto-hides when clear. Displays closest distance (`cm`) + 4-bar proximity columns (`ROL`, `RIL`, `RIR`, `ROR`). |

4. Developer Console & BMP / NVS — sekcja Developer & Engineering Console
Markdown

On-device diagnostic and validation suite with an on-demand **Wi-Fi SoftAP (`Laguna-Cockpit-Dev`)** and mutex-protected **HTTP BMP Screenshot Server** (`192.168.4.1:8080/screenshot.bmp`, returning `503 Service Unavailable` when a capture is already in progress). Flash/NVS writes are guarded with `flash_write_interval: 60min`, change-checked PID mask updates, and intentional `restore_value: true` persistence for `dtc_pending_nvs`.

5. Drzewo plików — sekcja Project File Structure
Directory tree
Tree
Kod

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
