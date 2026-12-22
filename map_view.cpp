#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include "map_view.h"
#include "route_data.h"

#define PX_PER_M     0.4f    // skala: ile pikseli na metr
#define SIM_SPEED_MS 14.0f    // symulowana prędkość [m/s] (~25 km/h)
#define LOOKAHEAD_M  15.0f   // do liczenia kursu
#define HEADING_TAU  0.35f   // wygładzanie kursu [s]

static lv_obj_t *view = nullptr;
static float cum[ROUTE_N];
static float total_len = 0;

static float sim_dist = 0;
static float cur_x = 0, cur_y = 0;
static float heading = 0;       // kurs w radianach, 0 = północ, rosnąco zgodnie z zegarem
static bool heading_init = false;
static uint32_t last_ms = 0;
static uint32_t draw_us = 0, segs = 0;

static void pos_at(float d, float &x, float &y) {
  if (d >= total_len) d = total_len - 0.01f;
  int i = 0;
  while (i < ROUTE_N - 2 && cum[i + 1] < d) i++;
  float seg = cum[i + 1] - cum[i];
  float t = seg > 0 ? (d - cum[i]) / seg : 0;
  x = ROUTE_PT[i][0] + t * (ROUTE_PT[i + 1][0] - ROUTE_PT[i][0]);
  y = ROUTE_PT[i][1] + t * (ROUTE_PT[i + 1][1] - ROUTE_PT[i][1]);
}


static void draw_cb(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(view, &a);

  const int w = lv_obj_get_width(view);
  const int h = lv_obj_get_height(view);
  const float cx = a.x1 + w / 2.0f;
  const float cy = a.y1 + h * 0.72f;
  const float s = sinf(heading), c = cosf(heading);

  const float margin = 30;
  const float xmin = a.x1 - margin, xmax = a.x2 + margin;
  const float ymin = a.y1 - margin, ymax = a.y2 + margin;

  static lv_point_t sp[ROUTE_N];
  static float fx[ROUTE_N], fy[ROUTE_N];
  static uint8_t seg_vis[ROUTE_N];

  for (int i = 0; i < ROUTE_N; i++) {
    float dx = ROUTE_PT[i][0] - cur_x;
    float dy = ROUTE_PT[i][1] - cur_y;
    float rx = dx * c - dy * s;
    float up = dx * s + dy * c;
    fx[i] = cx + rx * PX_PER_M;
    fy[i] = cy - up * PX_PER_M;
    sp[i].x = (lv_coord_t)fx[i];
    sp[i].y = (lv_coord_t)fy[i];
  }
  for (int i = 0; i < ROUTE_N - 1; i++) {
    float x0 = fx[i], y0 = fy[i], x1 = fx[i + 1], y1 = fy[i + 1];
    bool out = (x0 < xmin && x1 < xmin) || (x0 > xmax && x1 > xmax) ||
               (y0 < ymin && y1 < ymin) || (y0 > ymax && y1 > ymax);
    seg_vis[i] = !out;
  }
// POŚWIATA
  // lv_draw_line_dsc_t glow;
  // lv_draw_line_dsc_init(&glow);
  // glow.color = lv_color_hex(0x5A1018);   // ciemnoczerwona poświata, bez przezroczystości
  // glow.width = 20; glow.opa = LV_OPA_COVER;
  // glow.round_start = glow.round_end = 1;

  // lv_draw_line_dsc_t line = glow;
  // line.color = lv_color_hex(0xFF2020);
  // line.width = 12;

  lv_draw_line_dsc_t line;
  lv_draw_line_dsc_init(&line);
  line.color = lv_color_hex(0xFF2020);
  line.width = 12;
  line.opa = LV_OPA_COVER;
  line.round_start = line.round_end = 1;

// PĘTLA RYSOWANIA POŚWIATY
  // for (int i = 0; i < ROUTE_N - 1; i++)
  //   if (seg_vis[i]) lv_draw_line(ctx, &glow, &sp[i], &sp[i + 1]);

  // for (int i = 0; i < ROUTE_N - 1; i++)
  //   if (seg_vis[i]) lv_draw_line(ctx, &line, &sp[i], &sp[i + 1]);

  uint32_t t0 = micros();
  uint32_t drawn = 0;

  for (int i = 0; i < ROUTE_N - 1; i++) {
    if (seg_vis[i]) {
      lv_draw_line(ctx, &line, &sp[i], &sp[i + 1]);
      drawn++;
    }
  }

  draw_us += micros() - t0;
  segs += drawn;

  lv_draw_rect_dsc_t rd;
  lv_draw_rect_dsc_init(&rd);
  rd.bg_color = lv_color_white();
  lv_point_t tri[3] = {{(lv_coord_t)cx, (lv_coord_t)(cy - 31)},
                       {(lv_coord_t)(cx - 22), (lv_coord_t)(cy + 20)},
                       {(lv_coord_t)(cx + 22), (lv_coord_t)(cy + 20)}};
  lv_draw_polygon(ctx, &rd, tri, 3);
}


static void timer_cb(lv_timer_t *) {
  uint32_t now = millis();
  float dt = (now - last_ms) / 1000.0f;
  last_ms = now;
  if (dt > 0.2f) dt = 0.2f;

  sim_dist += SIM_SPEED_MS * dt;
  if (sim_dist >= total_len - 1) sim_dist = 0;

  pos_at(sim_dist, cur_x, cur_y);

  float ax, ay;
  pos_at(sim_dist + LOOKAHEAD_M, ax, ay);
  float target = atan2f(ax - cur_x, ay - cur_y);

  if (!heading_init) { heading = target; heading_init = true; }
  float diff = target - heading;
  while (diff > M_PI) diff -= 2 * M_PI;
  while (diff < -M_PI) diff += 2 * M_PI;
  heading += diff * (1.0f - expf(-dt / HEADING_TAU));
  
  static uint32_t tick = 0;
  if (++tick == 120) {
    Serial.printf("linie: %.1f ms/klatka, odcinkow rysowanych: %u/klatka\n",
                  draw_us / 120000.0f, (unsigned)(segs / 120));
    draw_us = 0; segs = 0; tick = 0;
  }

  lv_obj_invalidate(view);
}

void map_view_create(lv_obj_t *parent) {
  cum[0] = 0;
  for (int i = 1; i < ROUTE_N; i++) {
    float dx = ROUTE_PT[i][0] - ROUTE_PT[i - 1][0];
    float dy = ROUTE_PT[i][1] - ROUTE_PT[i - 1][1];
    cum[i] = cum[i - 1] + sqrtf(dx * dx + dy * dy);
  }
  total_len = cum[ROUTE_N - 1];

  view = lv_obj_create(parent);
  lv_obj_remove_style_all(view);
  lv_obj_set_size(view, lv_pct(100), lv_pct(100));
  lv_obj_clear_flag(view, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(view, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_move_background(view);

  last_ms = millis();
  lv_timer_create(timer_cb, 16, nullptr);
}