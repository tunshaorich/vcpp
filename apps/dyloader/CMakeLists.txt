# Copyright 2025 Tencent. All rights reserved.

set(_target_name dyloader)
set(_target_srcs main.cc)

add_executable(${_target_name} ${_target_srcs})

find_package(absl CONFIG REQUIRED)
target_compile_definitions(${_target_name} PRIVATE UNICODE _UNICODE)
target_link_libraries(${_target_name} PRIVATE base_build absl::strings absl::log absl::log_initialize)

install(TARGETS ${_target_name} DESTINATION bin)

unset(_target_name)
unset(_target_srcs)
