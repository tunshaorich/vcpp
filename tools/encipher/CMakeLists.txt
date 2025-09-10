# Copyright 2025 Tencent. All rights reserved.

############################################################
# 加密程序
set(ENCIPHER_TARGET encipher)
add_executable(${ENCIPHER_TARGET} encipher.cc)

find_package(absl CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
target_link_libraries(
  ${ENCIPHER_TARGET} PRIVATE absl::flags_parse absl::log absl::log_initialize absl::strings OpenSSL::Crypto
)

install(TARGETS ${ENCIPHER_TARGET} DESTINATION bin)
