// Copyright 2025 Tencent. All rights reserved.

#include "plugin/plugin.h"

#include <string>

#include "plugin/plugin_export.h"

namespace vcpp {

class PLUGIN_EXPORT SysInfoPlugin : public IPlugin {
 public:
  SysInfoPlugin() = default;
  ~SysInfoPlugin() override = default;

  std::string Name() const override { return "sysinfo"; }
  std::string Version() const override { return "0.0.0"; }
  const char* CName() const override { return "sysinfo"; }
  const char* CVersion() const override { return "0.0.0"; }
};

}  // namespace vcpp

PLUGIN_CAPI vcpp::IPlugin* CreatePlugin() { return new vcpp::SysInfoPlugin(); }
PLUGIN_CAPI void DestroyPlugin(vcpp::IPlugin* plugin) { delete plugin; }
