#include "nvs_flash.h"

#include "bb_display.h"
#include "bb_log.h"
#include "brood.h"

static const char *TAG = "brood_app";

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(bb_display_init());

    bb_err_t rc = brood_service_start();
    if (rc != BB_OK) {
        bb_log_e(TAG, "brood_service_start failed: %d", (int)rc);
    }

    rc = brood_ui_show();
    if (rc != BB_OK) {
        bb_log_e(TAG, "brood_ui_show failed: %d", (int)rc);
    }
}
