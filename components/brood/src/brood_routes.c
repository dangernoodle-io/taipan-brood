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

static bb_err_t fleet_get_handler(bb_http_request_t *req)
{
    brood_peer_t peers[BROOD_ROSTER_CAP];
    size_t count = brood_roster_snapshot(peers, BROOD_ROSTER_CAP);

    bb_http_json_stream_t stream;
    bb_err_t rc = bb_http_resp_json_arr_begin(req, &stream);
    if (rc != BB_OK) return rc;

    for (size_t i = 0; i < count; i++) {
        const brood_peer_t *p = &peers[i];
        bb_json_t item = bb_json_obj_new();
        if (!item) continue;  // OOM: skip entry, don't abort the whole stream
        const char *host = p->id.hostname[0] ? p->id.hostname : p->id.instance_name;
        bb_json_obj_set_string(item, "hostname", host);
        bb_json_obj_set_string(item, "board", p->board);
        bb_json_obj_set_string(item, "version", p->version);
        bb_json_obj_set_string(item, "state", p->state);
        bb_json_obj_set_number(item, "last_seen_ms", (double)p->last_seen_ms);
        bb_http_resp_json_arr_emit(&stream, item);
        bb_json_free(item);
    }
    return bb_http_resp_json_arr_end(&stream);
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
