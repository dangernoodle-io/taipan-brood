#pragma once

/*
 * brood — fleet-stats dashboard app core.
 *
 * An app = core (always-enabled: model + ingest seam) + ui (foreground:
 * renders the model) + a forward-looking descriptor. Split lifecycle:
 * service_start/service_stop (long-lived, background) vs ui_show/ui_hide
 * (foreground). Standalone firmware IS the host today and calls the
 * lifecycle functions directly — there is no bb_app registry yet (future
 * breadboard/bb-arena dependency); brood_app_descriptor exists so that
 * wiring is a drop-in once one lands.
 *
 * brood owns its own fleet model. It will consume host-owned transport
 * subscribers (bb_sub_udp / bb_sub_mqtt) later; for now brood_ingest_frame()
 * is a stubbed seam — the UDP beacon wire schema is undecided and no
 * transport component exists yet. Do NOT fabricate fake miners/data; the UI
 * renders an honest empty state until a real transport is wired.
 *
 * The model is concurrency-safe: a background service task (writer) and the
 * UI (reader) share it via a mutex (see brood_fleet_snapshot()).
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "bb_core.h"
#include "bb_mdns.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// Fleet model
// ---------------------------------------------------------------------------

#define BROOD_MINER_ID_MAX 32
#define BROOD_MAX_MINERS   16

// Config bridge: CONFIG_BROOD_STALE_MS -> BROOD_STALE_MS, C default below.
// Never shadow the generated Kconfig symbol with a bare #ifndef.
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#ifdef CONFIG_BROOD_STALE_MS
#define BROOD_STALE_MS CONFIG_BROOD_STALE_MS
#endif
#endif
#ifndef BROOD_STALE_MS
#define BROOD_STALE_MS (30U * 1000U)
#endif

typedef struct {
    char     id[BROOD_MINER_ID_MAX];
    double   hashrate;      // H/s
    uint64_t last_seen_ms;  // bb_clock_now_ms64() at last update, 0 = unset
} brood_miner_t;

// Concurrency-safe snapshot of the fleet: written by the background service
// task (brood_ingest_frame), read by the UI (brood_fleet_snapshot).
typedef struct {
    brood_miner_t miners[BROOD_MAX_MINERS];
    size_t   miner_count;
    double   hashrate_total;
    uint64_t last_frame_ms;  // 0 = no frame ever received
} brood_fleet_snapshot_t;

// Copy the current fleet model into *out. Mutex-protected read; safe to call
// from any task, including concurrently with brood_ingest_frame().
void brood_fleet_snapshot(brood_fleet_snapshot_t *out);

// True if the fleet has never received a frame, or the last frame is older
// than BROOD_STALE_MS.
bool brood_fleet_is_stale(void);

// ---------------------------------------------------------------------------
// Fleet roster — mDNS-discovered TaipanMiner peers ("_taipanminer._tcp")
// ---------------------------------------------------------------------------
//
// Adapted from TaipanMiner's knot component (TaipanMiner/components/knot —
// TM-local, not linked here): same peer-table shape and TXT-parse convention
// (worker/board/version/state TXT keys), narrowed to the fields the roster
// UI needs. brood browses TaipanMiner's service type but advertises its own
// "_brood" identity (see app/main/main.c), so it never appears in its own
// roster and stays invisible to knot on TM devices.

#define BROOD_ROSTER_CAP       32
#define BROOD_PEER_BOARD_MAX   24
#define BROOD_PEER_VERSION_MAX 24
#define BROOD_PEER_STATE_MAX   16

typedef struct {
    bb_mdns_identity_t id;       // instance_name, hostname, ip4, port
    char     board[BROOD_PEER_BOARD_MAX];
    char     version[BROOD_PEER_VERSION_MAX];
    char     state[BROOD_PEER_STATE_MAX];
    uint64_t last_seen_ms;       // bb_clock_now_ms64() at last update
} brood_peer_t;

// Pure table operations (host-testable, no ESP wiring) — mirrors
// TaipanMiner's knot_table_* shape, narrowed to brood_peer_t's fields.

// Insert/update a peer by instance_name. Returns slot index, or -1 if the
// table is full and instance_name isn't already present.
int brood_roster_upsert(brood_peer_t *table, size_t cap, const brood_peer_t *peer);

// Remove a peer by instance_name. Returns slot index removed, or -1 if not found.
int brood_roster_remove(brood_peer_t *table, size_t cap, const char *instance_name);

// Copy non-empty entries from table into out. Returns count copied.
size_t brood_roster_snapshot_table(const brood_peer_t *table, size_t cap,
                                   brood_peer_t *out, size_t out_cap);

// Populate board/version/state from TXT records. Unknown keys are ignored.
void brood_roster_apply_txt(brood_peer_t *peer, const bb_mdns_txt_t *txt, size_t txt_count);

// Snapshot the live roster (mutex-protected). Safe to call from any task,
// including concurrently with the mDNS discover/removed callbacks.
size_t brood_roster_snapshot(brood_peer_t *out, size_t cap);

// True if the roster changed (peer added/removed/updated) since the last
// call to this function, which atomically clears the flag. Consumed by
// brood_service_task to decide whether to redraw — the mDNS callback
// context marks dirty but must never do blit/render work itself.
bool brood_roster_take_dirty(void);

// ---------------------------------------------------------------------------
// Ingest seam
// ---------------------------------------------------------------------------

// TODO(bb_sub_udp): the UDP beacon wire schema is undecided and bb_sub_udp
// does not exist yet. Once it lands, its receive callback will call this
// with the raw frame; the parser will update the fleet model under lock and
// set last_frame_ms via bb_clock_now_ms64(). For now this is a stub that
// does not touch the model and always returns BB_ERR_UNSUPPORTED.
bb_err_t brood_ingest_frame(const uint8_t *data, size_t len);

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

// Starts the background service (fleet model init + placeholder task).
// Idempotent — calling while already running returns BB_OK without effect.
bb_err_t brood_service_start(void);

// Stops the background service. Idempotent.
void brood_service_stop(void);

// Renders the brood screen (title + honest empty state) via bb_display.
// Requires bb_display_init() to have already run; returns
// BB_ERR_INVALID_STATE (and logs) if the display backend isn't ready.
bb_err_t brood_ui_show(void);

// Clears the brood screen. No-op if it was never shown or the display isn't
// ready.
void brood_ui_hide(void);

// ---------------------------------------------------------------------------
// App descriptor — forward-looking shape for a future bb_app registry.
// Nothing dereferences this today; the standalone host calls the lifecycle
// functions above directly.
// ---------------------------------------------------------------------------

typedef struct {
    const char *name;
    bb_err_t (*service_start)(void);
    void     (*service_stop)(void);
    bb_err_t (*ui_show)(void);
    void     (*ui_hide)(void);
} brood_app_descriptor_t;

extern const brood_app_descriptor_t brood_app_descriptor;

#ifdef __cplusplus
}
#endif
