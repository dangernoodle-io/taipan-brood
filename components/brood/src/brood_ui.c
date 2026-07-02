#include "brood.h"
#include "bb_display.h"
#include "bb_log.h"

static const char *TAG = "brood_ui";

// RGB565 colors
#define COLOR_BLACK 0x0000
#define COLOR_WHITE 0xFFFF
#define COLOR_AMBER 0xC3A0
#define COLOR_GRAY  0x7BEF

static bool s_shown = false;

bb_err_t brood_ui_show(void)
{
    if (!bb_display_ready()) {
        bb_log_w(TAG, "display not ready — skipping render");
        return BB_ERR_INVALID_STATE;
    }

    bb_display_clear(COLOR_BLACK);

    // Honest empty state — no fake miners/data. Ingest is a stubbed seam
    // (TODO: bb_sub_udp), so the fleet model is always empty at this point.
    bb_display_draw_text(20, 20, "brood", NULL, COLOR_AMBER, COLOR_BLACK);
    bb_display_draw_text(20, 60, "waiting for fleet...", NULL, COLOR_WHITE, COLOR_BLACK);
    bb_display_draw_text(20, 90, "0 miners online", NULL, COLOR_GRAY, COLOR_BLACK);

    // TODO: device IP / wifi status placeholder — wifi bring-up is out of
    // scope for this scaffold (main.c does not init bb_wifi yet).
    bb_display_draw_text(20, 120, "wifi: not configured", NULL, COLOR_GRAY, COLOR_BLACK);

    bb_display_flush();
    s_shown = true;
    bb_log_i(TAG, "shown");
    return BB_OK;
}

void brood_ui_hide(void)
{
    if (!s_shown) return;
    if (bb_display_ready()) {
        bb_display_clear(COLOR_BLACK);
        bb_display_flush();
    }
    s_shown = false;
    bb_log_i(TAG, "hidden");
}
