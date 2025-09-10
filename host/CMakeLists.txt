# Copyright 2025 Tencent. All rights reserved.

set(_target_name host)
set(_target_srcs main.cc shared_library.cc memory_module.cc)

add_executable(${_target_name} ${_target_srcs})

find_package(absl CONFIG REQUIRED)
find_package(OpenSSL CONFIG REQUIRED)
target_link_libraries(${_target_name} PRIVATE base_build absl::hash absl::log absl::strings OpenSSL::Crypto)

if(LINUX)
  target_link_libraries(${_target_name} PRIVATE dl)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_custom_command(
    TARGET ${_target_name}
    POST_BUILD
    COMMAND $<TARGET_FILE:encipher> ARGS --i=$<TARGET_FILE:sysinfo>
            --o=${CMAKE_CURRENT_BINARY_DIR}/$<TARGET_FILE_BASE_NAME:sysinfo>.bin
    DEPENDS encipher sysinfo
    COMMENT "生成加密库"
  )
endif()

unset(_target_name)
unset(_target_srcs)
