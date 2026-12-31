cmake_minimum_required(VERSION 3.21)

# Ninja 自动重新配置时没有预设环境，Qt 在加载工具链和检查版本时都要读取 EMSDK。
if (SHIRONE_EMSDK)
    set(ENV{EMSDK} "${SHIRONE_EMSDK}")
endif ()

project(Shirone-Qt VERSION 0.1 LANGUAGES C CXX)                          # 项目名称、版本、语言

set(CMAKE_AUTOUIC ON)                                                   # 自动编译 .ui 文件
set(CMAKE_AUTOMOC ON)                                                   # 自动调用 moc 处理 Q_OBJECT 宏
set(CMAKE_AUTORCC ON)                                                   # 自动编译 .qrc 资源文件

set(CMAKE_CXX_STANDARD 20)                                              # 使用 C++20 标准
set(CMAKE_CXX_STANDARD_REQUIRED ON)                                     # 编译器不支持则报错
option(SHIRONE_BUILD_TESTS "Build the native Qt test suite with the desktop application" OFF)

# ── Qt 依赖（所有平台通用） ───────────────────────────
# 依赖位置由 presets / 工具链提供，不在项目内猜测安装目录。
set(QT_QML_NO_QML_PREVIEW ON)
if (EMSCRIPTEN)
    find_package(Qt6 REQUIRED COMPONENTS Core)
    include(cmake/WasmMultimedia.cmake)
else ()
    find_package(Qt6 REQUIRED COMPONENTS Multimedia)
endif ()
find_package(Qt6 REQUIRED COMPONENTS                                    # 查找 Qt6 依赖
        Core                                                            # 核心库 (信号槽、事件循环)
        Gui                                                             # 图形界面基础
        GuiPrivate                                                      # QPA ThreadedPixmaps 能力查询
        Widgets                                                         # 桌面控件 (按钮、文本框等)
        WidgetsPrivate                                                  # 横幅文字使用 Qt 自带的阴影滤镜
        Network
        QuickWidgets
        Concurrent
        Svg
)

# ── 源文件列表 ──────────────────────────────────────
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/src/*.h"
        "${PROJECT_SOURCE_DIR}/src/*.cpp"
        "${PROJECT_SOURCE_DIR}/src/*.qrc"
        "${PROJECT_SOURCE_DIR}/src/*.ui"
)

# 所有应用构建与发布规则集中在这里维护。
# 从 QML 子目录调用函数，使目标和资源生成处于同一目录作用域，
# 同时将 Qt 的 QML 导入扫描限制在 resource/qml，避免递归扫描整个仓库。
function(shirone_add_application)
    # 资源生成命令必须与使用其生成源码的目标在同一目录作用域，
    # 否则旧构建目录可能继续编译失去生成规则的历史 qrc_rcc.cpp。
    qt_add_resources(PROJECT_SOURCES "${PROJECT_SOURCE_DIR}/resource/rcc.qrc")

    list(APPEND PROJECT_SOURCES "${PROJECT_SOURCE_DIR}/third_party/qrcodegen/qrcodegen.c")
    if (SHIRONE_BUILD_TESTS AND NOT EMSCRIPTEN)
        # 同一批对象同时链接到桌面程序和测试，避免为各组测试再编译完整的界面和资源。
        set(main "${PROJECT_SOURCE_DIR}/src/main.cpp")
        list(REMOVE_ITEM PROJECT_SOURCES "${main}")
        set(app shirone_objects)
        add_library(${app} OBJECT ${PROJECT_SOURCES})
        qt_add_executable(Shirone-Qt MANUAL_FINALIZATION "${main}")
        target_link_libraries(Shirone-Qt PRIVATE ${app})
    else ()
        set(app Shirone-Qt)
        qt_add_executable(Shirone-Qt MANUAL_FINALIZATION ${PROJECT_SOURCES})
    endif ()
    target_include_directories(${app} PRIVATE "${PROJECT_SOURCE_DIR}/third_party/qrcodegen")
    if (WIN32 AND MSVC)
        target_link_libraries(${app} PUBLIC windowsapp)
    endif ()
    target_include_directories(${app} PUBLIC "${PROJECT_SOURCE_DIR}/src")
    set_target_properties(Shirone-Qt PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    )

    target_link_libraries(${app} PUBLIC
            Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::WidgetsPrivate Qt6::Network
            Qt6::QuickWidgets Qt6::Concurrent Qt6::Svg Qt6::Multimedia
    )
    if (EMSCRIPTEN)
        add_dependencies(Shirone-Qt wasm_multimedia)
        set_target_properties(Shirone-Qt PROPERTIES QT_WASM_INITIAL_MEMORY "80MB")
    endif ()

    # 所有 WASM 套件发布到同一静态目录，以最后一次构建为准。
    if (EMSCRIPTEN)
        if (QT_FEATURE_thread)
            set(SHIRONE_WASM_VARIANT multithread)
        else ()
            set(SHIRONE_WASM_VARIANT singlethread)
        endif ()
        set_target_properties(Shirone-Qt PROPERTIES OUTPUT_NAME "Shirone-Qt-${SHIRONE_WASM_VARIANT}")
        set(SHIRONE_WASM_COPY_COMMANDS
                COMMAND ${CMAKE_COMMAND}
                "-DINPUT_DIR=${CMAKE_BINARY_DIR}"
                "-DDEPLOY_DIR=${PROJECT_SOURCE_DIR}/run/server/www"
                "-DVARIANT=${SHIRONE_WASM_VARIANT}"
                -P "${PROJECT_SOURCE_DIR}/cmake/DeployWasm.cmake"
                COMMENT "Publishing ${SHIRONE_WASM_VARIANT} WASM artifacts"
        )
        add_custom_command(TARGET Shirone-Qt POST_BUILD ${SHIRONE_WASM_COPY_COMMANDS} VERBATIM)
        add_custom_target(deploy_wasm ALL ${SHIRONE_WASM_COPY_COMMANDS} DEPENDS Shirone-Qt VERBATIM)
    endif ()
endfunction()

add_subdirectory(resource/qml)

# 保持在顶层最终化，让 WASM loader 等生成文件仍位于构建根目录。
qt_finalize_executable(Shirone-Qt)

if (TARGET shirone_objects)
    enable_testing()
    add_subdirectory(tests)
endif ()
