#pragma once

// Inicjalizuje LCD, dotyk i LVGL (wyświetlacz + wejście).
// Po wywołaniu można tworzyć UI, np. ui_init().
void board_init();

// Wywołuj w loop().
void board_update();