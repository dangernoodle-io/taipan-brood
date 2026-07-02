// GET /api/fleet — serializes the mDNS-discovered fleet roster (see brood.h)
// as a JSON array of {hostname,board,version,state,last_seen_ms}. Mirrors
// TaipanMiner's /api/knot route shape (components/webui/src/routes.c,
// knot_handler), narrowed to brood's roster fields.
#include "brood.h"
#include "bb_http.h"
#include "bb_json.h"
#include "bb_init.h"
#include "bb_log.h"

static const char *TAG = "brood_routes";

// Snapshot scratch buffer for fleet_get_handler. BROOD_ROSTER_CAP entries of
// brood_peer_t is 5+ KB (see brood_ui.c's identical rationale for
// draw_roster's buffer) — far too large for a stack local against
// CONFIG_BB_HTTP_TASK_STACK_SIZE (6144 B default; this one array alone would
// consume ~83% of it, leaving no headroom for the bb_http/bb_json call
// chain). esp_http_server runs a single httpd worker task (no per-connection
// task pool), so this handler is never re-entered concurrently with itself —
// a static buffer is safe. Mirrors bb_mdns.c's s_dispatch_item pattern
// (heap-off-stack for an oversized snapshot).
static brood_peer_t s_fleet_peers[BROOD_ROSTER_CAP];

static bb_err_t fleet_get_handler(bb_http_request_t *req)
{
    // Roster mutex is held only inside brood_roster_snapshot() to copy into
    // s_fleet_peers; it is released before any JSON serialization or HTTP
    // send happens below, so the mutex is never held across a blocking call.
    size_t count = brood_roster_snapshot(s_fleet_peers, BROOD_ROSTER_CAP);

    // Single-shot response: build the whole array in one bb_json tree,
    // serialize once, and send it with one bb_http_resp_sendstr() call.
    // Mirrors bb_diag's boot_get_handler (components/bb_diag) shape,
    // generalized from object to array. Every path below reaches a send
    // call — a build/serialize failure still emits a valid (possibly empty)
    // array instead of leaving the httpd worker holding the connection open.
    bb_err_t type_err = bb_http_resp_set_type(req, "application/json");
    if (type_err != BB_OK) return type_err;

    bb_json_t arr = bb_json_arr_new();
    if (!arr) {
        return bb_http_resp_sendstr(req, "[]");
    }

    for (size_t i = 0; i < count; i++) {
        const brood_peer_t *p = &s_fleet_peers[i];
        bb_json_t item = bb_json_obj_new();
        if (!item) continue;  // OOM: skip entry, don't abort the whole array
        const char *host = p->id.hostname[0] ? p->id.hostname : p->id.instance_name;
        bb_json_obj_set_string(item, "hostname", host);
        bb_json_obj_set_string(item, "board", p->board);
        bb_json_obj_set_string(item, "version", p->version);
        bb_json_obj_set_string(item, "state", p->state);
        bb_json_obj_set_number(item, "last_seen_ms", (double)p->last_seen_ms);
        bb_json_arr_append_obj(arr, item);  // transfers ownership of item
    }

    char *json_str = bb_json_serialize(arr);
    bb_json_free(arr);
    if (!json_str) {
        return bb_http_resp_sendstr(req, "[]");
    }

    bb_err_t err = bb_http_resp_sendstr(req, json_str);
    bb_json_free_str(json_str);
    return err;
}

static const bb_route_response_t s_fleet_get_responses[] = {
    { 200, "application/json",
      "{\"type\":\"array\","
      "\"items\":{\"type\":\"object\","
      "\"properties\":{"
      "\"hostname\":{\"type\":\"string\"},"
      "\"board\":{\"type\":\"string\"},"
      "\"version\":{\"type\":\"string\"},"
      "\"state\":{\"type\":\"string\"},"
      "\"last_seen_ms\":{\"type\":\"integer\"}},"
      "\"required\":[\"hostname\",\"last_seen_ms\"]}}",
      "fleet roster: TaipanMiner peers discovered via mDNS (_taipanminer._tcp)" },
    { 0 },
};

static const bb_route_t s_fleet_get_route = {
    .method    = BB_HTTP_GET,
    .path      = "/api/fleet",
    .tag       = "brood",
    .summary   = "Fleet roster: TaipanMiner peers discovered via mDNS",
    .responses = s_fleet_get_responses,
    .handler   = fleet_get_handler,
};

static bb_err_t brood_routes_init(bb_http_handle_t server)
{
    if (!server) return BB_ERR_INVALID_ARG;
    bb_err_t err = bb_http_register_described_route(server, &s_fleet_get_route);
    if (err != BB_OK) return err;
    bb_log_i(TAG, "registered /api/fleet");
    return BB_OK;
}

BB_INIT_REGISTER(brood_routes, brood_routes_init);
