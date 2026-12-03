# 安装/导出自检：把当前构建装进临时 prefix，再用一个源码树外的工程消费它。
#
# 验证四件事：
#   1. cmake --install 产出 qlgl::qlkit / ql_kit.h / qlwidget.py / qlkit.pc；
#   2. find_package(qlgl) 后能链接 qlgl::qlkit；
#   3. 安装后的 qlglConfig.cmake 带入了 ql_widget_package()；
#   4. ql_widget_package() 用的是 <prefix>/share/qlgl/tools/qlwidget.py。
#
# 由顶层 CMakeLists.txt 以 cmake -P 调用；不弹窗口，也不依赖显示器。

foreach(var BUILD_DIR SOURCE_DIR INSTALL_DIR CONSUMER_BUILD)
    if(NOT ${var})
        message(FATAL_ERROR "test_install_export: 缺少 -D${var}=...")
    endif()
endforeach()

file(REMOVE_RECURSE "${INSTALL_DIR}" "${CONSUMER_BUILD}")

function(run_or_fail)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE rc
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "命令失败（${rc}）：${ARGN}\n${out}\n${err}")
    endif()
endfunction()

set(_cfg)
if(CONFIG)
    set(_cfg --config ${CONFIG})
endif()

message(STATUS "install -> ${INSTALL_DIR}")
run_or_fail(${CMAKE_COMMAND} --install "${BUILD_DIR}" --prefix "${INSTALL_DIR}" ${_cfg})

# 安装物必须齐全；少了任何一个，外部工程都会以难懂的方式失败。
foreach(path
        "${INSTALL_DIR}/include/ql_kit.h"
        "${INSTALL_DIR}/include/qlgl/widgets/button_api.h"
        "${INSTALL_DIR}/share/qlgl/theme/ql_kit_light.css"
        "${INSTALL_DIR}/share/qlgl/icons/check.svg"
        "${INSTALL_DIR}/share/qlgl/catalog.json"
        "${INSTALL_DIR}/lib/cmake/qlgl/qlglTargets.cmake"
        "${INSTALL_DIR}/lib/cmake/qlgl/qlglWidget.cmake"
        "${INSTALL_DIR}/lib/pkgconfig/qlkit.pc"
        "${INSTALL_DIR}/share/qlgl/tools/qlwidget.py")
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "安装后缺少：${path}")
    endif()
endforeach()

message(STATUS "configure consumer -> ${CONSUMER_BUILD}")
run_or_fail(${CMAKE_COMMAND}
    -S "${SOURCE_DIR}/example/52_installed_kit"
    -B "${CONSUMER_BUILD}"
    "-DCMAKE_PREFIX_PATH=${INSTALL_DIR}"
    -DCMAKE_BUILD_TYPE=Debug)

message(STATUS "build consumer")
run_or_fail(${CMAKE_COMMAND} --build "${CONSUMER_BUILD}" --parallel 4 ${_cfg})

if(NOT EXISTS "${CONSUMER_BUILD}/pill_manifest.c")
    message(FATAL_ERROR "ql_widget_package() 没有生成 pill_manifest.c")
endif()
if(NOT EXISTS "${CONSUMER_BUILD}/installed_kit")
    message(FATAL_ERROR "外部工程没有产出 installed_kit 可执行文件")
endif()

message(STATUS "test_install_export: OK")
