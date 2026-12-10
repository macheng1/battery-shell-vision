cmake_minimum_required(VERSION 3.16)

project(battery_shell_hmi VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Qt 6 Widgets first. Qt 5 is accepted when Qt 6 is not installed.
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

set(BSV_SOURCES
    src/main.cpp
    src/acquisition/FileImageAcquisition.cpp
    src/algorithm/StubAlgorithmService.cpp
    src/decision/StubFusionDecision.cpp
    src/plc/StubPlcGateway.cpp
    src/trace/StubResultStore.cpp
    src/recipe/StubRecipeProvider.cpp
    src/pipeline/InspectionPipeline.cpp
    src/app/ImagePane.cpp
    src/app/MainWindow.cpp
    src/app/SmokeTest.cpp
    resources/resources.qrc
)

add_executable(battery-shell-hmi ${BSV_SOURCES})

target_include_directories(battery-shell-hmi PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(battery-shell-hmi PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(battery-shell-hmi PRIVATE -Wall -Wextra -Wpedantic)
endif()

# A console-less subsystem matches a desktop HMI on Windows.
# --smoke still returns an exit code; build with a terminal when you need its log.
if(WIN32)
    set_target_properties(battery-shell-hmi PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

message(STATUS "battery-shell-hmi using Qt ${QT_VERSION}")
