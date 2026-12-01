cmake_minimum_required(VERSION 3.25)

project(lumen_grove VERSION 0.1.0 LANGUAGES CXX)

include(cmake/LumenGroveOptions.cmake)
include(CTest)
include(cmake/LumenGroveDependencies.cmake)

add_subdirectory(shaders)
add_subdirectory(src)
add_subdirectory(tools)
include(cmake/LumenGrovePackaging.cmake)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

include(cmake/LumenGroveDeveloperTools.cmake)
