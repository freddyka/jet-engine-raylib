cmake_minimum_required(VERSION 3.24)
project(TurbofanLab LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "")
set(BUILD_GAMES OFF CACHE BOOL "")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "")
FetchContent_Declare(raylib
    URL https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/5.5
    URL_HASH SHA256=aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e
)
FetchContent_MakeAvailable(raylib)

add_library(lab STATIC src/panel.cpp src/engine.cpp src/geometry.cpp src/flow.cpp src/measure.cpp src/cycle.cpp)
target_include_directories(lab PUBLIC src)
target_link_libraries(lab PUBLIC raylib)

add_executable(TurbofanLab src/main.cpp)
target_link_libraries(TurbofanLab PRIVATE lab)
if(MINGW)
    target_link_options(TurbofanLab PRIVATE -static -mwindows $<$<CONFIG:Release>:-s>)
elseif(MSVC)
    target_link_options(TurbofanLab PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(cycle_test tests/cycle_test.cpp src/cycle.cpp)
    target_include_directories(cycle_test PRIVATE src)
    add_test(NAME cycle COMMAND cycle_test)

    add_executable(geometry_test tests/geometry_test.cpp)
    target_link_libraries(geometry_test PRIVATE lab)
    add_test(NAME geometry COMMAND geometry_test)

    add_executable(measurement_test tests/measurement_test.cpp)
    target_link_libraries(measurement_test PRIVATE lab)
    add_test(NAME measurement COMMAND measurement_test)

    # der grafiktest braucht einen opengl-kontext
    add_executable(panel_test EXCLUDE_FROM_ALL tests/panel_test.cpp)
    target_link_libraries(panel_test PRIVATE lab)
endif()
