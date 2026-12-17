# Brush on the PC simulator. The same shape as the sibling app repos'
# Software/simulator: the app's real service (Software/Libs) and real GUI
# (Apps/LVGL-GUI) built for the host against the SDK's mock kernel, plus the
# SDK's simulator, LVGL port and SDL2 host.
#
#   UNA_SDK=/home/hermes/una-sdk cmake -S app/Software/simulator \
#       -B app/Software/simulator/build -G "Unix Makefiles" \
#       -DCMAKE_BUILD_TYPE=Debug && cmake --build app/Software/simulator/build -j4
#
# The binary lands in app/Software/simulator/build/bin/BrushSimulator.
cmake_minimum_required(VERSION 3.21)

if("$ENV{UNA_SDK}" STREQUAL "")
    message(FATAL_ERROR "UNA_SDK environment variable is not set. Point it at the SDK root.")
endif()

project(BrushSimulator C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

include($ENV{UNA_SDK}/cmake/una-simulator.cmake)

# LIBS_SOURCES, LIBS_INCLUDE_DIRS
include(${CMAKE_CURRENT_SOURCE_DIR}/../Libs/libs.cmake)

# GUI_APP_SOURCES, GUI_APP_INCLUDE_DIRS
include(${CMAKE_CURRENT_SOURCE_DIR}/../Apps/LVGL-GUI/lvgl-gui.cmake)

# Flat output directory, whatever the generator's per-config rules say, so the
# binary is always build/bin/BrushSimulator.
set(SIM_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${SIM_BIN_DIR}")
foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${cfg} CFG)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG} "${SIM_BIN_DIR}")
endforeach()

add_executable(BrushSimulator
    main.cpp
    ${GUI_APP_SOURCES}
    ${LIBS_SOURCES}
    ${UNA_SDK_SOURCES_SIMULATOR}
    ${UNA_SDK_SOURCES_SIMULATOR_SERVICE}
    ${UNA_SDK_SOURCES_SIMULATOR_LVGL}
)

target_include_directories(BrushSimulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${GUI_APP_INCLUDE_DIRS}
    ${LIBS_INCLUDE_DIRS}
    ${UNA_SDK_INCLUDE_DIRS_SIMULATOR}
    ${UNA_SDK_INCLUDE_DIRS_GUI_LVGL}
)

# The app's identity: the same id and version the .uapp manifest and the arm
# build use, so a simulated run cannot be mistaken for a different app.
target_compile_definitions(BrushSimulator PRIVATE
    ${UNA_SDK_DEFINES_SIMULATOR}
    ${UNA_SDK_DEFINES_GUI_LVGL}
    "LV_MEM_SIZE=(56U*1024U)"
    APP_ID="3AC5C409E55DB248"
    DEV_ID="UNA Simulator"
    BUILD_VERSION="0.1.0-sim"
)

find_package(Threads REQUIRED)
target_link_libraries(BrushSimulator PRIVATE Threads::Threads)
una_simulator_link_sdl2(BrushSimulator)

if(MSVC)
    target_compile_options(BrushSimulator PRIVATE /W3 /MP)
else()
    target_compile_options(BrushSimulator PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
