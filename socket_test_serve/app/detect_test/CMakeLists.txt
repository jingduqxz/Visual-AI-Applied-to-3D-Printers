# detect_test

# 应用私有包含路径
set(APP_PRIVATE_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/util
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mjpg_streamer
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/rockchip/${PLATFORM}
    ${CMAKE_SOURCE_DIR}/library/detect/include/public
    ${CMAKE_SOURCE_DIR}/library/detect/include/private
    ${CMAKE_SOURCE_DIR}/library/detect/include/platform
    ${CMAKE_SOURCE_DIR}/library/detect/src
)

# 收集源文件
file(GLOB_RECURSE APP_SOURCES
    src/*.cpp
    src/util/*.cpp
    src/mjpg_streamer/*.cpp
    src/platform/rockchip/${PLATFORM}/*.cpp
)

# 创建可执行文件
add_executable(detect_test ${APP_SOURCES})

# 使用target_include_directories替代include_directories
target_include_directories(detect_test PRIVATE
    ${DETECT_INC_PATHS}
    ${APP_PRIVATE_INCLUDES}
)

# 编译定义
target_compile_definitions(detect_test PRIVATE
    _PLATFORM_${PLATFORM}
    _GNU_SOURCE
    AUTOTEST=0
)

# 编译选项
target_compile_options(detect_test PRIVATE
    -fPIC
    -fsigned-char
    -Wno-unused-function
    -Wno-sign-compare
    -Wno-int-to-pointer-cast
    -Wno-pointer-to-int-cast
    -Wno-incompatible-pointer-types
    -Wno-format-truncation
    -Wno-format-overflow
    -Wno-stringop-truncation
    -Wno-stringop-overflow
)

# 程序属性
set_target_properties(detect_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${APP_DIR}
    OUTPUT_NAME "detect_test_socketserve"
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "\\\$ORIGIN"
    SKIP_BUILD_RPATH FALSE
    LINK_FLAGS "-Wl,--as-needed -Wl,--no-allow-shlib-undefined"
)

# 使用target_link_directories
target_link_directories(detect_test PRIVATE
    ${LIB_DIR}
    ${DETECT_LINK_DIRS}
)

# 链接库
target_link_libraries(detect_test
    detect
    pthread
    m
    dl
    stdc++
    opencv_core
    opencv_imgproc
    opencv_highgui
    opencv_imgcodecs
    opencv_videoio
    websockets
    drm
    rga
    rknnrt
    rockchip_mpp
)

# 链接选项
target_link_options(detect_test PRIVATE
    ${DETECT_LINK_OPTIONS}
)

# 自定义命令：验证构建
add_custom_command(
    TARGET detect_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "编译完成"
    COMMAND ${CMAKE_COMMAND} -E echo "库文件: ${LIB_DIR}/libdetect.so"
    COMMAND ${CMAKE_COMMAND} -E echo "程序文件: ${APP_DIR}/detect_test"
    COMMAND test -f "${LIB_DIR}/libdetect.so" && echo "✓ libdetect.so 存在" || echo "✗ libdetect.so 不存在"
    COMMENT "验证构建"
)