idf_component_register(
    SRCS
        "src/brood_core.c"
        "src/brood_roster.c"
        "src/brood_ui.c"
        "src/brood_routes.c"
    INCLUDE_DIRS "include"
    REQUIRES bb_core bb_mdns
    PRIV_REQUIRES bb_log bb_display bb_http bb_json bb_init)

# brood_routes.c self-registers via BB_INIT_REGISTER(brood_routes, ...), a
# constructor-only translation unit with no external symbol references.
# PlatformIO's espidf builder strips ESP-IDF's WHOLE_ARCHIVE flag, so
# --gc-sections silently discards this .o (and /api/fleet along with it)
# unless force-kept. See breadboard's cmake/bb_init.cmake and CLAUDE.md
# "Registry (handler-lifecycle)".
include("${CMAKE_CURRENT_LIST_DIR}/../../app/.breadboard/cmake/bb_init.cmake")
bb_init_force_register(${COMPONENT_LIB} brood_routes)
