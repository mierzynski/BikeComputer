#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include "map_view.h"

static const int N = 12;
static const float ROUTE_X[N] = {-60,-40,-10, 20, 50, 70, 40, 10,-20,-50,-70,-60};
static const float ROUTE_Y[N] = {-150,-90,-60,-20, 10, 70,120,160,200,230,260,300};

static float heading = 0;
static lv_obj_t *view = nullptr;

static void draw_cb(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(view, &a);

  const int cx = a.x1 + lv_obj_get_width(view) / 2;
  const int cy = a.y1 + (lv_obj_get_height(view) * 72) / 100;  // strzałka w dolnej części
  const float s = sinf(heading), c = cosf(heading);

  lv_point_t p[N];
  for (int i = 0; i < N; i++) {
      p[i].x = cx + (lv_coord_t)(ROUTE_X[i] * c - ROUTE_Y[i] * s);
      p[i].y = cy + (lv_coord_t)(ROUTE_X[i] * s + ROUTE_Y[i] * c);
  }

  lv_draw_line_dsc_t glow;
  lv_draw_line_dsc_init(&glow);
  glow.color = lv_color_hex(0xFF2020);
  glow.width = 9; glow.opa = LV_OPA_30;
  glow.round_start = glow.round_end = 1;

  lv_draw_line_dsc_t line = glow;
  line.width = 4; line.opa = LV_OPA_COVER;

  for (int i = 0; i < N - 1; i++) lv_draw_line(ctx, &glow, &p[i], &p[i + 1]);
  for (int i = 0; i < N - 1; i++) lv_draw_line(ctx, &line, &p[i], &p[i + 1]);

  lv_draw_rect_dsc_t rd;
  lv_draw_rect_dsc_init(&rd);
  rd.bg_color = lv_color_white();
  lv_point_t tri[3] = {{(lv_coord_t)cx, (lv_coord_t)(cy - 14)},
                       {(lv_coord_t)(cx - 10), (lv_coord_t)(cy + 10)},
                       {(lv_coord_t)(cx + 10), (lv_coord_t)(cy + 10)}};
  lv_draw_polygon(ctx, &rd, tri, 3);
}

static void timer_cb(lv_timer_t *) {
  heading += 0.03f;
  lv_obj_invalidate(view);
}

void map_view_create(lv_obj_t *parent) {
  view = lv_obj_create(parent);
  lv_obj_remove_style_all(view);
  lv_obj_set_size(view, lv_pct(100), lv_pct(100));
  lv_obj_clear_flag(view, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(view, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_move_background(view);
  lv_timer_create(timer_cb, 16, nullptr);
}