# 单线程和多线程各自使用当前构建目录中的 Qt 模块，不修改 SDK。
set(_mm_version "6.12.1")
if (NOT Qt6_VERSION VERSION_EQUAL _mm_version)
    message(FATAL_ERROR "WASM 音视频补丁适用于 Qt ${_mm_version}，当前为 ${Qt6_VERSION}。升级前请复核 patches/qt 下的补丁。")
endif ()

function(shirone_prepare_multimedia source binary)
    get_filename_component(kit "${Qt6_DIR}/../../.." ABSOLUTE)
    set(patch "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../patches/qt/${Qt6_VERSION}/qtmultimedia.patch")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${patch}")
    file(SHA256 "${patch}" patch_hash)
    file(SHA256 "${CMAKE_CURRENT_FUNCTION_LIST_FILE}" script_hash)
    string(SHA256 key "${patch_hash};${script_hash};${kit};${QT_HOST_PATH};${CMAKE_TOOLCHAIN_FILE};$ENV{EMSDK};${CMAKE_MAKE_PROGRAM}")
    if (SHIRONE_MM_KEY STREQUAL key AND EXISTS "${binary}/lib/cmake/Qt6Multimedia/Qt6MultimediaConfig.cmake"
            AND EXISTS "${source}/CMakeLists.txt")
        return()
    endif ()

    find_package(Git REQUIRED)
    get_filename_component(upstream "${kit}/../Src/qtmultimedia" ABSOLUTE)
    if (NOT EXISTS "${upstream}/src/plugins/multimedia/wasm/common/qwasmvideooutput.cpp")
        set(name "qtmultimedia-everywhere-src-${Qt6_VERSION}")
        set(archive "${CMAKE_BINARY_DIR}/${name}.tar.xz")
        file(DOWNLOAD "https://download.qt.io/archive/qt/6.12/${Qt6_VERSION}/submodules/${name}.tar.xz"
            "${archive}" EXPECTED_HASH SHA256=5a125bc2bede8c6512296e0f3204a9922741fd144fcae7d4a66b3c007bb125e3
            TLS_VERIFY ON SHOW_PROGRESS)
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${CMAKE_BINARY_DIR}")
        set(upstream "${CMAKE_BINARY_DIR}/${name}")
    endif ()

    message(STATUS "Preparing Qt Multimedia ${Qt6_VERSION} for ${kit}")
    # 补丁变化时只还原改动过的文件，避免让整个模块重新编译。
    if (CMAKE_VERSION VERSION_LESS 3.26)
        set(copy_command copy_directory)
    else ()
        set(copy_command copy_directory_if_different)
    endif ()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E ${copy_command} "${upstream}" "${source}"
        COMMAND_ERROR_IS_FATAL ANY)
    # 隔离外层 Git 仓库，避免 git apply 将相对路径当作仓库根目录下的文件。
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_BINARY_DIR}"
        "${GIT_EXECUTABLE}" apply --no-index --whitespace=nowarn "${patch}"
        WORKING_DIRECTORY "${source}" COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${CMAKE_COMMAND}" -G Ninja -S "${source}" -B "${binary}"
        "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}" "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
        "-DCMAKE_PREFIX_PATH=${kit}" "-DQT_HOST_PATH=${QT_HOST_PATH}"
        "-DCMAKE_INSTALL_PREFIX=${binary}/install" -DCMAKE_BUILD_TYPE=Release
        -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_DOCS=OFF
        COMMAND_ERROR_IS_FATAL ANY)
    set(SHIRONE_MM_KEY "${key}" CACHE INTERNAL "Configured Qt Multimedia inputs")
    file(WRITE "${binary}/configured" "${key}")
endfunction()

set(_mm_build "${CMAKE_BINARY_DIR}/qtmm")
shirone_prepare_multimedia("${CMAKE_BINARY_DIR}/qtmm-src" "${_mm_build}")

# 从模块的构建树导入 Qt 目标，包括静态插件注册对象和着色器资源。
foreach(package Multimedia BundledTLSF)
    set(Qt6${package}_DIR "${_mm_build}/lib/cmake/Qt6${package}")
endforeach()
list(PREPEND QT_ADDITIONAL_PACKAGES_PREFIX_PATH "${_mm_build}")
find_package(Qt6 REQUIRED COMPONENTS Multimedia)
get_property(_mm_targets DIRECTORY PROPERTY IMPORTED_TARGETS)
list(FILTER _mm_targets INCLUDE REGEX "^Qt6::(Multimedia(_resources_[0-9]+)?|BundledTLSF|QWasmMediaPlugin(_init)?)$")
foreach(target IN LISTS _mm_targets)
    foreach(property IMPORTED_LOCATION_RELEASE IMPORTED_OBJECTS_RELEASE)
        get_target_property(path "${target}" "${property}")
        if (path)
            list(APPEND _mm_files "${path}")
        endif ()
    endforeach()
endforeach()
add_custom_command(OUTPUT "${_mm_build}/built"
    BYPRODUCTS ${_mm_files}
    COMMAND "${CMAKE_COMMAND}" -E env "EMSDK=$ENV{EMSDK}"
        "${CMAKE_COMMAND}" --build "${_mm_build}" --target QWasmMediaPlugin QWasmMediaPlugin_init --parallel 6
    COMMAND "${CMAKE_COMMAND}" -E touch "${_mm_build}/built"
    DEPENDS "${_mm_build}/configured"
    COMMENT "Building patched Qt Multimedia ${Qt6_VERSION}" VERBATIM)
add_custom_target(wasm_multimedia DEPENDS "${_mm_build}/built")
