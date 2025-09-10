// Copyright 2025 Tencent. All rights reserved.

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <type_traits>

namespace vcpp {

// 动态库加载，绑定到单个插件
class SharedLibrary {
 public:
  SharedLibrary() = default;
  ~SharedLibrary();

  bool IsLoaded() const { return handle_ != nullptr; }
  bool LoadSharedLibrary(const std::string& lib_path);
  bool LoadEncryptLibrary(const std::string& lib_path, const std::string& key = "");
  void UnloadLibrary();

  void* FindFunctionPtr(const std::string& symbol);
  template <auto F>
  auto FindFunction(const std::string& symbol) {
    using FunctionPtr = decltype(F);
    using FunctionSignature = std::remove_pointer_t<FunctionPtr>;
    return std::function<FunctionSignature>(reinterpret_cast<FunctionSignature*>(FindFunctionPtr(symbol)));
  }

 private:
  std::string lib_path_;
  std::shared_ptr<void> handle_ = nullptr;
};

}  // namespace vcpp
