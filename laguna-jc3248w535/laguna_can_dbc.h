#pragma once
#include <cstdint>
#include <vector>
#include <cmath>

// ============================================================================
// Renault Laguna III (X91) 2.0 16V M4R - Verified CAN-HS Database Definitions
// Source: canv_v91.04.json (500 kbps, Big-Endian / Motorola bit order)
// ============================================================================

namespace can_dbc {

  // -------------------- CAN FRAME IDENTIFIERS --------------------
  constexpr uint32_t ID_STEERING_ANGLE   = 0x0C6; // SWA_CANHS_RNr_01
  constexpr uint32_t ID_GFORCE_YAW       = 0x12E; // BRAKE_CANHS_RNr_04
  constexpr uint32_t ID_TORQUE_ECM       = 0x186; // TORQUE_ECM_CANHS_RNr_01
  constexpr uint32_t ID_USM_STATUS       = 0x212; // USM_CANHS_RNr_01
  constexpr uint32_t ID_TRACTION_CTRL    = 0x242; // BRAKE_CANHS_RNr_01
  constexpr uint32_t ID_WHEELS_FRONT     = 0x29A; // BRAKE_CANHS_RNr_02
  constexpr uint32_t ID_WHEELS_REAR      = 0x29C; // BRAKE_CANHS_RNr_03
  constexpr uint32_t ID_APB_CLUTCH       = 0x2F8; // APB_CANHS_R_02
  constexpr uint32_t ID_BRAKE_PRESSURE   = 0x352; // BRAKE_CANHS_R_02
  constexpr uint32_t ID_VEHICLE_SPEED    = 0x354; // Brake_GeneralData
  constexpr uint32_t ID_BCM_PEDALS       = 0x35C; // BCM_CANHS_RNr_01
  constexpr uint32_t ID_EXT_TEMP         = 0x534; // DDCM_CANLSFT_R_01
  constexpr uint32_t ID_COOLANT_TEMP     = 0x5DA; // ECM_CANHS_RNr_02
  constexpr uint32_t ID_LIGHTS_DOORS     = 0x5DE; // MMI_BCM_CANHS_R_01
  constexpr uint32_t ID_LIGHT_SENSOR     = 0x5EE; // BCM_CANHS_RNr_02
  constexpr uint32_t ID_SEATBELTS        = 0x653; // AIRBAG_CANHS_R_01
  constexpr uint32_t ID_CLUSTER_ESP      = 0x666; // MMI_BRAKE_CANHS_RNr_01
  constexpr uint32_t ID_FUEL_CRUISE      = 0x66A; // MMI_ECM_CANHS_RNr_01
  constexpr uint32_t ID_PARK_BRAKE       = 0x66F; // MMI_APB_CANHS_R_01
  constexpr uint32_t ID_BATTERY_VOLT     = 0x6F8; // USM_CANHS_RNr_02
  constexpr uint32_t ID_CLUSTER_FUEL     = 0x6FB; // CLUSTER_CANHS_R_01
  constexpr uint32_t ID_CLUSTER_STATUS   = 0x4F8; // CLUSTER_CANHS_RNr_01
  constexpr uint32_t ID_OBD2_BROADCAST   = 0x7DF; // DTOOL_to_ALLUCEOBD
  constexpr uint32_t ID_UDS_ECM_REQ      = 0x7E0; // DTOOL_to_ECM
  constexpr uint32_t ID_UDS_ECM_RESP     = 0x7E8; // ECM_to_DTOOL
  constexpr uint32_t ID_UPA_REQ          = 0x74E; // DTOOL_to_UPA (Park Assist)
  constexpr uint32_t ID_UPA_RESP         = 0x76E; // UPA_to_DTOOL (Park Assist)

  // -------------------- SCALING CONSTANTS & UNITS --------------------
  constexpr float STEP_SPEED_KMH         = 0.01f;       // [km/h] (0x354 B0..B1)
  constexpr float STEP_WHEEL_SPEED_KMH   = 0.0417f;     // [km/h] (0x29A / 0x29C)
  constexpr float STEP_RPM               = 0.125f;      // [RPM]  (0x186 B0..B1)
  constexpr float STEP_TORQUE_NM         = 0.5f;        // [Nm]   (0x186 B2..B3)
  constexpr float OFFSET_TORQUE_NM       = -400.0f;     // [Nm]
  constexpr float MAX_M4R_TORQUE_NM      = 195.0f;      // [Nm]   (2.0 16V M4R peak)
  constexpr float STEP_PEDAL_PCT         = 0.125f;      // [%]    (0x186 B5..B6)
  constexpr float STEP_ALT_LOAD_PCT      = 0.390625f;   // [%]    (0x212 B0)
  constexpr float STEP_ALT_POWER_W       = 40.0f;       // [W]    (0x212 B4)
  constexpr float STEP_STEER_DEG         = 0.1f;        // [deg]  (0x0C6 B0..B1)
  constexpr float OFFSET_STEER_DEG       = -3276.7f;    // [deg]
  constexpr float STEP_LON_ACCEL_MS2     = 0.05f;       // [m/s²] (0x12E B0)
  constexpr float OFFSET_LON_ACCEL_MS2   = -10.0f;      // [m/s²]
  constexpr float STEP_LAT_ACCEL_MS2     = 0.004f;      // [m/s²] (0x12E B1..B2)
  constexpr float OFFSET_LAT_ACCEL_MS2   = -131.068f;   // [m/s²]
  constexpr float GRAVITY_MS2            = 9.80665f;    // [m/s² -> G]
  constexpr float STEP_YAW_RATE_DEGS     = 0.1f;        // [deg/s](0x12E B3..B4)
  constexpr float OFFSET_YAW_RATE_DEGS   = -204.7f;     // [deg/s]
  constexpr float STEP_BRAKE_BAR         = 0.5f;        // [bar]  (0x352 B3)
  constexpr float OFFSET_TEMP_C          = -40.0f;      // [°C]   (0x5DA B0 / 0x534 B4)
  constexpr float STEP_BATTERY_V         = 0.0625f;     // [V]    (0x6F8 B2)
  constexpr float STEP_FUEL_PULSE_MM3    = 80.0f;       // [mm³]  (0x66A B3 = 0.00008 L)
  constexpr float STEP_AVG_FUEL_L100     = 0.2f;        // [L/100km] (0x6FB B5)
  constexpr int     UPA_MAX_INNER_CM     = 150;         // [cm] Max effective range for Rear Inner sensors (RIL/RIR)
  constexpr int     UPA_MAX_OUTER_CM     = 80;          // [cm] Max effective range for Rear Outer corner sensors (ROL/ROR)
  constexpr int     UPA_WARN_AMBER_CM    = 85;          // [cm] Amber proximity threshold
  constexpr int     UPA_WARN_RED_CM      = 45;          // [cm] Red close-danger threshold (continuous tone ~30cm)

  // -------------------- INLINE DECODERS --------------------

  // 0x354: VehicleSpeed -> [km/h] (0..300 km/h)
  inline int decode_vehicle_speed_kmh(const std::vector<uint8_t> &x) {
    if (x.size() < 2) return -1;
    uint16_t raw = ((uint16_t)x[0] << 8) | x[1];
    if (raw == 0xFFFF) return -1;
    return (int)(raw * STEP_SPEED_KMH);
  }

  // 0x186: EngineRPM -> [RPM] (0..8000 RPM)
  inline int decode_engine_rpm(const std::vector<uint8_t> &x) {
    if (x.size() < 2) return -1;
    uint16_t raw = ((uint16_t)x[0] << 8) | x[1];
    if (raw == 0xFFFF) return -1;
    return (int)(raw * STEP_RPM);
  }

  // 0x186: MeanEffTorque -> [Nm] (-400..+1647.5 Nm)
  inline float decode_mean_eff_torque_nm(const std::vector<uint8_t> &x) {
    if (x.size() < 4) return 0.0f;
    uint16_t raw = ((uint16_t)x[2] << 4) | (x[3] >> 4);
    if (raw == 0xFFF) return 0.0f;
    return (raw * STEP_TORQUE_NM) + OFFSET_TORQUE_NM;
  }

  // 0x186: RawSensor (Accelerator Pedal) -> [%] (0..100%)
  inline int decode_throttle_pedal_pct(const std::vector<uint8_t> &x) {
    if (x.size() < 7) return 0;
    uint16_t raw = ((uint16_t)x[5] << 2) | (x[6] >> 6);
    int pct = (int)(raw * STEP_PEDAL_PCT + 0.5f);
    return (pct > 100) ? 100 : (pct < 0 ? 0 : pct);
  }

  // 0x212: AlternatorLoad -> [%] (0..100%) & InstantMecanicalPowerByAlt -> [W]
  inline int decode_alternator_load_pct(const std::vector<uint8_t> &x) {
    if (x.size() < 1 || x[0] == 0xFF) return 0;
    return (int)(x[0] * STEP_ALT_LOAD_PCT + 0.5f);
  }
  inline int decode_alternator_power_w(const std::vector<uint8_t> &x) {
    if (x.size() < 5 || x[4] == 0xFF) return 0;
    return (int)(x[4] * STEP_ALT_POWER_W);
  }
  // 0x212: Manual Gearbox Switches (RearGearEngaged & NeutralContact)
  inline bool decode_gear_reverse(const std::vector<uint8_t> &x) {
    return (x.size() >= 2) && (((x[1] >> 4) & 0x03) == 2);
  }
  inline bool decode_gear_neutral(const std::vector<uint8_t> &x) {
    return (x.size() >= 2) && (((x[1] >> 2) & 0x03) == 2);
  }
  inline bool decode_ac_clutch(const std::vector<uint8_t> &x) {
    return (x.size() >= 3) && ((x[2] & 0x04) != 0);
  }

  // 0x35C: BrakeInfoStatus & Clutch Min/Max Travel Switches
  inline bool decode_brake_switch(const std::vector<uint8_t> &x) {
    if (x.size() < 6) return false;
    uint8_t st = (x[5] >> 5) & 0x07;
    return (st == 2) || (st == 4);
  }
  inline bool decode_clutch_max_switch(const std::vector<uint8_t> &x) {
    return (x.size() >= 6) && (((x[5] >> 3) & 0x03) == 2);
  }
  inline bool decode_clutch_min_switch(const std::vector<uint8_t> &x) {
    return (x.size() >= 6) && (((x[5] >> 1) & 0x03) == 2);
  }

  // 0x352: BrakingPressure -> [bar] (0..127.5 bar)
  inline float decode_brake_pressure_bar(const std::vector<uint8_t> &x) {
    if (x.size() < 4 || x[3] == 0xFF) return 0.0f;
    return x[3] * STEP_BRAKE_BAR;
  }

  // 0x2F8: FineClutchPosition -> [%] (0..100%, returns -1 if SNA >= 0xFE)
  inline int decode_fine_clutch_pct(const std::vector<uint8_t> &x) {
    if (x.size() < 4 || x[3] >= 0xFE) return -1;
    int pct = (int)((x[3] * 100.0f) / 253.0f + 0.5f);
    return (pct > 100) ? 100 : (pct < 0 ? 0 : pct);
  }

  // 0x0C6: SteeringWheelAngle -> [deg] & SteeringWheelRotationSpeed -> [deg/s]
  inline float decode_steering_angle_deg(const std::vector<uint8_t> &x) {
    if (x.size() < 2) return 0.0f;
    uint16_t raw = ((uint16_t)x[0] << 8) | x[1];
    return (raw == 0xFFFF) ? 0.0f : (raw * STEP_STEER_DEG + OFFSET_STEER_DEG);
  }
  inline float decode_steering_speed_degs(const std::vector<uint8_t> &x) {
    if (x.size() < 4) return 0.0f;
    uint16_t raw = ((uint16_t)x[2] << 8) | x[3];
    return (raw == 0xFFFF) ? 0.0f : (raw * STEP_STEER_DEG + OFFSET_STEER_DEG);
  }

  // 0x12E: Longitudinal [G], Transversal [G], YawRate [deg/s]
  inline float decode_lon_accel_g(const std::vector<uint8_t> &x) {
    if (x.size() < 1 || x[0] == 0xFF) return 0.0f;
    return ((x[0] * STEP_LON_ACCEL_MS2) + OFFSET_LON_ACCEL_MS2) / GRAVITY_MS2;
  }
  inline float decode_lat_accel_g(const std::vector<uint8_t> &x) {
    if (x.size() < 3) return 0.0f;
    uint16_t raw = ((uint16_t)x[1] << 8) | x[2];
    if (raw == 0xFFFF) return 0.0f;
    return ((raw * STEP_LAT_ACCEL_MS2) + OFFSET_LAT_ACCEL_MS2) / GRAVITY_MS2;
  }
  inline float decode_yaw_rate_degs(const std::vector<uint8_t> &x) {
    if (x.size() < 5) return 0.0f;
    uint16_t raw = ((uint16_t)x[3] << 4) | (x[4] >> 4);
    if (raw == 0xFFF) return 0.0f;
    return (raw * STEP_YAW_RATE_DEGS) + OFFSET_YAW_RATE_DEGS;
  }

  // 0x29A & 0x29C: Individual Wheel Speeds -> [km/h]
  inline float decode_wheel_speed_kmh(uint8_t hi, uint8_t lo) {
    uint16_t raw = ((uint16_t)hi << 8) | lo;
    return (raw == 0xFFFF) ? 0.0f : (raw * STEP_WHEEL_SPEED_KMH);
  }

  // 0x5DA & 0x534: Coolant Temp & External Ambient Temp -> [°C]
  inline int decode_coolant_temp_c(const std::vector<uint8_t> &x) {
    if (x.size() < 1 || x[0] == 0xFF) return -99;
    return (int)x[0] + (int)OFFSET_TEMP_C;
  }
  inline int decode_external_temp_c(const std::vector<uint8_t> &x) {
    if (x.size() < 5 || x[4] == 0xFF) return -99;
    return (int)x[4] + (int)OFFSET_TEMP_C;
  }

  // 0x6F8: BatteryVoltage -> [V]
  inline float decode_battery_voltage_v(const std::vector<uint8_t> &x) {
    if (x.size() < 3 || x[2] == 0xFF) return 0.0f;
    return x[2] * STEP_BATTERY_V;
  }

  // 0x6FB: Cluster Fuel Level [L], Range [km], Avg Consumption [L/100km]
  inline float decode_fuel_level_liters(const std::vector<uint8_t> &x) {
    if (x.size() < 4) return -1.0f;
    uint8_t raw = (x[3] >> 1) & 0x7F;
    return (raw <= 80) ? (float)raw : -1.0f;
  }
  inline int decode_fuel_range_km(const std::vector<uint8_t> &x) {
    if (x.size() < 3) return -1;
    uint16_t rng = (((uint16_t)(x[1] & 0x03)) << 8) | x[2];
    return (rng <= 1020) ? (int)rng : -1;
  }
  inline float decode_fuel_avg_l100(const std::vector<uint8_t> &x) {
    if (x.size() < 6 || x[5] == 0xFF) return -1.0f;
    return x[5] * STEP_AVG_FUEL_L100;
  }

  // 0x66A: Rolling Fuel Counter [1 unit = 80 mm³ = 0.00008 L] & FreeShift [1=Up, 2=Down]
  inline uint8_t decode_fuel_pulse_counter(const std::vector<uint8_t> &x) {
    return (x.size() >= 4) ? x[3] : 0;
  }
  inline int decode_freeshift_dir(const std::vector<uint8_t> &x) {
    if (x.size() < 6) return 0;
    uint8_t fs = (x[5] >> 6) & 0x03;
    return (fs == 1 || fs == 2) ? (int)fs : 0;
  }
  // 0x5DE: Exterior Lighting & Turn Signals (MMI_BCM_CANHS_R_01)
  inline uint8_t decode_turn_signals(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) ? ((x[0] >> 5) & 0x07) : 0; // 1=Left, 2=Right, 3=Hazard
  }
  inline bool decode_pos_lights(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x04) != 0);
  }
  inline bool decode_low_beam(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x02) != 0);
  }
  inline bool decode_high_beam(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x01) != 0);
  }
  inline bool decode_front_fog(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x08) != 0);
  }
  inline bool decode_rear_fog(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x10) != 0);
  }

  // 0x5DE: Doors & Tailgate Open States (MMI_BCM_CANHS_R_01)
  inline bool decode_door_fl_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 2) && (((x[1] >> 3) & 0x03) == 1);
  }
  inline bool decode_door_fr_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 2) && (((x[1] >> 1) & 0x03) == 1);
  }
  inline bool decode_door_rl_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 3) && (((x[2] >> 6) & 0x03) == 1);
  }
  inline bool decode_door_rr_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 3) && (((x[2] >> 4) & 0x03) == 1);
  }
  inline bool decode_boot_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 8) && (((x[7] >> 4) & 0x03) == 1);
  }
  inline bool decode_any_door_open(const std::vector<uint8_t> &x) {
    return (x.size() >= 8) && (((x[1] & 0x1E) != 0) || ((x[2] & 0xF0) != 0) || ((x[7] & 0x3C) != 0));
  }

  // 0x242 & 0x666: Traction Control Regulation Flags (ABS / ASR / ESP / MSR)
  inline bool decode_abs_active(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x80) != 0);
  }
  inline bool decode_asr_active(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x20) != 0);
  }
  inline bool decode_esp_active(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x04) != 0);
  }
  inline bool decode_msr_active(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x01) != 0);
  }
  inline bool decode_cluster_esp_lamp(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x80) != 0); // 0x666 B0 bit 7
  }

  // 0x66F, 0x5EE, 0x66A, 0x653, 0x6FB: Body, Cruise, Twilight & Seatbelts
  inline bool decode_park_brake_on(const std::vector<uint8_t> &x) {
    if (x.size() < 1) return false;
    uint8_t st = (x[0] >> 4) & 0x03;
    return (st == 1) || (st == 3);
  }
  inline bool decode_night_mode(const std::vector<uint8_t> &x) {
    return (x.size() >= 6) && ((x[5] & 0x80) != 0);
  }
  inline float decode_rheostat_percent(const std::vector<uint8_t> &x) {
    if (x.size() < 5 || x[4] == 0xFF) return 100.0f;
    float pct = x[4] * 0.4f;
    return (pct > 100.0f) ? 100.0f : pct;
  }
  inline uint8_t decode_cruise_state(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) ? (x[0] & 0x07) : 0;
  }
  inline bool decode_seatbelt_warning(const std::vector<uint8_t> &x) {
    if (x.size() < 2) return false;
    uint8_t drv = (x[1] >> 6) & 0x03;
    uint8_t pas = (x[1] >> 4) & 0x03;
    return (drv == 1 || drv == 2 || pas == 1 || pas == 2);
  }
  inline bool decode_fuel_low_flag(const std::vector<uint8_t> &x) {
    return (x.size() >= 1) && ((x[0] & 0x02) != 0); // 0x4F8 B0 bit 1 (FuelLow)
  }

  // 0x76E: UPA Rear Park Assist ISO-TP Frame Decoders (DataRead.UPAStatusFrame 61 02)
  inline bool is_upa_status_first_frame(const std::vector<uint8_t> &x) {
    return (x.size() >= 8) && ((x[0] & 0xF0) == 0x10) && (x[2] == 0x61) && (x[3] == 0x02);
  }
  inline bool is_upa_status_consec_frame_1(const std::vector<uint8_t> &x) {
    return (x.size() >= 2) && (x[0] == 0x21);
  }
  inline int decode_upa_rear_calc_dist_cm(const std::vector<uint8_t> &x) {
    return is_upa_status_consec_frame_1(x) ? (int)x[1] : 255;
  }

} // namespace can_dbc
