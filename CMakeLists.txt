cmake_minimum_required(VERSION 3.20)
project(TransportPark VERSION 1.0.0 LANGUAGES CXX)

option(TRANSPORTPARK_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
include(CTest)

add_library(transportpark
    src/money.cpp
    src/powertrain.cpp
    src/vehicle.cpp
    src/domain.cpp
    src/fleet.cpp
)
add_library(TransportPark::core ALIAS transportpark)
target_include_directories(transportpark PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(transportpark PUBLIC cxx_std_17)
set_target_properties(transportpark PROPERTIES CXX_EXTENSIONS OFF)

add_library(transportpark_options INTERFACE)
if(MSVC)
    target_compile_options(transportpark_options INTERFACE /W4 /permissive- /utf-8)
else()
    target_compile_options(transportpark_options INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()
if(TRANSPORTPARK_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(transportpark_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(transportpark_options INTERFACE -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "Sanitizers require GCC or Clang")
    endif()
endif()
target_link_libraries(transportpark PUBLIC transportpark_options)

add_library(transportpark_cli STATIC app/console.cpp)
target_include_directories(transportpark_cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(transportpark_cli PUBLIC TransportPark::core)

add_executable(fleet_app app/main.cpp)
target_link_libraries(fleet_app PRIVATE transportpark_cli)

add_executable(fleet_bridge app/bridge.cpp)
target_link_libraries(fleet_bridge PRIVATE transportpark_cli)

if(BUILD_TESTING)
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME dashboard_contracts COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/dashboard.py $<TARGET_FILE:fleet_bridge>)
    endif()
    add_executable(transportpark_tests tests/test_main.cpp)
    target_link_libraries(transportpark_tests PRIVATE TransportPark::core)
    add_test(NAME core_contracts COMMAND transportpark_tests)
    add_executable(transportpark_cli_tests tests/test_console.cpp)
    target_link_libraries(transportpark_cli_tests PRIVATE transportpark_cli)
    add_test(NAME cli_scenarios COMMAND transportpark_cli_tests)
    add_test(NAME demo_smoke COMMAND fleet_app --demo)
    add_test(NAME cli_help COMMAND fleet_app --help)
    add_test(NAME cli_process COMMAND ${CMAKE_COMMAND}
        -DAPP=$<TARGET_FILE:fleet_app> -DROOT=${CMAKE_CURRENT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_process.cmake)
endif()
