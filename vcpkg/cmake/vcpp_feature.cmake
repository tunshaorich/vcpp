# Copyright 2025 Tencent. All rights reserved.

include_guard(GLOBAL)

option(VCPP_ENABLE_BENCHMARK "启用 benchmark" OFF)
if(VCPP_ENABLE_BENCHMARK AND NOT "benchmark" IN_LIST VCPKG_MANIFEST_FEATURES)
  list(APPEND VCPKG_MANIFEST_FEATURES "benchmark")
endif()

option(VCPP_ENABLE_TESTING "启用单元测试" OFF)
if(VCPP_ENABLE_TESTING AND NOT "tests" IN_LIST VCPKG_MANIFEST_FEATURES)
  list(APPEND VCPKG_MANIFEST_FEATURES "tests")
endif()
