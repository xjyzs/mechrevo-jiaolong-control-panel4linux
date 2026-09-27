cmake_minimum_required(VERSION 3.21)
project(clipboard_Linux LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_options(-ffunction-sections -fdata-sections)
    add_link_options(
            -Wl,--gc-sections
            -Wl,--as-needed
            -Wl,--build-id=none
            -Wl,-O1
    )
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build bundled dependencies as static libraries" FORCE)

set(SLINT_FEATURE_INTERPRETER OFF CACHE BOOL "" FORCE)
set(SLINT_FEATURE_TESTING OFF CACHE BOOL "" FORCE)
set(SLINT_FEATURE_SYSTEM_TRAY OFF CACHE BOOL "" FORCE)
set(SLINT_FEATURE_ACCESSIBILITY OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
        Slint
        GIT_REPOSITORY https://github.com/slint-ui/slint.git
        GIT_TAG release/1
        SOURCE_SUBDIR api/cpp
)
FetchContent_MakeAvailable(Slint)

target_link_libraries(Slint INTERFACE fontconfig)

# 以上是优化参数
# 以下是实际内容
add_executable(ControlPanel main.cpp
        utils/sudoHelper.hpp
        utils/gpuUtil.hpp
        utils/ecUtil.hpp)

# 优化
target_compile_options(ControlPanel PRIVATE
        -fvisibility=hidden
        -fvisibility-inlines-hidden
)

# 实际内容
slint_target_sources(ControlPanel ui/main.slint)

target_link_libraries(ControlPanel PRIVATE Slint::Slint)
