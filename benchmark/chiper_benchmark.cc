// Copyright 2025 Tencent. All rights reserved.

#include <openssl/aes.h>

#include <cstdint>
#include <string>

#include "benchmark/benchmark.h"
#include "benchmark/cipher.h"
#include "openssl/rand.h"

std::string RandomData(int size) {
  std::string data;
  data.resize(size);
  RAND_bytes(reinterpret_cast<uint8_t*>(data.data()), size);
  return data;
}

std::string GetChiperName(EVPAesMethod mode) {
  switch (mode) {
    case kEVPAesECB:
      return "ECB";
    case kEVPAesCBC:
      return "CBC";
    case kEVPAesCTR:
      return "CTR";
    case kEVPAesOFB:
      return "OFB";
    case kEVPAesGCM:
      return "GCM";
    default:
      return "Unknown";
  }
}

std::string GetChiperName(EVPAesMethod mode, int key_size) {
  return "AES-" + std::to_string(key_size) + "-" + GetChiperName(mode);
}

const std::string& GetBuffer() {
  static std::string buffer = RandomData(32 * 1024 * 1024);
  return buffer;
}

static void AES_Encrypt(benchmark::State& state, EVPAesMethod mode, int key_size) {
  const auto& input = GetBuffer();
  // auto mode = static_cast<EVPAesMethod>(state.range(0));
  // auto key_size = state.range(1);
  std::string key = RandomData(key_size / 8);
  std::string iv = RandomData(16);
  if (mode == kEVPAesCTR || mode == kEVPAesGCM) {
    iv = RandomData(12);
  }
  std::string output;

  for (auto _ : state) {
    benchmark::DoNotOptimize(Encrypt(output, input, key, iv, mode));
  }

  state.SetBytesProcessed(state.iterations() * input.size());
}

static void AES_Decrypt(benchmark::State& state, EVPAesMethod mode, int key_size) {
  const auto& origin = GetBuffer();
  std::string input;
  // auto mode = static_cast<EVPAesMethod>(state.range(0));
  // auto key_size = state.range(1);
  std::string key = RandomData(key_size / 8);
  std::string iv = RandomData(16);
  if (mode == kEVPAesCTR || mode == kEVPAesGCM) {
    iv = RandomData(12);
  }
  Encrypt(input, origin, key, iv, mode);
  std::string output;

  for (auto _ : state) {
    benchmark::DoNotOptimize(Decrypt(output, input, key, iv, mode));
  }

  state.SetBytesProcessed(state.iterations() * input.size());
}

// 手动注册所有参数组合
void RegisterCustomBenchmarks() {
  auto modes = {kEVPAesECB, kEVPAesCBC, kEVPAesCTR, kEVPAesOFB, kEVPAesGCM};
  auto bytes = {128, 192, 256};
  for (const auto& byte : bytes) {
    for (const auto& mode : modes) {
      std::string name = "ENC/" + GetChiperName(mode, byte);
      benchmark::RegisterBenchmark(name.c_str(), AES_Encrypt, mode, byte)->Unit(benchmark::kMillisecond);
    }
  }
  for (const auto& byte : bytes) {
    for (const auto& mode : modes) {
      std::string name = "DEC/" + GetChiperName(mode, byte);
      benchmark::RegisterBenchmark(name.c_str(), AES_Decrypt, mode, byte)->Unit(benchmark::kMillisecond);
    }
  }
}

// BENCHMARK(AES_Encrypt)
//     ->ArgsProduct({{kEVPAesECB, kEVPAesCBC, kEVPAesCTR, kEVPAesOFB, kEVPAesGCM},
//                    {128, 192, 256}})
//     ->Unit(benchmark::kMillisecond);

// BENCHMARK(AES_Decrypt)
//     ->ArgsProduct({{kEVPAesECB, kEVPAesCBC, kEVPAesCTR, kEVPAesOFB, kEVPAesGCM},
//                    {128, 192, 256}})
//     ->Unit(benchmark::kMillisecond);
