cmake_minimum_required(VERSION 3.14)
project(profiler LANGUAGES CXX)

add_library(profiler INTERFACE)
target_include_directories(profiler INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

install(DIRECTORY include/profiler DESTINATION include)
install(TARGETS profiler EXPORT profilerTargets)
install(EXPORT profilerTargets
    FILE profilerConfig.cmake
    NAMESPACE profiler::
    DESTINATION lib/cmake/profiler
)
