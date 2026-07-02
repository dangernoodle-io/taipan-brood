#include "brood.h"
#include "bb_display.h"
#include "bb_log.h"

#include <stdio.h>

static const char *TAG = "brood_ui";

// RGB565 colors
#define COLOR_BLACK 0x0000
#define COLOR_WHITE 0xFFFF
#define COLOR_AMBER 0xC3A0
#define COLOR_GRAY  0x7BEF

#define ROSTER_ROW_H  10
#define ROSTER_LINE_MAX 64

static bool s_shown = false;

// Snapshot scratch buffer for draw_roster. BROOD_ROSTER_CAP entries of
// brood_peer_t is 5+ KB — larger than BROOD_SERVICE_TASK_STACK (3072 B,
// brood_core.c) outright, so this MUST NOT be a stack local: a stack array
// this size guarantees an overflow the first time the roster has entries and
// a redraw fires. draw_roster only ever runs on the single brood_svc task
// (never re-entrant), so a static buffer is safe. Mirrors bb_mdns.c's
// s_dispatch_item pattern (heap-off-stack for an oversized snapshot).
static brood_peer_t s_roster_peers[BROOD_ROSTER_CAP];

// Renders the fleet roster as a list (hostname / board / version / state);
// empty state = "brood" title + "no miners". Called from brood_ui_show()
// (initial render) and from the service task on a roster-dirty redraw —
// never from the mDNS callback context.
static void draw_roster(void)
{
    // Roster mutex is held only inside brood_roster_snapshot() to copy into
    // s_roster_peers; released before any display/blit work below, so the
    // mutex is never held across a blocking call.
    size_t count = brood_roster_snapshot(s_roster_peers, BROOD_ROSTER_CAP);

    bb_display_draw_text(4, 4, "brood", NULL, COLOR_AMBER, COLOR_BLACK);

    if (count == 0) {
        bb_display_draw_text(4, 24, "no miners", &bb_display_font_5x8, COLOR_GRAY, COLOR_BLACK);
        return;
    }

    int16_t y = 24;
    uint16_t height = bb_display_height();
    for (size_t i = 0; i < count && (uint16_t)y < height; i++) {
        const brood_peer_t *p = &s_roster_peers[i];
        const char *host = p->id.hostname[0] ? p->id.hostname : p->id.instance_name;
        char line[ROSTER_LINE_MAX];
        snprintf(line, sizeof(line), "%s %s %s %s",
                 host,
                 p->board[0]   ? p->board   : "?",
                 p->version[0] ? p->version : "?",
                 p->state[0]   ? p->state   : "?");
        bb_display_draw_text(4, y, line, &bb_display_font_5x8, COLOR_WHITE, COLOR_BLACK);
        y += ROSTER_ROW_H;
    }
}

bb_err_t brood_ui_show(void)
{
    if (!bb_display_ready()) {
        bb_log_w(TAG, "display not ready — skipping render");
        return BB_ERR_INVALID_STATE;
    }

    bb_display_clear(COLOR_BLACK);
    draw_roster();
    bb_display_flush();
    s_shown = true;
    bb_log_d(TAG, "shown");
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
