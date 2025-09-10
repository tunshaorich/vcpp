# Copyright 2025 Tencent. All rights reserved.

cmake_minimum_required(VERSION 3.18...3.30)

# 加载 option 同步 VCPKG_MANIFEST_FEATURES
include(vcpkg/cmake/vcpp_feature.cmake)

project(
  vcpp
  VERSION 1.0.0
  LANGUAGES C CXX
)

# 包含CPack模块
include(CPack)

include(vcpkg/cmake/vcpp_macro.cmake)
include(vcpkg/cmake/vcpp_build.cmake)

# 公共库
add_subdirectory(base)

# 插件定义
add_subdirectory(plugin)

# 插件
add_subdirectory(plugins)

# 工具部分，包含加密工具
add_subdirectory(tools)

# 主机部分
add_subdirectory(host)
add_subdirectory(apps)

# 性能测试
if(VCPP_ENABLE_BENCHMARK)
  add_subdirectory(benchmark)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_LIST_DIR AND CMAKE_EXPORT_COMPILE_COMMANDS)
  configure_file(${CMAKE_CURRENT_LIST_DIR}/.clangd.in ${CMAKE_CURRENT_LIST_DIR}/.clangd @ONLY)
endif()

dump_global_variables(${CMAKE_CURRENT_BINARY_DIR}/${VCPKG_TARGET_TRIPLET}-variables.txt)
print_config_variables()
