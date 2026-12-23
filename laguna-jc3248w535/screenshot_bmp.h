#pragma once
#include "esphome.h"
#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static uint16_t *cap_fb = nullptr;
static uint32_t cap_w = 0;
static uint32_t cap_h = 0;
static volatile bool cap_requested = false;
static SemaphoreHandle_t cap_done_sem = nullptr;
static SemaphoreHandle_t cap_mutex = nullptr;
static lv_display_flush_cb_t orig_flush_cb = nullptr;

static void capture_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  if (cap_fb != nullptr && area != nullptr && px_map != nullptr) {
    int32_t w = lv_area_get_width(area);
    const uint16_t *src = (const uint16_t *)px_map;
    for (int32_t y = area->y1; y <= area->y2; y++) {
      if (y >= 0 && y < (int32_t)cap_h) {
        for (int32_t x = area->x1; x <= area->x2; x++) {
          if (x >= 0 && x < (int32_t)cap_w) {
            cap_fb[y * cap_w + x] = src[(y - area->y1) * w + (x - area->x1)];
          }
        }
      }
    }
  }
  if (orig_flush_cb != nullptr) {
    orig_flush_cb(disp, area, px_map);
  } else {
    lv_display_flush_ready(disp);
  }
}

// Called strictly from the main ESPHome loop thread (safe for LVGL 9)
inline void service_bmp_screenshot_capture() {
  if (!cap_requested) return;
  lv_display_t *disp = lv_display_get_default();
  if (disp != nullptr && cap_fb != nullptr) {
    orig_flush_cb = lv_display_get_flush_cb(disp);
    lv_display_set_flush_cb(disp, capture_flush_cb);
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(disp);
    lv_display_set_flush_cb(disp, orig_flush_cb);
    orig_flush_cb = nullptr;
  }
  cap_requested = false;
  if (cap_done_sem != nullptr) {
    xSemaphoreGive(cap_done_sem);
  }
}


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
