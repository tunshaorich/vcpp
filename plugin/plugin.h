// Copyright 2025 Tencent. All rights reserved.

#pragma once

#include <string>

#include "plugin/plugin_export.h"

namespace vcpp {

class PLUGIN_EXPORT IPlugin {
 public:
  virtual ~IPlugin() = default;

  virtual std::string Name() const = 0;
  virtual std::string Version() const = 0;
  virtual const char* CName() const = 0;
  virtual const char* CVersion() const = 0;
};

}  // namespace vcpp

PLUGIN_CAPI vcpp::IPlugin* CreatePlugin();
PLUGIN_CAPI void DestroyPlugin(vcpp::IPlugin* plugin);
