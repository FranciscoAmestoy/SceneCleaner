cmake_minimum_required(VERSION 3.16)

project(scene-cleaner VERSION 1.0.0)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find OBS libraries
# You may need to set OBS_SOURCE_DIR and OBS_BUILD_DIR when configuring
if(NOT DEFINED OBS_SOURCE_DIR)
    set(OBS_SOURCE_DIR "" CACHE PATH "Path to OBS Studio source directory")
endif()

if(NOT DEFINED OBS_BUILD_DIR)
    set(OBS_BUILD_DIR "" CACHE PATH "Path to OBS Studio build directory")
endif()

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS Widgets Core)

# Include OBS headers
include_directories(
    ${OBS_SOURCE_DIR}/libobs
    ${OBS_SOURCE_DIR}/frontend/api
    ${OBS_BUILD_DIR}/config
    ${OBS_BUILD_DIR}/libobs
)

# Link directories for OBS libraries
link_directories(
    ${OBS_BUILD_DIR}/libobs/RelWithDebInfo
    ${OBS_BUILD_DIR}/frontend/api/RelWithDebInfo
)

# Plugin source files
set(PLUGIN_SOURCES
    src/plugin-main.cpp
    src/window-scene-cleaner.cpp
    src/window-scene-cleaner.hpp
)

# Create the plugin shared library
add_library(${PROJECT_NAME} MODULE ${PLUGIN_SOURCES})

# Link libraries
target_link_libraries(${PROJECT_NAME}
    obs
    obs-frontend-api
    Qt6::Widgets
    Qt6::Core
)

# Set output name
set_target_properties(${PROJECT_NAME} PROPERTIES
    PREFIX ""
    OUTPUT_NAME "scene-cleaner"
)

# Windows-specific settings
if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        SUFFIX ".dll"
    )
endif()
