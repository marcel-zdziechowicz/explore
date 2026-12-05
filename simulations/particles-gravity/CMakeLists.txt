cmake_minimum_required(VERSION 4.4.2)
project(particles-gravity-simulation)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_MESSAGE_LOG_LEVEL WARNING)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

add_library(simulation SHARED simulation.cpp)

set_target_properties(simulation PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)

target_include_directories(simulation PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../../explore/include"
)

target_link_libraries(simulation PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../../build/libexplore-core.so"
)

target_compile_options(simulation PRIVATE -Wall -Wextra -Wpedantic)
target_link_options(simulation PRIVATE -Wl,--no-undefined)
