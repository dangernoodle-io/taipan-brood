idf_component_register(
    SRCS
        "src/brood_core.c"
        "src/brood_roster.c"
        "src/brood_ui.c"
        "src/brood_routes.c"
    INCLUDE_DIRS "include"
    REQUIRES bb_core bb_mdns
    PRIV_REQUIRES bb_log bb_display bb_http bb_json bb_init)
