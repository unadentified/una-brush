cmake_minimum_required(VERSION 3.10)
project(brush-host-tests C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The app's own logic is deliberately SDK-free: no watch, no SDK, no toolchain,
# no SDL2 - only the app's own headers. That is what makes it the fast signal,
# and what lets it run on a machine that cannot build a .uapp at all.
list(APPEND TEST_INCLUDE_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs/Header
)

set(LIBS_SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../Software/Libs/Sources)

# One executable per area of the logic, each linking only the source it needs.
add_executable(timer_test timer_test.cpp
    ${LIBS_SOURCES}/BrushTimer.cpp)
target_include_directories(timer_test PRIVATE ${TEST_INCLUDE_DIRS})

add_executable(session_test session_test.cpp
    ${LIBS_SOURCES}/Session.cpp)
target_include_directories(session_test PRIVATE ${TEST_INCLUDE_DIRS})

add_executable(streak_test streak_test.cpp
    ${LIBS_SOURCES}/Session.cpp
    ${LIBS_SOURCES}/Streak.cpp)
target_include_directories(streak_test PRIVATE ${TEST_INCLUDE_DIRS})

add_executable(csv_test csv_test.cpp
    ${LIBS_SOURCES}/Session.cpp
    ${LIBS_SOURCES}/Streak.cpp
    ${LIBS_SOURCES}/Csv.cpp)
target_include_directories(csv_test PRIVATE ${TEST_INCLUDE_DIRS})

# The four faces' figures, built from the session list alone. Faces.cpp needs
# Streak.cpp (the streak and the local day) and Session.cpp (the record type's
# store), and nothing else - no SDK, no clock.
add_executable(faces_test faces_test.cpp
    ${LIBS_SOURCES}/Session.cpp
    ${LIBS_SOURCES}/Streak.cpp
    ${LIBS_SOURCES}/Faces.cpp)
target_include_directories(faces_test PRIVATE ${TEST_INCLUDE_DIRS})
