cmake_minimum_required(VERSION 4.4.2)
project(Explore LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# DEPENDENCIES

find_package(Clang REQUIRED CONFIG)

set(FETCHCONTENT_BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dependencies" CACHE PATH "" FORCE)
include(FetchContent)


FetchContent_Declare(cli11
	GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
	GIT_TAG v2.7.2
	GIT_SHALLOW TRUE
)

FetchContent_Declare(tomlplusplus
	GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
	GIT_TAG v3.4.0
	GIT_SHALLOW TRUE
)

FetchContent_Declare(Taskflow
	GIT_REPOSITORY https://github.com/taskflow/taskflow.git
	GIT_TAG v4.1.0
	GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(cli11 tomlplusplus Taskflow)

# EXPLORE-CORE LIBRARY
file(GLOB_RECURSE EXPLORE_SOURCES CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/explore/source/*.cpp")

add_library(explore-core STATIC ${EXPLORE_SOURCES})
target_include_directories(explore-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/explore/include")
target_compile_options(explore-core PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(explore-core PRIVATE
	libclang
	CLI11::CLI11
	tomlplusplus::tomlplusplus
	Taskflow::Taskflow
)

# EXPLORE APPLICATION
add_executable(explore explore.cpp)
target_compile_options(explore PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(explore PRIVATE explore-core)
