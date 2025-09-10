# Copyright 2025 Tencent. All rights reserved.

set(_target_name base)

project(${_target_name})

set(_lib_base_srcs version.cc uuid.cc)
add_library(${_target_name} ${_lib_base_srcs})
add_library(vcpp::${_target_name} ALIAS ${_target_name})
set_target_properties(${_target_name} PROPERTIES DEFINE_SYMBOL BASE_EXPORTS)

find_package(absl REQUIRED)
target_link_libraries(${_target_name} PUBLIC module_build absl::random_random)

unset(_target_name)
unset(_lib_base_srcs)
