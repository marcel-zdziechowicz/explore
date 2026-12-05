cmake_minimum_required(VERSION 3.24)
project(lcars LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MESSAGE_LOG_LEVEL WARNING)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

add_library(plugin SHARED plugin.cpp)

set_target_properties(plugin PROPERTIES
	CXX_VISIBILITY_PRESET hidden
	C_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

target_include_directories(plugin PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../../explore/include"
)

target_link_libraries(plugin PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../../build/libexplore-core.so"
)

if(MSVC)
	target_compile_options(plugin PRIVATE /W4)
else()
	target_compile_options(plugin PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UNIX AND NOT APPLE)
	target_link_options(plugin PRIVATE
		-Wl,--no-undefined
	)
endif()
