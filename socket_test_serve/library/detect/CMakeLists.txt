# detect库

# 库私有包含路径
set(DETECT_PRIVATE_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/include/public
    ${CMAKE_CURRENT_SOURCE_DIR}/include/private
    ${CMAKE_CURRENT_SOURCE_DIR}/include/platform
    ${CMAKE_CURRENT_SOURCE_DIR}/include/platform/rockchip
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# 源文件
set(DETECT_SOURCES
    src/algo_param_parse.cpp
    src/algo_utils.cpp
    src/algo_event_judge.cpp
    src/platform/rockchip/common/algo_platform_rockchip.cpp
    src/platform/rockchip/${PLATFORM}/algo_platform_rv1126b.cpp
)

# 创建共享库
add_library(detect SHARED ${DETECT_SOURCES})

# 使用target_include_directories替代include_directories
target_include_directories(detect PRIVATE
    ${DETECT_INC_PATHS}
    ${DETECT_PRIVATE_INCLUDES}
)

# 编译定义
target_compile_definitions(detect PRIVATE
    _PLATFORM_${PLATFORM}
    DETECT_LIBRARY_BUILD
)

# 编译选项
target_compile_options(detect PRIVATE
    -fPIC
    -fsigned-char
)

# 输出设置
set_target_properties(detect PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${LIB_DIR}
    OUTPUT_NAME "libdetect"
    PREFIX ""
    SUFFIX ".so"
    VERSION ""
    SOVERSION ""
    NO_SONAME TRUE
    LINK_FLAGS "-Wl,-soname,libdetect.so"
)

# 使用target_link_directories
target_link_directories(detect PRIVATE
    ${DETECT_LINK_DIRS}
)

# 链接库
target_link_libraries(detect
    pthread
    m
    stdc++
    drm
    rga
    rknnrt
)