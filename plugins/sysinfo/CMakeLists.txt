# Copyright 2025 Tencent. All rights reserved.

set(_target_name sysinfo)
project(${_target_name} CXX)

set(_target_srcs plugin.cc)

add_library(${_target_name} SHARED ${_target_srcs})
target_link_libraries(${_target_name} PRIVATE base plugin)

# add_dependencies(${_target_name} encipher)
# add_custom_command(
#   TARGET ${_target_name}
#   POST_BUILD
#   COMMAND $<TARGET_FILE:encipher> -i "$<TARGET_FILE:${_target_name}>" -o
#           "$<TARGET_FILE_DIR:${_target_name}>/$<TARGET_FILE_BASE_NAME:${_target_name}>.bin"
#   COMMENT "生成 ${_target_name} 加密库"
#   WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
#   VERBATIM COMMAND_EXPAND_LISTS
# )

unset(_target_name)
unset(_target_srcs)
