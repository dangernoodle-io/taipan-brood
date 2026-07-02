idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES brood bb_display bb_display_ili9341 bb_log nvs_flash
             bb_init bb_wifi bb_nv bb_http bb_ota_push bb_ota_validator bb_mdns
             bb_diag bb_net_health)
