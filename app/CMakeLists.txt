cmake_minimum_required(VERSION 3.16.0)
list(APPEND EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/../components"
    "${CMAKE_CURRENT_SOURCE_DIR}/.breadboard/components"
    # ESP-IDF platform impls split out of portable bb_event_ring/bb_event_routes
    # (breadboard PR #252/#257) — without these, link fails with undefined
    # references to bb_event_ring_now_us / bb_event_routes_port_{,un}lock.
    "${CMAKE_CURRENT_SOURCE_DIR}/.breadboard/platform/espidf/bb_event_ring_espidf"
    "${CMAKE_CURRENT_SOURCE_DIR}/.breadboard/platform/espidf/bb_event_routes_espidf"
    "${CMAKE_CURRENT_SOURCE_DIR}/.breadboard/platform/espidf/bb_ring_espidf")

# This is the only board today (esp32-wroom32-cyd / ILI9341); exclude the
# other bb_display_* backends so the IDF Component Manager doesn't try to
# resolve their platform-specific deps (bb_display_ek79007 is esp32p4-only)
# and so unused panel constructors don't race bb_display_init's
# first-success-wins probe loop.
set(EXCLUDE_COMPONENTS
    bb_display_ek79007
    bb_display_st77xx
    bb_display_ssd1306)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(brood)

include("${CMAKE_CURRENT_SOURCE_DIR}/.breadboard/cmake/bb_init.cmake")
bb_lint()
