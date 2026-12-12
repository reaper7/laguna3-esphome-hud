#pragma once
#include "esphome.h"
#include <map>
#include <vector>
#include <array>
#include <cstdio>
#include <cinttypes>

// Stores live and historical byte states for a single 11-bit CAN ID
struct CanSlotData {
  std::array<uint8_t, 8> curr{};
  std::array<uint8_t, 8> prev{};
  std::array<bool, 8> is_latest{};
  std::array<uint8_t, 8> red_level{};  // Heat-map decay intensity (240 = latest, 72 = historical floor)
  uint8_t len = 8;
  bool has_data = false;
};

static std::map<uint32_t, CanSlotData> can_db;
static std::array<uint8_t, 256> seen_id_bits{};
static std::array<std::array<std::array<lv_obj_t*, 8>, 2>, 6> cell_box{};
static std::array<std::array<std::array<lv_obj_t*, 8>, 2>, 6> cell_lbl{};

// Lightweight background bit-filter discovery while in main cockpit view
inline void discover_id_only(uint32_t id, bool &new_id_flag) {
  if (id > 0x7FF) return;
  uint32_t idx = id >> 3;
  uint8_t mask = 1 << (id & 0x07);
  if ((seen_id_bits[idx] & mask) == 0) {
    seen_id_bits[idx] |= mask;
    if (can_db.find(id) == can_db.end()) {
      CanSlotData data;
      data.len = 8;
      data.has_data = false;
      can_db[id] = data;
      new_id_flag = true;
    }
  }
}

// Processes incoming CAN frames in sniffer mode and updates heat-map history
inline void process_incoming_can(uint32_t id, const std::vector<uint8_t> &x, bool &new_id_flag) {
  auto it = can_db.find(id);
  if (it == can_db.end() || !it->second.has_data) {
    CanSlotData data;
    data.len = std::min((size_t)8, x.size());
    for (int i = 0; i < data.len; i++) {
      data.curr[i] = x[i];
      data.prev[i] = x[i];
      data.is_latest[i] = false;
      data.red_level[i] = 0;
    }
    data.has_data = true;
    can_db[id] = data;
    if (it == can_db.end()) new_id_flag = true;
    return;
  }

  CanSlotData &data = it->second;
  uint8_t len = std::min((size_t)8, x.size());

  bool any_change = false;
  for (int i = 0; i < len; i++) {
    if (data.curr[i] != x[i]) { any_change = true; break; }
  }
  if (!any_change) return;

  for (int i = 0; i < len; i++) {
    if (data.curr[i] != x[i]) {
      data.prev[i] = data.curr[i];
      data.curr[i] = x[i];
      data.is_latest[i] = true;
      data.red_level[i] = 240;
    } else {
      data.is_latest[i] = false;
      if (data.red_level[i] > 72) {
        data.red_level[i] = (data.red_level[i] > 100) ? (data.red_level[i] - 28) : 72;
      }
    }
  }
  data.len = len;
}

// Resets diff history for a single CAN ID
inline void clear_frame_diff(uint32_t id) {
  auto it = can_db.find(id);
  if (it != can_db.end()) {
    for (int i = 0; i < 8; i++) {
      it->second.prev[i] = it->second.curr[i];
      it->second.is_latest[i] = false;
      it->second.red_level[i] = 0;
    }
  }
}

// Resets diff history across all tracked CAN IDs
inline void clear_all_diffs() {
  for (auto &kv : can_db) {
    for (int i = 0; i < 8; i++) {
      kv.second.prev[i] = kv.second.curr[i];
      kv.second.is_latest[i] = false;
      kv.second.red_level[i] = 0;
    }
  }
}

// Pre-populates NVS-restored CAN IDs into database before frames arrive
inline void preload_saved_ids(const std::array<uint32_t, 6> &selected) {
  for (int i = 0; i < 6; i++) {
    uint32_t id = selected[i];
    if (id != 0xFFFFFFFF && can_db.find(id) == can_db.end()) {
      CanSlotData data;
      data.len = 8;
      data.has_data = false;
      can_db[id] = data;
    }
  }
}

// Builds newline-separated dropdown options excluding IDs already selected in other slots
inline std::string build_dropdown_options(int slot_idx, const std::array<uint32_t, 6> &selected) {
  std::string opts = "---\n";
  std::array<char, 16> buf{};
  for (const auto &kv : can_db) {
    uint32_t id = kv.first;
    bool used = false;
    for (int i = 0; i < 6; i++) {
      if (i != slot_idx && selected[i] == id) { used = true; break; }
    }
    if (!used) { snprintf(buf.data(), buf.size(), "%03" PRIX32 "\n", id); opts += buf.data(); }
  }
  if (!opts.empty() && opts.back() == '\n') opts.pop_back();
  return opts;
}

// Finds option index matching target_id in dropdown list
inline uint16_t find_option_index(const std::string &opts, uint32_t target_id) {
  if (target_id == 0xFFFFFFFF) return 0;
  std::array<char, 16> target_str{};
  snprintf(target_str.data(), target_str.size(), "%03" PRIX32, target_id);
  uint16_t idx = 0;
  size_t pos = 0;
  while (pos < opts.size()) {
    size_t next = opts.find('\n', pos);
    std::string token = (next == std::string::npos) ? opts.substr(pos) : opts.substr(pos, next - pos);
    if (token == target_str.data()) return idx;
    idx++;
    if (next == std::string::npos) break;
    pos = next + 1;
  }
  return 0;
}

// Creates 2x8 LVGL cell grid for a sniffer slot
inline void init_slot_grid_cells(int slot, lv_obj_t* grid_parent) {
  lv_obj_set_layout(grid_parent, LV_LAYOUT_FLEX);
  lv_obj_set_flex_flow(grid_parent, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_all(grid_parent, 0, 0);
  lv_obj_set_style_pad_row(grid_parent, 0, 0);
  lv_obj_set_style_pad_column(grid_parent, 0, 0);

  for (int r = 0; r < 2; r++) {
    for (int c = 0; c < 8; c++) {
      lv_obj_t* box = lv_obj_create(grid_parent);
      lv_obj_remove_style_all(box);
      lv_obj_set_size(box, 39, 20);
      lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
      lv_obj_set_style_bg_color(box, lv_color_hex(r == 0 ? 0x161B22 : 0x0D1117), 0);
      lv_obj_set_style_border_width(box, 1, 0);
      lv_obj_set_style_border_color(box, lv_color_hex(0x30363D), 0);
      lv_obj_set_scrollable(box, false);

      lv_obj_t* lbl = lv_label_create(box);
      lv_label_set_text(lbl, "");
      lv_obj_set_style_text_color(lbl, lv_color_hex(0xF0F6FC), 0);
      lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
      lv_obj_center(lbl);

      cell_box[slot][r][c] = box;
      cell_lbl[slot][r][c] = lbl;
    }
  }
}

// Updates top (current) and bottom (previous) hex cells with dual-color heat-map shading
inline void update_slot_ui(int slot, uint32_t id) {
  std::array<char, 8> buf{};
  if (id == 0xFFFFFFFF || can_db.find(id) == can_db.end() || !can_db[id].has_data) {
    for (int r = 0; r < 2; r++) {
      for (int c = 0; c < 8; c++) {
        lv_label_set_text(cell_lbl[slot][r][c], "");
        lv_obj_set_style_bg_color(cell_box[slot][r][c], lv_color_hex(r == 0 ? 0x161B22 : 0x0D1117), 0);
        lv_obj_set_style_text_color(cell_lbl[slot][r][c], lv_color_hex(0x8B949E), 0);
      }
    }
    return;
  }

  const CanSlotData &data = can_db[id];
  for (int c = 0; c < 8; c++) {
    lv_obj_t* box_top = cell_box.at(slot).at(0).at(c);
    lv_obj_t* lbl_top = cell_lbl.at(slot).at(0).at(c);
    lv_obj_t* box_bot = cell_box.at(slot).at(1).at(c);
    lv_obj_t* lbl_bot = cell_lbl.at(slot).at(1).at(c);

    if (c < data.len) {
      uint8_t r_lvl = data.red_level[c];

      snprintf(buf.data(), buf.size(), "%02X", data.curr[c]);
      lv_label_set_text(lbl_top, buf.data());
      if (r_lvl > 0) {
        uint8_t g_top = (r_lvl * 150) / 240;
        if (g_top < 48) g_top = 48;
        lv_obj_set_style_bg_color(box_top, lv_color_make(12, g_top, 22), 0);
        lv_obj_set_style_text_color(lbl_top, lv_color_hex(r_lvl >= 160 ? 0xFFFFFF : 0x86EFAC), 0);
      } else {
        lv_obj_set_style_bg_color(box_top, lv_color_hex(0x161B22), 0);
        lv_obj_set_style_text_color(lbl_top, lv_color_hex(0xF0F6FC), 0);
      }

      snprintf(buf.data(), buf.size(), "%02X", data.prev[c]);
      lv_label_set_text(lbl_bot, buf.data());
      if (r_lvl > 0) {
        uint8_t g_bot = r_lvl / 12;
        uint8_t b_bot = r_lvl / 10;
        lv_obj_set_style_bg_color(box_bot, lv_color_make(r_lvl, g_bot, b_bot), 0);
        lv_obj_set_style_text_color(lbl_bot, lv_color_hex(r_lvl >= 160 ? 0xFFFFFF : 0xFCA5A5), 0);
      } else {
        lv_obj_set_style_bg_color(box_bot, lv_color_hex(0x0D1117), 0);
        lv_obj_set_style_text_color(lbl_bot, lv_color_hex(0x8B949E), 0);
      }
    } else {
      lv_label_set_text(lbl_top, "");
      lv_label_set_text(lbl_bot, "");
      lv_obj_set_style_bg_color(box_top, lv_color_hex(0x161B22), 0);
      lv_obj_set_style_bg_color(box_bot, lv_color_hex(0x0D1117), 0);
    }
  }
}
