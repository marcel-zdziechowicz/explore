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

# ---------------------------------------------------------------------------
# Zaleznosci - wszystko ladowane do <projekt>/dependencies/
# ---------------------------------------------------------------------------
set(FETCHCONTENT_BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dependencies" CACHE PATH "" FORCE)
include(FetchContent)

# --- GLFW -------------------------------------------------------------------
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE)

# --- GLM --------------------------------------------------------------------
set(GLM_ENABLE_CXX_20 ON CACHE BOOL "" FORCE)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW TRUE)

# --- GLAD 2 (generator uruchamiany w trakcie builda) ------------------------
FetchContent_Declare(glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v2.0.8
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR cmake)

# --- Dear ImGui (bez wlasnego CMake - target skladamy nizej) ----------------
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9
    GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(glfw glm glad imgui)

# OpenGL 4.6 core profile
glad_add_library(glad_gl_core_46 REPRODUCIBLE STATIC API gl:core=4.6)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)
# backend ImGui uzywa swojego wlasnego, wbudowanego loadera GL - nie koliduje z gladem
target_link_libraries(imgui PUBLIC glfw)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
add_library(plugin SHARED
    plugin.cpp
)

set_target_properties(plugin PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)

target_include_directories(plugin PRIVATE ../../explore/include)

if(MSVC)
    target_compile_options(plugin PRIVATE /W4)
else()
    target_compile_options(plugin PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(plugin PRIVATE glad_gl_core_46 glfw glm::glm imgui)

if(UNIX AND NOT APPLE)
    target_link_options(plugin PRIVATE
        -Wl,--no-undefined
    )
endif()
