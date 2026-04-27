cmake_minimum_required(VERSION 3.10)
project(AIVision)

# 编译器
set(CMAKE_C_COMPILER /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/bin/aarch64-buildroot-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/bin/aarch64-buildroot-linux-gnu-g++)
set(CMAKE_AR /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/bin/aarch64-buildroot-linux-gnu-ar)
set(CMAKE_STRIP /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/bin/aarch64-buildroot-linux-gnu-strip)

# 设置交叉编译
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SYSROOT /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot)
set(CMAKE_CROSSCOMPILING TRUE)

# 禁用不必要的检测
set(CMAKE_C_COMPILER_FORCED TRUE)
set(CMAKE_CXX_COMPILER_FORCED TRUE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 编译选项
set(CMAKE_C_FLAGS "--sysroot=/root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot -Wall -O2")
set(CMAKE_CXX_FLAGS "--sysroot=/root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot -Wall -O2 -std=c++17")
set(CMAKE_SHARED_LINKER_FLAGS "")
set(CMAKE_EXE_LINKER_FLAGS "")

# 平台
set(PLATFORM rv1126b)
set(EXTERNLIB_DIR ${CMAKE_SOURCE_DIR}/externlib)
set(EXTERNLIB_LIB_DIR ${EXTERNLIB_DIR}/lib/${PLATFORM})

# 输出目录
set(RELEASE_DIR ${CMAKE_SOURCE_DIR}/release)
set(LIB_DIR ${RELEASE_DIR}/lib/${PLATFORM})
set(APP_DIR ${RELEASE_DIR}/app/${PLATFORM})
file(MAKE_DIRECTORY ${LIB_DIR} ${APP_DIR})

# ==================== 基础路径定义 ====================
# 在顶层集中定义路径变量，子目录继承
set(DETECT_INC_PATHS
    ${CMAKE_SOURCE_DIR}/include
    ${EXTERNLIB_DIR}/include
    ${EXTERNLIB_DIR}/include/nlohmann
    ${EXTERNLIB_DIR}/include/opencv/4.5.4
    ${EXTERNLIB_DIR}/include/libdrm
    ${EXTERNLIB_DIR}/include/rga/1.10.4
    ${EXTERNLIB_DIR}/include/rknn_api/${PLATFORM}
    ${EXTERNLIB_DIR}/include/libwebsockets
    ${EXTERNLIB_DIR}/include/rkmedia
    /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/include
    /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/include/rga
)

set(DETECT_LINK_DIRS
    /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/lib
    /root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/lib/aarch64-linux-gnu/atlas
    ${EXTERNLIB_LIB_DIR}
)

set(DETECT_LINK_OPTIONS
    "SHELL:-Wl,-rpath-link=/root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/lib"
    "SHELL:-Wl,-rpath-link=/root/workspace/rv1126_buildroot_sdk/buildroot/output/alientek_rv1126b/host/aarch64-buildroot-linux-gnu/sysroot/usr/lib/aarch64-linux-gnu/atlas"
)

# 添加子目录
add_subdirectory(library/detect)
add_subdirectory(app/detect_test)