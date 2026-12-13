cmake_minimum_required(VERSION 3.16)

if(GAUGE_REQUIRE_SELECTION)
    message(FATAL_ERROR
        "Select a board preset and gauge type. Use tools\\build-and-flash.ps1 or "
        "idf.py --preset square-40 -DGAUGE_TYPE=oil-pressure build.")
endif()

set(GAUGE_BOARD "" CACHE STRING "Gauge board profile")
set_property(CACHE GAUGE_BOARD PROPERTY STRINGS "square-40" "round-21")
if(NOT GAUGE_BOARD STREQUAL "square-40" AND NOT GAUGE_BOARD STREQUAL "round-21")
    message(FATAL_ERROR "Unknown GAUGE_BOARD '${GAUGE_BOARD}'; choose square-40 or round-21.")
endif()

set(GAUGE_TYPE "" CACHE STRING "Gauge type")
set_property(CACHE GAUGE_TYPE PROPERTY STRINGS "oil-pressure" "rpm" "voltage" "water-temp")
if(NOT GAUGE_TYPE STREQUAL "oil-pressure" AND NOT GAUGE_TYPE STREQUAL "rpm" AND
   NOT GAUGE_TYPE STREQUAL "voltage" AND NOT GAUGE_TYPE STREQUAL "water-temp")
    message(FATAL_ERROR "Select GAUGE_TYPE: oil-pressure, rpm, voltage, or water-temp.")
endif()

if(DEFINED GAUGE_OIL_SENSOR)
    message(WARNING
        "GAUGE_OIL_SENSOR is no longer supported and will be ignored. "
        "Oil pressure always uses Simplified Dash Generic Sensor 1.")
    unset(GAUGE_OIL_SENSOR CACHE)
    unset(GAUGE_OIL_SENSOR)
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(newhaven_nhd_4_0_480480af_msxp)
