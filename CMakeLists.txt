cmake_minimum_required(VERSION 3.25)

project(lumen_grove VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LUMEN_GROVE_ENABLE_CLANG_TIDY
       "Run clang-tidy during supported CMake builds." OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE LUMEN_GROVE_FORMAT_FILES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/include/*.h"
     "${CMAKE_SOURCE_DIR}/include/*.hpp"
     "${CMAKE_SOURCE_DIR}/src/*.c"
     "${CMAKE_SOURCE_DIR}/src/*.cc"
     "${CMAKE_SOURCE_DIR}/src/*.cpp"
     "${CMAKE_SOURCE_DIR}/src/*.cxx"
     "${CMAKE_SOURCE_DIR}/src/*.h"
     "${CMAKE_SOURCE_DIR}/src/*.hpp"
     "${CMAKE_SOURCE_DIR}/tests/*.c"
     "${CMAKE_SOURCE_DIR}/tests/*.cc"
     "${CMAKE_SOURCE_DIR}/tests/*.cpp"
     "${CMAKE_SOURCE_DIR}/tests/*.cxx"
     "${CMAKE_SOURCE_DIR}/tests/*.h"
     "${CMAKE_SOURCE_DIR}/tests/*.hpp")

if(WIN32)
    list(APPEND LUMEN_GROVE_LLVM_HINTS
        "C:/Program Files/LLVM/bin"
        "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/x64/bin"
        "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Professional/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Professional/VC/Tools/Llvm/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/Llvm/x64/bin"
        "C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/Llvm/bin")
endif()

find_program(CLANG_FORMAT_EXE NAMES clang-format clang-format.exe
             HINTS ${LUMEN_GROVE_LLVM_HINTS})

if(CLANG_FORMAT_EXE AND LUMEN_GROVE_FORMAT_FILES)
    add_custom_target(format-check
        COMMAND ${CLANG_FORMAT_EXE} --dry-run --Werror --style=file
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Checking clang-format")

    add_custom_target(format
        COMMAND ${CLANG_FORMAT_EXE} -i --style=file
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running clang-format")
elseif(CLANG_FORMAT_EXE)
    add_custom_target(format-check
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to format yet.")

    add_custom_target(format
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to format yet.")
else()
    add_custom_target(format-check
        COMMAND ${CMAKE_COMMAND} -E echo "clang-format was not found."
        COMMAND ${CMAKE_COMMAND} -E false)

    add_custom_target(format
        COMMAND ${CMAKE_COMMAND} -E echo "clang-format was not found."
        COMMAND ${CMAKE_COMMAND} -E false)
endif()

find_program(CLANG_TIDY_EXE NAMES clang-tidy clang-tidy.exe
             HINTS ${LUMEN_GROVE_LLVM_HINTS})

if(CLANG_TIDY_EXE AND LUMEN_GROVE_FORMAT_FILES
   AND CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    add_custom_target(lint
        COMMAND ${CLANG_TIDY_EXE} --quiet -p ${CMAKE_BINARY_DIR}
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        DEPENDS format-check
        COMMENT "Running clang-tidy")
elseif(CLANG_TIDY_EXE AND NOT LUMEN_GROVE_FORMAT_FILES)
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo
                "No C++ source files to lint yet."
        DEPENDS format-check)
elseif(LUMEN_GROVE_ENABLE_CLANG_TIDY)
    message(FATAL_ERROR
            "LUMEN_GROVE_ENABLE_CLANG_TIDY is ON, but clang-tidy was not found.")
elseif(CLANG_TIDY_EXE)
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo
                "Use Ninja or Makefiles for linting so compile_commands.json is available."
        COMMAND ${CMAKE_COMMAND} -E false
        DEPENDS format-check)
else()
    add_custom_target(lint
        COMMAND ${CMAKE_COMMAND} -E echo "clang-tidy was not found."
        COMMAND ${CMAKE_COMMAND} -E false
        DEPENDS format-check)
endif()

enable_testing()
