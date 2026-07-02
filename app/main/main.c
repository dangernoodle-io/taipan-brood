#include "nvs_flash.h"

#include "bb_display.h"
#include "bb_log.h"
#include "bb_mdns.h"
#include "bb_net_health.h"
#include "bb_nv.h"
#include "bb_ota_validator.h"
#include "bb_init.h"
#include "brood.h"

static const char *TAG = "brood_app";

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());

    // EARLY tier: bb_nv (NVS config layer) + bb_wifi STA autoinit from
    // stored creds (bb_cfg/wifi_ssid, bb_cfg/wifi_pass).
    ESP_ERROR_CHECK(bb_init_init_early());

    // Explicit mDNS identity (CONFIG_BB_MDNS_AUTOREGISTER=n — bb_mdns's
    // default identity is "bsp-device-<mac>" / "_bsp", it does NOT read the
    // NVS hostname). Own "_brood" service type keeps brood out of
    // TaipanMiner's "_taipanminer" knot namespace: brood advertises "_brood"
    // and separately *browses* "_taipanminer" (brood_service_start, below)
    // to build its fleet roster — since brood never advertises under
    // "_taipanminer" it never sees itself in that roster, and knot on TM
    // devices never sees brood.
    {
        const char *hostname = bb_nv_config_hostname();
        bb_mdns_set_hostname((hostname && hostname[0]) ? hostname : "brood");
        bb_mdns_set_service_type("_brood");
        bb_mdns_set_instance_name("brood");
        bb_mdns_init();
    }

    ESP_ERROR_CHECK(bb_display_init());

    bb_err_t rot_rc = bb_display_set_rotation(90);        // swap_xy=true landscape
    if (rot_rc != BB_OK) {
        bb_log_w(TAG, "bb_display_set_rotation failed: %d", (int)rot_rc);
    }

    bb_err_t mirror_rc = bb_display_set_mirror(false, false);  // -> swap_xy=T, mirror_x=F, mirror_y=F (correct for this CYD mounting)
    if (mirror_rc != BB_OK) {
        bb_log_w(TAG, "bb_display_set_mirror failed: %d", (int)mirror_rc);
    }

    // Register the /api/health "net" section before the HTTP server starts
    // (bb_init_init() autostarts it) — the health section table is frozen
    // once the server is up.
    bb_net_health_register_health();

    // Regular tier: starts httpd and registers routes (OTA push, OTA
    // mark-valid, wifi, mdns, ...). bb_net_health's evaluator autostarts at
    // PRE_HTTP (CONFIG_BB_NET_HEALTH_AUTOSTART=y default), delivering the
    // net_state heartbeat and /api/diag/net (route auto-registered, reads
    // the evaluator's cache) without needing bb_net_health_attach_sse() —
    // brood doesn't consume the "net.health" SSE stream, so it's dropped.
    ESP_ERROR_CHECK(bb_init_init());

    // Confirm this image booted OK; cancels the bootloader rollback timer.
    bb_err_t ota_rc = bb_ota_mark_valid("boot ok");
    if (ota_rc != BB_OK && ota_rc != BB_ERR_INVALID_STATE) {
        bb_log_w(TAG, "bb_ota_mark_valid failed: %d", (int)ota_rc);
    }

    bb_err_t rc = brood_service_start();
    if (rc != BB_OK) {
        bb_log_e(TAG, "brood_service_start failed: %d", (int)rc);
    }

    rc = brood_ui_show();
    if (rc != BB_OK) {
        bb_log_e(TAG, "brood_ui_show failed: %d", (int)rc);
    }
}
