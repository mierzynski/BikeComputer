#include "board.h"

#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <lvgl.h>
#include "esp_lcd_touch_axs5106l.h"
#include "lcd_init_table.h"

// ---------- Konfiguracja sprzętu ----------
#define ROTATION        0
#define SCREEN_WIDTH    172
#define SCREEN_HEIGHT   320
#define DRAW_BUF_LINES  40

#define PIN_BL          46
#define PIN_LCD_RST     40
#define PIN_LCD_DC      45
#define PIN_LCD_CS      21
#define PIN_LCD_SCK     38
#define PIN_LCD_MOSI    39

#define PIN_TOUCH_SDA   42
#define PIN_TOUCH_SCL   41
#define PIN_TOUCH_RST   47
#define PIN_TOUCH_INT   48

// ---------- Obiekty ----------
static Arduino_DataBus *bus = new Arduino_ESP32SPI(
  PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_MOSI);

static Arduino_GFX *gfx = new Arduino_ST7789(
  bus, PIN_LCD_RST, ROTATION, false,
  SCREEN_WIDTH, SCREEN_HEIGHT,
  34, 0, 34, 0);

static lv_disp_draw_buf_t draw_buf;
static lv_color_t draw_buffer[DRAW_BUF_LINES * SCREEN_WIDTH];
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;

// ---------- Sterowniki LVGL ----------

// static uint32_t fps_t0 = 0, fps_frames = 0;

// static void disp_flush_cb(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
//   uint32_t w = area->x2 - area->x1 + 1;
//   uint32_t h = area->y2 - area->y1 + 1;

// #if (LV_COLOR_16_SWAP != 0)
//   gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
// #else
//   gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
// #endif

//   if (lv_disp_flush_is_last(disp)) {
//     if (fps_t0 == 0) fps_t0 = millis();
//     if (++fps_frames == 60) {
//       Serial.printf("FPS: %.1f\n", 60000.0f / (millis() - fps_t0));
//       fps_frames = 0;
//       fps_t0 = millis();
//     }
//   }

//   lv_disp_flush_ready(disp);
// }

static uint32_t fps_t0 = 0, fps_frames = 0;
static uint32_t flush_us = 0;

static void disp_flush_cb(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  uint32_t t = micros();

#if (LV_COLOR_16_SWAP != 0)
  gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#else
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#endif

  flush_us += micros() - t;

  if (lv_disp_flush_is_last(disp)) {
    if (fps_t0 == 0) fps_t0 = millis();
    if (++fps_frames == 60) {
      Serial.printf("FPS: %.1f, flush: %.1f ms/klatka\n",
                    60000.0f / (millis() - fps_t0), flush_us / 60000.0f);
      fps_frames = 0; flush_us = 0; fps_t0 = millis();
    }
  }
  lv_disp_flush_ready(disp);
}


static void touchpad_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  touch_data_t touch_data;

  bsp_touch_read();
  bool pressed = bsp_touch_get_coordinates(&touch_data);

  if (pressed) {
    data->point.x = touch_data.coords[0].x;
    data->point.y = touch_data.coords[0].y;
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

// ---------- Funkcje prywatne ----------
static void lcd_init() {
  if (!gfx->begin(80000000)) {
    Serial.println("gfx->begin() failed!");
    while (true) delay(1000);
  }

  bus->batchOperation(LCD_INIT_OPS, sizeof(LCD_INIT_OPS));
  gfx->setRotation(ROTATION);
  gfx->fillScreen(RGB565_BLACK);

  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
}

static void touch_init() {
  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL);
  bsp_touch_init(&Wire, PIN_TOUCH_RST, PIN_TOUCH_INT,
                 gfx->getRotation(), gfx->width(), gfx->height());
}

static void lvgl_port_init() {
  lv_init();

  lv_disp_draw_buf_init(&draw_buf, draw_buffer, NULL, DRAW_BUF_LINES * SCREEN_WIDTH);

  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = SCREEN_WIDTH;
  disp_drv.ver_res = SCREEN_HEIGHT;
  disp_drv.flush_cb = disp_flush_cb;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = touchpad_read_cb;
  lv_indev_drv_register(&indev_drv);
}

// ---------- API publiczne ----------
void board_init() {
  lcd_init();
  touch_init();
  lvgl_port_init();
}

void board_update() {
  static uint32_t last = millis();
  uint32_t now = millis();
  lv_tick_inc(now - last);
  last = now;

  uint32_t wait = lv_timer_handler();
  if (wait > 5) wait = 5;
  delay(wait > 1 ? 1 : 0);
}