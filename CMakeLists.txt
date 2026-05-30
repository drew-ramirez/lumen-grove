cmake_minimum_required(VERSION 3.25)

project(lumen_grove VERSION 0.1.0 LANGUAGES CXX)

include(cmake/LumenGroveOptions.cmake)
include(cmake/LumenGroveDependencies.cmake)

add_subdirectory(shaders)
add_subdirectory(src)
add_subdirectory(tools)

include(CTest)
add_subdirectory(tests)

include(cmake/LumenGroveDeveloperTools.cmake)
