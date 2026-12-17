/**
 ******************************************************************************
 * @file    ConfigurationSimulator.hpp
 * @brief   Which simulated sensors the mock kernel registers, for the Brush
 *          simulator.
 *
 * The SDK's Libs/Source/Simulator/Components/InstanceSensorLayer.cpp includes
 * this file by the path "../../simulator/ConfigurationSimulator.hpp", resolved
 * against Software/Libs/Header on the include path - i.e. it must live at
 * Software/simulator/ConfigurationSimulator.hpp, as it does in the sibling app
 * repos. It is not optional: the constructor and handlerButtons() use the
 * macros below outside any #if.
 *
 * Brush times brushing; it does not sense the brush and declares no
 * requiredHardware in app-manifest.json, so every simulated sensor is switched
 * off. Turning one on here would make the simulator register a driver the app
 * never asks for and, for the heart rate, drift the widget the parallel faces
 * work may add. The script steps (hr, battery, pressure, gps, wrist) still
 * parse and are simply not observed.
 ******************************************************************************
 */

#ifndef BRUSH_CONFIG_SIMULATOR_HPP
#define BRUSH_CONFIG_SIMULATOR_HPP

// GPS: no route, no fix.
#define GSP_SIM_ENABLE               0
#define GSP_SIM_SPEED_MIN            0
#define GPS_SIM_SPEED_BASE           0
#define GPS_SIM_SPEED_MAX            0
#define GPS_SIM_TIME_SEACH_SATELLITE 0

// Heart rate
#define HEAT_RATE_SIM_ENABLE        0
#define HEAT_RATE_SIM_MIN_HR        0
#define HEAT_RATE_SIM_MAX_HR        0
#define HEAT_RATE_SIM_TYPE_TRAINING 0

// Pressure (the driver is registered regardless; the value is unused)
#define PRESSURE_SIM_ENABLE       0
#define PRESSURE_SIM_PRESS_VALLUE 1013.0

// Battery level
#define BATT_LEVEL_SIM_ENABLE      0
#define BATT_LEVEL_SIM_START_VALUE 100
#define BATT_LEVEL_SIM_STEP_VALUE  0.0

// IMU wrist motion: no key watches for a wrist raise.
#define IMU_WRIST_SIM_ENABLE           0
#define IMU_WRIST_SIM_WRIST_DETECT_KEY 0

// IMU step counter
#define IMU_STEP_COUNTER_SIM_ENABLE        0
#define IMU_STEP_COUNTER_SIM_STRIDE_LENGTH 0

// IMU running cadence
#define IMU_RUNNING_CADENCE_SIM_ENABLE 0

#endif  // BRUSH_CONFIG_SIMULATOR_HPP
