// Copyright 2025 Tencent. All rights reserved.

#include "benchmark/benchmark.h"

void RegisterCustomBenchmarks();

int main(int argc, char** argv) {
  ::benchmark::Initialize(&argc, argv);
  RegisterCustomBenchmarks();
  if (::benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
  ::benchmark::RunSpecifiedBenchmarks();
  ::benchmark::Shutdown();
  return 0;
}
