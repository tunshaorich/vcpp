// Copyright 2025 Tencent. All rights reserved.

#include <memory>

#include "absl/log/log.h"
#include "host/shared_library.h"
#include "plugin/plugin.h"

namespace vcpp {
int Main(int argc, char* argv[]) {
  LOG(INFO) << "============================================================";
  LOG(INFO) << "=================== Application Startup ====================";
  LOG(INFO) << "============================================================";

  auto shared = std::make_shared<SharedLibrary>();
  auto result = shared->LoadEncryptLibrary("sysinfo.bin");
  LOG(INFO) << "SharedLibrary::LoadEncryptLibrary() = " << result;

  // if (result) {
  //   auto create_plugin = shared->FindFunction<CreatePlugin>("CreatePlugin");
  //   auto destroy_plugin = shared->FindFunction<DestroyPlugin>("DestroyPlugin");
  //   if (create_plugin) {
  //     auto plugin = create_plugin();
  //     if (plugin) {
  //       LOG(INFO) << "Plugin name : " << plugin->Name();
  //       LOG(INFO) << "Plugin version : " << plugin->Version();
  //       destroy_plugin(plugin);
  //     }
  //   }
  // }

  return 0;
}
}  // namespace vcpp

int main(int argc, char* argv[]) {
  // call main function
  return vcpp::Main(argc, argv);
}
