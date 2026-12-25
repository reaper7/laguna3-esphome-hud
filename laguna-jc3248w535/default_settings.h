#pragma once
#include <cstdint>
#include <cstdio>

namespace hud_defaults {

  // Backlight brightness defaults (0.0f .. 1.0f)
  constexpr float BRIGHT_DAY       = 0.85f;
  constexpr float BRIGHT_NIGHT_MAX = 0.55f;
  constexpr float BRIGHT_NIGHT_MIN = 0.35f;

  // Main UI widget-class defaults (px)
  constexpr int LEFT_MARGIN      = 4;
  constexpr int PILL_COL_GAP     = 8;     // Horizontal gap between icon columns (was 12)
  constexpr int SECOND_COL_X     = LEFT_MARGIN + 40 + PILL_COL_GAP; // 52
  constexpr int PILL_SIZE        = 40;
  constexpr int PILL_RADIUS      = 4;
  constexpr int PILL_TOP_Y       = 8;

  constexpr int pill_row_y(int index) {
    switch (index) {
      case 0:  return 8;    // 8..48   (gap after: 11)
      case 1:  return 59;   // 59..99  (gap after: 12)
      case 2:  return 111;  // 111..151 (gap after: 12)
      case 3:  return 163;  // 163..203 (gap after: 12)
      case 4:  return 215;  // 215..255 (gap after: 11)
      case 5:  return 266;  // 266..306
      default: return 8;
    }
  }

  // Bottom horizontal row (gap 8px matches pill_light_mode -> pill_ac_clutch)
  constexpr int BOTTOM_ROW_Y       = 266;
  constexpr int BOTTOM_GAP         = 8;

  // Bottom horizontal row: clutch -> doors -> [T/L] -> light_mode -> dtc
  constexpr int CLUTCH_PILL_X      = 52;
  constexpr int DOORS_PILL_X       = 100;
  constexpr int LIGHT_MODE_PILL_X  = 268;
  constexpr int DTC_PILL_X         = 316;

  constexpr int TL_BLOCK_X         = 148;
  constexpr int TL_BLOCK_W         = 112; // 148..260
  constexpr int TL_TAG_W           = 16;  // obramowane T / L
  constexpr int TL_TAG_GAP         = 4;
  constexpr int TL_BAR_X           = TL_BLOCK_X + TL_TAG_W + TL_TAG_GAP; // 168
  constexpr int TL_BAR_W           = TL_BLOCK_W - TL_TAG_W - TL_TAG_GAP; // 92
  constexpr int TL_BAR_H           = 15;
  constexpr int TL_BAR_T_Y         = BOTTOM_ROW_Y + 6;  // 272..287 (było +4 / 270..285)
  constexpr int TL_BAR_L_Y         = BOTTOM_ROW_Y + 25; // 291..306 (4px przerwy od T)

  // Right telemetry column defaults (px) / (colors)
  constexpr int CARD_X           = 364;
  constexpr int CARD_WIDTH       = 112;
  constexpr int CARD_HEIGHT      = 70;
  constexpr int CARD_RADIUS      = 10;
  constexpr uint32_t UNIT_TEXT_COLOR = 0x8B949E; // Matches "km/h" label in meter

  // Center RPM meter master geometry (px)
  constexpr int METER_BASE_SIZE  = 276;
  constexpr int METER_X          = 73;    // Centered between first icon col end (44) and cards (364)
  constexpr int METER_Y          = 5;     // było 7 -> dół tarczy na 267 (5 + 262)
  constexpr int METER_SIZE       = 262;   // Range: 73..335 (29px margin before CARD_X=364)

  constexpr int SPEED_DIAL_BASE  = 144;
  constexpr int RADAR_WIDTH      = 280;
  constexpr int RADAR_HEIGHT     = 210;
  constexpr int SIGN_SIZE        = 32;

  // Derived center & container coordinates
  constexpr int meter_center_x()    { return METER_X + METER_SIZE / 2; }
  constexpr int meter_center_y()    { return METER_Y + METER_SIZE / 2; }

  constexpr int speed_dial_size()   { return (SPEED_DIAL_BASE * METER_SIZE + METER_BASE_SIZE / 2) / METER_BASE_SIZE; }
  constexpr int speed_dial_radius() { return speed_dial_size() / 2; }
  constexpr int speed_dial_x()      { return meter_center_x() - speed_dial_size() / 2; }
  constexpr int speed_dial_y()      { return meter_center_y() - speed_dial_size() / 2; }

  constexpr int radar_x()           { return meter_center_x() - RADAR_WIDTH / 2; }
  constexpr int radar_y()           { return meter_center_y() - RADAR_HEIGHT / 2 - 3; }

  constexpr int rpm_needle_length() { return (108 * METER_SIZE + METER_BASE_SIZE / 2) / METER_BASE_SIZE; }

  // Speed limit sign (B-33) relative to meter center (base: dx = -60, dy = +97)
  constexpr int speed_sign_x()      { return meter_center_x() + (-60 * METER_SIZE) / METER_BASE_SIZE - SIGN_SIZE / 2; }
  constexpr int speed_sign_y()      { return meter_center_y() + ( 97 * METER_SIZE) / METER_BASE_SIZE - SIGN_SIZE / 2; }

  // Inner offsets inside rpm_meter (BOTTOM_MID, base: METER_BASE_SIZE = 276)
  constexpr int rpm_lbl_x()         { return (-14 * METER_SIZE) / METER_BASE_SIZE; }
  constexpr int rpm_lbl_y()         { return (-10 * METER_SIZE) / METER_BASE_SIZE; }

  // Inner offsets inside center_speed_dial (CENTER, base: SPEED_DIAL_BASE = 144)
  constexpr int kmh_lbl_y()         { return (-50 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int speed_lbl_x()       { return (-10 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int speed_lbl_y()       { return (-14 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int gear_icon_x()       { return (-24 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int gear_icon_y()       { return ( 37 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int gear_lbl_y()        { return ( 38 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int shift_arrow_x()     { return ( 24 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int shift_up_y()        { return ( 27 * speed_dial_size()) / SPEED_DIAL_BASE; }
  constexpr int shift_down_y()      { return ( 47 * speed_dial_size()) / SPEED_DIAL_BASE; }

} // namespace hud_defaults
