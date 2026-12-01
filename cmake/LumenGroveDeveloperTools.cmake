lumen_grove_get_format_files(LUMEN_GROVE_FORMAT_FILES)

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
    set(LUMEN_GROVE_FORMAT_FILE_LIST
        "${LUMEN_GROVE_BINARY_DIR}/clang-format-files.txt")
    string(JOIN "\n" LUMEN_GROVE_FORMAT_FILE_LIST_CONTENT
           ${LUMEN_GROVE_FORMAT_FILES})
    file(GENERATE OUTPUT "${LUMEN_GROVE_FORMAT_FILE_LIST}"
         CONTENT "${LUMEN_GROVE_FORMAT_FILE_LIST_CONTENT}\n")

    add_custom_target(format-check
        COMMAND ${CLANG_FORMAT_EXE} --dry-run --Werror --style=file
                "--files=${LUMEN_GROVE_FORMAT_FILE_LIST}"
        WORKING_DIRECTORY ${LUMEN_GROVE_SOURCE_DIR}
        COMMENT "Checking clang-format"
        VERBATIM)

    add_custom_target(format
        COMMAND ${CLANG_FORMAT_EXE} -i --style=file
                "--files=${LUMEN_GROVE_FORMAT_FILE_LIST}"
        WORKING_DIRECTORY ${LUMEN_GROVE_SOURCE_DIR}
        COMMENT "Running clang-format"
        VERBATIM)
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
        COMMAND ${CLANG_TIDY_EXE} --quiet -p ${LUMEN_GROVE_BINARY_DIR}
                ${LUMEN_GROVE_FORMAT_FILES}
        WORKING_DIRECTORY ${LUMEN_GROVE_SOURCE_DIR}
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
