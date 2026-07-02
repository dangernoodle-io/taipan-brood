#include "brood.h"
#include "bb_clock.h"
#include "bb_lock.h"
#include "bb_log.h"
#include "bb_mdns.h"

#include <string.h>
#include <stdatomic.h>
#include <pthread.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

static const char *TAG = "brood_core";

// Must cover brood_ui_show()'s display render path (bb_display_clear /
// draw_text / flush) — confirmed via serial backtrace: a stack overflow
// in task brood_svc was hit on the first roster-dirty redraw at 3072B.
#define BROOD_SERVICE_TASK_STACK 8192
#define BROOD_SERVICE_TASK_PRIO  2
// Poll cadence for the roster-dirty flag — the mDNS callback context marks
// dirty and returns immediately; this task is where the redraw actually runs.
#define BROOD_SERVICE_TICK_MS    500

static brood_fleet_snapshot_t s_model;
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static bool s_running = false;

// ---------------------------------------------------------------------------
// Fleet roster — mDNS-discovered TaipanMiner peers. See brood.h for the
// design note (adapted from TaipanMiner's knot component).
// ---------------------------------------------------------------------------

static brood_peer_t     s_roster[BROOD_ROSTER_CAP];
static pthread_mutex_t  s_roster_lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_bool      s_roster_dirty = false;

static void on_peer_discovered(const bb_mdns_peer_t *peer, void *ctx)
{
    (void)ctx;
    if (!peer || peer->id.instance_name[0] == '\0') {
        return;
    }

    brood_peer_t new_peer = {0};
    strncpy(new_peer.id.instance_name, peer->id.instance_name, sizeof(new_peer.id.instance_name) - 1);
    strncpy(new_peer.id.hostname,      peer->id.hostname,      sizeof(new_peer.id.hostname) - 1);
    strncpy(new_peer.id.ip4,           peer->id.ip4,           sizeof(new_peer.id.ip4) - 1);
    new_peer.id.port = peer->id.port;
    new_peer.last_seen_ms = bb_clock_now_ms64();

    brood_roster_apply_txt(&new_peer, peer->txt, peer->txt_count);

    pthread_mutex_lock(&s_roster_lock);
    int slot = brood_roster_upsert(s_roster, BROOD_ROSTER_CAP, &new_peer);
    pthread_mutex_unlock(&s_roster_lock);

    if (slot >= 0) {
        atomic_store(&s_roster_dirty, true);
        bb_log_d(TAG, "roster upsert: %s (slot %d)", peer->id.instance_name, slot);
    } else {
        bb_log_w(TAG, "roster full, dropped %s", peer->id.instance_name);
    }
}

static void on_peer_removed(const char *instance_name, void *ctx)
{
    (void)ctx;
    if (!instance_name) {
        return;
    }

    pthread_mutex_lock(&s_roster_lock);
    int slot = brood_roster_remove(s_roster, BROOD_ROSTER_CAP, instance_name);
    pthread_mutex_unlock(&s_roster_lock);

    if (slot >= 0) {
        atomic_store(&s_roster_dirty, true);
        bb_log_i(TAG, "roster remove: %s (slot %d)", instance_name, slot);
    }
}

size_t brood_roster_snapshot(brood_peer_t *out, size_t cap)
{
    if (!out || cap == 0) {
        return 0;
    }

    pthread_mutex_lock(&s_roster_lock);
    size_t copied = brood_roster_snapshot_table(s_roster, BROOD_ROSTER_CAP, out, cap);
    pthread_mutex_unlock(&s_roster_lock);
    return copied;
}

bool brood_roster_take_dirty(void)
{
    return atomic_exchange(&s_roster_dirty, false);
}

#ifdef ESP_PLATFORM
static TaskHandle_t s_task = NULL;

// Redraws the roster whenever the mDNS discover/removed callbacks mark it
// dirty. Blit/render work belongs here, never in the callback context (wrong
// task, and bb_mdns callbacks run from bb_mdns's own dispatch task).
static void brood_service_task(void *arg)
{
    (void)arg;
    while (s_running) {
        vTaskDelay(pdMS_TO_TICKS(BROOD_SERVICE_TICK_MS));
        if (brood_roster_take_dirty()) {
            bb_err_t rc = brood_ui_show();
            if (rc != BB_OK && rc != BB_ERR_INVALID_STATE) {
                bb_log_w(TAG, "roster redraw failed: %d", (int)rc);
            }
        }
    }
    s_task = NULL;
    vTaskDelete(NULL);
}
#endif

void brood_fleet_snapshot(brood_fleet_snapshot_t *out)
{
    if (!out) return;
    BB_LOCKED_COPY(&s_lock, *out, s_model);
}

bool brood_fleet_is_stale(void)
{
    brood_fleet_snapshot_t snap;
    brood_fleet_snapshot(&snap);
    if (snap.last_frame_ms == 0) return true;
    uint64_t now = bb_clock_now_ms64();
    return (now - snap.last_frame_ms) > BROOD_STALE_MS;
}

bb_err_t brood_ingest_frame(const uint8_t *data, size_t len)
{
    (void)data;
    (void)len;
    // TODO(bb_sub_udp): the UDP beacon wire schema is undecided. Once the
    // subscriber component lands, parse data/len here, update s_model
    // under s_lock, and set last_frame_ms via bb_clock_now_ms64().
    return BB_ERR_UNSUPPORTED;
}

bb_err_t brood_service_start(void)
{
    if (s_running) return BB_OK;

    pthread_mutex_lock(&s_lock);
    memset(&s_model, 0, sizeof(s_model));
    pthread_mutex_unlock(&s_lock);

    pthread_mutex_lock(&s_roster_lock);
    memset(s_roster, 0, sizeof(s_roster));
    pthread_mutex_unlock(&s_roster_lock);
    atomic_store(&s_roster_dirty, false);

    // Browse TaipanMiner's service type. Must run after bb_mdns_init()
    // (already called in app_main before brood_service_start). brood
    // advertises "_brood", not "_taipanminer" — it is never seen by
    // knot on TM devices and never sees itself here.
    bb_err_t mdns_rc = bb_mdns_browse_start("_taipanminer", "_tcp",
                                            on_peer_discovered,
                                            on_peer_removed,
                                            NULL);
    if (mdns_rc != BB_OK) {
        bb_log_e(TAG, "failed to start mdns browse: %d", (int)mdns_rc);
        return mdns_rc;
    }

    s_running = true;

#ifdef ESP_PLATFORM
    BaseType_t rc = xTaskCreate(brood_service_task, "brood_svc",
                                BROOD_SERVICE_TASK_STACK, NULL,
                                BROOD_SERVICE_TASK_PRIO, &s_task);
    if (rc != pdPASS) {
        s_running = false;
        bb_mdns_browse_stop("_taipanminer", "_tcp");
        bb_log_e(TAG, "failed to start service task");
        return BB_ERR_NO_MEM;
    }
#endif

    bb_log_i(TAG, "service started");
    return BB_OK;
}

void brood_service_stop(void)
{
    if (!s_running) return;
    s_running = false;
    bb_mdns_browse_stop("_taipanminer", "_tcp");
    bb_log_i(TAG, "service stopped");
}

const brood_app_descriptor_t brood_app_descriptor = {
    .name          = "brood",
    .service_start = brood_service_start,
    .service_stop  = brood_service_stop,
    .ui_show       = brood_ui_show,
    .ui_hide       = brood_ui_hide,
};
