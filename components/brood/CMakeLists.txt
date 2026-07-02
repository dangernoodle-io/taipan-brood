idf_component_register(
    SRCS
        "src/brood_core.c"
        "src/brood_ui.c"
    INCLUDE_DIRS "include"
    REQUIRES bb_core
    PRIV_REQUIRES bb_log bb_display)
