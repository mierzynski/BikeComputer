#include "board.h"
#include "ui.h"
#include "map_view.h"

void setup() {
  Serial.begin(115200);
  board_init();
  ui_init();
  map_view_create(ui_MAP);   // ekran z SquareLine
  lv_scr_load(ui_MAP);       // na czas testu, żeby ominąć MENU
  Serial.println("UI started");
}

void loop() {
  board_update();
  // tu logika aplikacji: GPS, prędkość, czujniki...
}