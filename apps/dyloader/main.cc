// Copyright 2025 Tencent. All rights reserved.

#include <windows.h>

#include <functional>
#include <memory>
#include <string>
#include <type_traits>

#include "absl/log/globals.h"
#include "absl/log/initialize.h"
#include "absl/log/log.h"
#include "apps/dyloader/converter.h"

namespace vcpp {

using tencent::docs::converter::NewOOXMLConverter;
using tencent::docs::converter::OOXMLConverterListener;
using tencent::docs::converter::OOXMLString;

// OOXMLString::OOXMLString(const std::string& s);
constexpr static const char kClsSigOOXMLStringCtor[] =
    "??0OOXMLString@converter@docs@tencent@@QEAA@AEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z";
// OOXMLString::~OOXMLString();
constexpr static const char kClsSigOOXMLStringDtor[] = "??1OOXMLString@converter@docs@tencent@@QEAA@XZ";
// OOXMLConverterListener::OOXMLConverterListener();
constexpr static const char kClsSigOOXMLConverterListenerCtor[] =
    "??0OOXMLConverterListener@converter@docs@tencent@@QEAA@XZ";
// OOXMLConverterListener::~OOXMLConverterListener();
constexpr static const char kClsSigOOXMLConverterListenerDtor[] =
    "??1OOXMLConverterListener@converter@docs@tencent@@UEAA@XZ";

// std::shared_ptr<class tencent::docs::converter::OOXMLConverter> NewOOXMLConverter();
constexpr static const char kFnSigNewOOXMLConverter[] =
    "?NewOOXMLConverter@converter@docs@tencent@@YA?AV?$shared_ptr@VOOXMLConverter@converter@docs@tencent@@@std@@XZ";

class SharedLibraryLoader {
 public:
  SharedLibraryLoader() = default;
  ~SharedLibraryLoader() { UnloadLibrary(); }

  bool IsLoaded() const { return handle_ != nullptr; }

  bool LoadSharedLibrary(const std::wstring& lib_path) {
    if (IsLoaded()) {
      if (lib_path == lib_path_) {
        return true;
      } else {
        UnloadLibrary();
      }
    }

    auto handle = LoadLibrary(lib_path.c_str());
    if (handle != nullptr) {
      handle_ = std::shared_ptr<std::remove_pointer<HMODULE>::type>(handle, [](HMODULE handle) {
        if (handle) {
          FreeLibrary(handle);
        }
      });
      lib_path_ = lib_path;
      return true;
    }
    return false;
  }

  void UnloadLibrary() {
    handle_.reset();
    lib_path_.clear();
  }

  FARPROC FindFunctionPtr(const std::string& symbol) const {
    if (handle_) {
      return GetProcAddress(handle_.get(), symbol.c_str());
    }
    return nullptr;
  }

  template <auto F>
  auto FindFunction(const std::string& symbol) {
    using FunctionPtr = decltype(F);
    using FunctionSignature = std::remove_pointer_t<FunctionPtr>;
    return std::function<FunctionSignature>(reinterpret_cast<FunctionSignature*>(FindFunctionPtr(symbol)));
  }

 private:
  std::wstring lib_path_;
  std::shared_ptr<std::remove_pointer<HMODULE>::type> handle_ = nullptr;
};

std::string WstringToString(const std::wstring& input) {
  int size = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), input.length(), 0, 0, nullptr, nullptr);
  if (size > 0) {
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, input.c_str(), input.length(), result.data(), size, nullptr, nullptr);
    return result;
  }
  return std::string();
}

int Main(int argc, wchar_t* argv[]) {
  absl::InitializeLog();
  absl::SetStderrThreshold(absl::LogSeverity::kInfo);
  LOG(INFO) << "============================================================";
  LOG(INFO) << "=================== Application Startup ====================";
  LOG(INFO) << "============================================================";

  if (argc < 2) {
    LOG(ERROR) << "Usage: " << argv[0] << " <shared_library_path>";
    return -1;
  }

  std::string arguments;
  for (int i = 2; i < argc; ++i) {
    auto arg = WstringToString(argv[i]);
    LOG(INFO) << "argv[" << i << "] = " << arg;
    arguments.append(arg);
    if (i < argc - 1) {
      arguments.append(" ");
    }
  }

  auto shared = std::make_shared<SharedLibraryLoader>();
  auto result = shared->LoadSharedLibrary(argv[1]);
  LOG_IF(FATAL, !result) << "Failed to load shared library: " << WstringToString(argv[1]);

  auto ctorStr =
      reinterpret_cast<void* (*)(void*, const std::string&)>(shared->FindFunctionPtr(kClsSigOOXMLStringCtor));
  auto dtorStr = reinterpret_cast<void (*)(void*)>(shared->FindFunctionPtr(kClsSigOOXMLStringDtor));
  auto ctorLis = reinterpret_cast<void* (*)(void*)>(shared->FindFunctionPtr(kClsSigOOXMLConverterListenerCtor));
  auto dtorLis = reinterpret_cast<void (*)(void*)>(shared->FindFunctionPtr(kClsSigOOXMLConverterListenerDtor));
  auto fnNewOOXMLConverter = shared->FindFunction<NewOOXMLConverter>(kFnSigNewOOXMLConverter);
  LOG_IF(FATAL, !ctorStr) << "FindFunction FAILED:" << kClsSigOOXMLStringCtor;
  LOG_IF(FATAL, !dtorStr) << "FindFunction FAILED:" << kClsSigOOXMLStringDtor;
  LOG_IF(FATAL, !ctorLis) << "FindFunction FAILED:" << kClsSigOOXMLConverterListenerCtor;
  LOG_IF(FATAL, !dtorLis) << "FindFunction FAILED:" << kClsSigOOXMLConverterListenerDtor;
  LOG_IF(FATAL, !fnNewOOXMLConverter) << "FindFunction FAILED:" << kFnSigNewOOXMLConverter;
  if (!ctorStr || !dtorStr || !ctorLis || !dtorLis || !fnNewOOXMLConverter) {
    return -1;
  }

  std::shared_ptr<void> oxs_memory(new uint8_t[sizeof(OOXMLString)]);
  if (!oxs_memory) {
    return 1;
  }
  std::shared_ptr<OOXMLString> oxs_ptr(reinterpret_cast<OOXMLString*>(ctorStr(oxs_memory.get(), arguments)), dtorStr);
  if (!oxs_ptr) {
    return 1;
  }

  std::shared_ptr<void> listener_memory(new uint8_t[sizeof(OOXMLConverterListener)]);
  if (!listener_memory) {
    return 1;
  }
  std::shared_ptr<OOXMLConverterListener> listener_ptr(
      reinterpret_cast<OOXMLConverterListener*>(ctorLis(listener_memory.get())), dtorLis);
  if (!listener_ptr) {
    return 1;
  }
  auto listener = std::shared_ptr<OOXMLConverterListener>(listener_ptr.get(), dtorLis);

  auto converter = fnNewOOXMLConverter();
  if (!converter) {
    return 1;
  }
  converter->SetOOXMLConverterListenner(listener);
  int retval = converter->Open(*oxs_ptr);
  if (retval != 0) {
    LOG(ERROR) << "Open file failed: " << retval << ", " << arguments;
    return -1;
  } else {
    LOG(INFO) << "Open file success: " << arguments;
  }

  return 0;
}
}  // namespace vcpp

int wmain(int argc, wchar_t* argv[]) {
  // call main function
  return vcpp::Main(argc, argv);
}
