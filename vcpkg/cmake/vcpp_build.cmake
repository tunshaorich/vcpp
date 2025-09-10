# Copyright 2025 Tencent. All rights reserved.

include_guard(GLOBAL)
include(vcpkg/cmake/vcpp_option.cmake)

add_library(base_build INTERFACE)
target_compile_features(base_build INTERFACE c_std_11 cxx_std_17)
target_include_directories(base_build INTERFACE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})

# Compile Definitions
if(WIN32)
  target_compile_definitions(base_build INTERFACE _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

add_library(module_build INTERFACE)
target_link_libraries(module_build INTERFACE base_build)

if(VCPP_ENABLE_COMPONENT_BUILD)
  target_compile_definitions(module_build INTERFACE COMPONENT_BUILD)
  set(BUILD_SHARED_LIBS ON)
endif()

if(VCPP_ENABLE_OPTIMIZE_BUILD)
  # 编译优化：符号分段，链接优化
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GCC")
    if(CMAKE_CXX_SIMULATE_ID MATCHES "MSVC") # for windows clang-cl
      target_compile_options(module_build INTERFACE /Gy /Gw)
    else()
      target_compile_options(module_build INTERFACE -ffunction-sections -fdata-sections)
      if(APPLE)
        target_link_options(module_build INTERFACE -Wl,-dead_strip)
      else()
        find_program(LLD_LINKER lld lld-link)
        if(LLD_LINKER)
          target_link_options(module_build INTERFACE -fuse-ld=lld)
        endif()
        target_link_options(module_build INTERFACE -Wl,--gc-sections)
      endif()
    endif()
  endif()

  if(BUILD_SHARED_LIBS)
    set_target_properties(
      module_build
      PROPERTIES C_VISIBILITY_PRESET hidden # 默认隐藏
                 CXX_VISIBILITY_PRESET hidden # 默认隐藏
                 VISIBILITY_INLINES_HIDDEN ON # 隐藏内联
                 POSITION_INDEPENDENT_CODE ON # Linux 动态库专属
                 WINDOWS_EXPORT_ALL_SYMBOLS OFF # Windows 关闭默认导出
    )
  endif()

  include(CheckIPOSupported)
  check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
  if(ipo_supported)
    set_target_properties(module_build PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    message(STATUS "IPO/LTO enabled")
  else()
    message(WARNING "IPO/LTO not supported: ${ipo_error}")
  endif()

  if(LINUX)
    target_link_options(
      module_build
      INTERFACE #
      $<$<CONFIG:Release>:-Wl,--gc-sections> # 移除未使用段
      $<$<CONFIG:Release>:-Wl,--as-needed> # 只链接实际需要的库
      $<$<CONFIG:Release>:-Wl,--no-undefined> # 确保没有未定义符号
    )
  elseif(MACOS)
    target_link_options(
      module_build
      INTERFACE #
      $<$<CONFIG:Release>:-Wl,-dead_strip> # 移除死代码
      $<$<CONFIG:Release>:-Wl,-x> # 移除局部符号
      $<$<CONFIG:Release>:-Wl,-S> # 移除调试符号
    )
  elseif(WIN32)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
      if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        # Clang-cl (MSVC 兼容模式)
        target_link_options(
          module_build
          INTERFACE #
          $<$<CONFIG:Release>:-Wl,/OPT:REF> # 移除未引用函数
          $<$<CONFIG:Release>:-Wl,/OPT:ICF> # 合并相同函数
          $<$<CONFIG:Release>:-Wl,/OPT:LBR> # 优化分支
        )
      endif()
    endif()
  endif()
endif()
