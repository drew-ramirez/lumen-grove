configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/LumenGroveRuntimePaths.hpp.in"
    "${LUMEN_GROVE_BINARY_DIR}/generated/LumenGroveRuntimePaths.hpp"
    @ONLY)

if(NOT WIN32)
    return()
endif()

set(runtime_targets lumen_grove lumen_validation)
set(runtime_shaders ${LUMEN_GROVE_CORE_SPIRV_OUTPUTS})
if(TARGET lumen_playground)
    list(APPEND runtime_targets lumen_playground cpu_raytrace)
    list(APPEND runtime_shaders ${LUMEN_GROVE_PLAYGROUND_SPIRV_OUTPUTS})
endif()

install(TARGETS ${runtime_targets}
    RUNTIME_DEPENDENCY_SET lumen_grove_dependencies
    RUNTIME DESTINATION ".")

set(vcpkg_runtime_args)
if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    set(vcpkg_runtime "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    list(APPEND vcpkg_runtime_args DIRECTORIES
        "$<IF:$<CONFIG:Debug>,${vcpkg_runtime}/debug/bin,${vcpkg_runtime}/bin>")
    install(DIRECTORY "${vcpkg_runtime}/share/"
        DESTINATION "licenses"
        FILES_MATCHING PATTERN "copyright")
endif()

install(CODE [[
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
]])
install(RUNTIME_DEPENDENCY_SET lumen_grove_dependencies
    PRE_EXCLUDE_REGEXES
        "^(api|ext)-ms-"
        "^vulkan-1[.]dll$"
    POST_EXCLUDE_REGEXES "^[A-Za-z]:[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\]"
    ${vcpkg_runtime_args}
    RUNTIME DESTINATION ".")

foreach(shader IN LISTS runtime_shaders)
    get_filename_component(shader_directory "${shader}" DIRECTORY)
    file(RELATIVE_PATH shader_tree "${LUMEN_GROVE_BINARY_DIR}" "${shader_directory}")
    install(FILES "${shader}" DESTINATION "${shader_tree}")
endforeach()

install(DIRECTORY
    "${LUMEN_GROVE_SOURCE_DIR}/assets/models"
    "${LUMEN_GROVE_SOURCE_DIR}/assets/textures"
    DESTINATION "assets"
    FILES_MATCHING
        PATTERN "*.gltf"
        PATTERN "*.glb"
        PATTERN "*.bin"
        PATTERN "*.obj"
        PATTERN "*.mtl"
        PATTERN "*.png"
        PATTERN "*.jpg"
        PATTERN "*.jpeg"
        PATTERN "*.ppm"
        PATTERN "*.dds"
        PATTERN "*.hdr")
install(DIRECTORY
    "${LUMEN_GROVE_SOURCE_DIR}/data/scenes"
    "${LUMEN_GROVE_SOURCE_DIR}/data/renderer_presets"
    DESTINATION "data"
    FILES_MATCHING
        PATTERN "*.json"
        PATTERN "*.wav"
        PATTERN "*.flac"
        PATTERN "*.mp3")

install(FILES "${LUMEN_GROVE_SPACETIME_LUT}" DESTINATION "data/spacetime")
install(FILES
    "${LUMEN_GROVE_SOURCE_DIR}/assets/source/nasa/TychoSkymapII.t5_08192x04096.jpg"
    DESTINATION "assets/source/nasa")

set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
include(InstallRequiredSystemLibraries)

set(CPACK_PACKAGE_NAME "LumenGrove")
set(CPACK_PACKAGE_DIRECTORY "${LUMEN_GROVE_BINARY_DIR}/packages")
set(CPACK_GENERATOR "ZIP")
include(CPack)
