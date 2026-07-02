#pragma once

/* Elegoo ESP32-2432S028R ("CYD" — Cheap Yellow Display).
 * ESP32-WROOM-32E, 4 MB flash, ILI9341 320x240 TFT (SPI), XPT2046 touch
 * (unused). Pin map mirrors TaipanMiner's
 * components/board/include/boards/esp32_wroom32_cyd.h.
 *
 * bb_hw.h's BB_HW_BOARD_HEADER indirection makes this header globally
 * visible to every breadboard component compiled into the image (a full,
 * non-minimal ESP-IDF build compiles every component under
 * EXTRA_COMPONENT_DIRS, not just brood's dependency closure) — so it must
 * define every board macro any linked bb_* component expects, not only the
 * ones brood itself uses. */

#define BOARD_NAME "brood-esp32-wroom32-cyd"

#define PIN_LCD_MOSI   13
#define PIN_LCD_MISO   12
#define PIN_LCD_CLK    14
#define PIN_LCD_CS     15
#define PIN_LCD_DC      2
#define PIN_LCD_RST    -1   // no dedicated reset line on this board
#define PIN_LCD_BL     21   // backlight active-HIGH (see sdkconfig.defaults)
