set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(LUMEN_GROVE_SOURCE_DIR ${PROJECT_SOURCE_DIR})
set(LUMEN_GROVE_BINARY_DIR ${PROJECT_BINARY_DIR})

option(LUMEN_GROVE_ENABLE_CLANG_TIDY
       "Run clang-tidy during supported CMake builds." OFF)
option(LUMEN_GROVE_BUILD_PLAYGROUND
       "Build the playground, CPU ray tracer, and their tests." ON)

option(LUMEN_GROVE_ENABLE_GPU_TESTS
       "Register offscreen and windowed Vulkan tests with CTest." OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(lumen_grove_apply_core_compile_options target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /EHsc)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

function(lumen_grove_apply_tool_compile_options target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /EHsc)
    endif()
endfunction()

function(lumen_grove_apply_runtime_output_directory target)
    set_target_properties(${target}
        PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY ${LUMEN_GROVE_BINARY_DIR})
endfunction()

function(lumen_grove_register_format_files)
    get_property(registered_files GLOBAL PROPERTY LUMEN_GROVE_FORMAT_FILES)
    set_property(GLOBAL PROPERTY LUMEN_GROVE_FORMAT_FILES
        ${registered_files}
        ${ARGN})
endfunction()

function(lumen_grove_get_format_files output_variable)
    get_property(registered_files GLOBAL PROPERTY LUMEN_GROVE_FORMAT_FILES)
    set(${output_variable} ${registered_files} PARENT_SCOPE)
endfunction()
