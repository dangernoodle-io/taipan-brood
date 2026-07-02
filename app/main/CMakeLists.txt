idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES brood bb_display bb_display_ili9341 bb_log nvs_flash)
