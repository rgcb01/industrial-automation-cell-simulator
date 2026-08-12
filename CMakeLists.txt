cmake_minimum_required(VERSION 3.16)
project(industrial_automation_cell_simulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(cell_core
    src/cli/CliOptions.cpp
    src/control/CellController.cpp
    src/control/Interlocks.cpp
    src/faults/FaultManager.cpp
    src/io/IOManager.cpp
    src/integration/VirtualPlcCell.cpp
    src/metrics/CycleMetrics.cpp
    src/plant/DigitalPlant.cpp
    src/plc/LadderController.cpp
    src/plc/ModbusClient.cpp
    src/plc/PlcIoMap.cpp
    src/simulation/CellSimulator.cpp
    src/simulation/FaultInjector.cpp
    src/simulation/Part.cpp
)

target_include_directories(cell_core PUBLIC src)
if(WIN32)
    target_link_libraries(cell_core PUBLIC ws2_32)
endif()

add_executable(cell_simulator src/main.cpp)
target_link_libraries(cell_simulator PRIVATE cell_core)

add_executable(plc_cell_simulator src/plc_main.cpp)
target_link_libraries(plc_cell_simulator PRIVATE cell_core)

enable_testing()
add_executable(cell_tests tests/test_main.cpp)
target_link_libraries(cell_tests PRIVATE cell_core)
add_test(NAME cell_tests COMMAND cell_tests)
