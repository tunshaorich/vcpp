# Copyright 2025 Tencent. All rights reserved.

# Copyright 2025 Tencent. All rights reserved.

set(_target_name vcpp-benchmark)
set(_target_srcs main.cc chiper_benchmark.cc)

add_executable(${_target_name} ${_target_srcs})

find_package(benchmark CONFIG REQUIRED)
find_package(absl CONFIG REQUIRED)
find_package(OpenSSL CONFIG REQUIRED)
target_link_libraries(${_target_name} PRIVATE base benchmark::benchmark OpenSSL::Crypto)
unset(_target_name)
unset(_target_srcs)
