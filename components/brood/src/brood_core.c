#include "brood.h"
#include "bb_clock.h"
#include "bb_lock.h"
#include "bb_log.h"

#include <string.h>
#include <pthread.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

static const char *TAG = "brood_core";

#define BROOD_SERVICE_TASK_STACK 3072
#define BROOD_SERVICE_TASK_PRIO  2
#define BROOD_SERVICE_TICK_MS    5000

static brood_fleet_snapshot_t s_model;
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static bool s_running = false;

#ifdef ESP_PLATFORM
static TaskHandle_t s_task = NULL;

// Placeholder background task — no ingest transport is wired yet (TODO:
// bb_sub_udp). Reserved for future periodic housekeeping (e.g. evicting
// stale per-miner entries) once frames are actually arriving.
static void brood_service_task(void *arg)
{
    (void)arg;
    while (s_running) {
        vTaskDelay(pdMS_TO_TICKS(BROOD_SERVICE_TICK_MS));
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

    s_running = true;

#ifdef ESP_PLATFORM
    BaseType_t rc = xTaskCreate(brood_service_task, "brood_svc",
                                BROOD_SERVICE_TASK_STACK, NULL,
                                BROOD_SERVICE_TASK_PRIO, &s_task);
    if (rc != pdPASS) {
        s_running = false;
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
    bb_log_i(TAG, "service stopped");
}

const brood_app_descriptor_t brood_app_descriptor = {
    .name          = "brood",
    .service_start = brood_service_start,
    .service_stop  = brood_service_stop,
    .ui_show       = brood_ui_show,
    .ui_hide       = brood_ui_hide,
};
