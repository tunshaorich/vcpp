// Copyright 2025 Tencent. All rights reserved.

#include "host/shared_library.h"

#include <stdlib.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#if defined(__linux__)
#  include <dlfcn.h>          // RTLD_LOCAL, RTLD_NOW, dlclose, dlopen, dlsym
#  include <fcntl.h>          // O_CLOEXEC
#  include <linux/version.h>  // LINUX_VERSION_CODE
#  include <unistd.h>         // close, unlink

#  if LINUX_VERSION_CODE >= KERNEL_VERSION(3, 17, 0)
#    include <linux/memfd.h>  // MFD_CLOEXEC
#    include <sys/syscall.h>  // syscall
#    define HAVE_MEMFD_CREATE 1
#    ifndef SYS_memfd_create
#      if defined(__x86_64__)
#        define SYS_memfd_create 319
#      elif defined(__i386__)
#        define SYS_memfd_create 356
#      elif defined(__aarch64__)
#        define SYS_memfd_create 279
#      elif defined(__arm__)
#        define SYS_memfd_create 385
#      endif
#    endif
#  endif
#elif defined(__APPLE__) && defined(__MACH__)
#  include <dlfcn.h>   // RTLD_LOCAL, RTLD_NOW, dlclose, dlopen, dlsym
#  include <fcntl.h>   // O_CLOEXEC
#  include <unistd.h>  // close, unlink
#elif defined(_WIN32)
#  include <windows.h>

#  include "host/memory_module.h"

#else  // unsupported
#  warning "SharedLibrary not supported on this platform"
#endif

#include "openssl/aes.h"
#include "openssl/evp.h"

namespace vcpp {

using WriteMemoryFunction = std::function<int(const uint8_t* data, size_t size)>;
using NotifySizeFunction = std::function<void(size_t size)>;
constexpr uint32_t kEncryptSignature = 0x656c6f74;  // 'tole' in little-endian

namespace {

////////////////////////////////////////////////////////////
// 使用RAII管理EVP上下文
struct CipherCtxDeleter {
  void operator()(EVP_CIPHER_CTX* ctx) const {
    if (ctx) EVP_CIPHER_CTX_free(ctx);
  }
};

// 使用RAII管理文件指针
struct CFileDeleter {
  void operator()(FILE* fp) const {
    if (fp) fclose(fp);
  }
};

#if defined(__linux__) || (defined(__APPLE__) && defined(__MACH__))

// RAII包装器：自动关闭文件
class ScopedClose {
 public:
  explicit ScopedClose(int fd) : fd_(fd) {}
  ~ScopedClose() {
    if (fd_ != -1) {
      close(fd_);
    }
  }
  ScopedClose(const ScopedClose&) = delete;
  ScopedClose& operator=(const ScopedClose&) = delete;

 private:
  int fd_ = -1;
};

// RAII包装器：自动删除临时文件
class ScopedUnlink {
 public:
  explicit ScopedUnlink(const std::string& path) : path_(path) {}
  ~ScopedUnlink() {
    if (!path_.empty()) {
      unlink(path_.c_str());
    }
  }
  ScopedUnlink(const ScopedUnlink&) = delete;
  ScopedUnlink& operator=(const ScopedUnlink&) = delete;

 private:
  std::string path_;
};

#endif  // defined(__linux__) || (defined(__APPLE__) && defined(__MACH__))

// 流式文件解密，一次64KB，直接通过Callback回写，避免二次拷贝
// write_memory：写入解密数据的回调函数，返回写入的长度
// origin_size：通知原始文件大小的回调函数
// return：是否成功
bool FileDecrypt(std::string_view input_path,
                 WriteMemoryFunction write_memory,         // 写入解密数据的回调函数
                 NotifySizeFunction origin_size = nullptr  // 通知原始文件大小的回调函数
) {
  std::unique_ptr<FILE, CFileDeleter> in_file(fopen(input_path.data(), "rb"));
  if (!in_file) {
    return false;
  }

  // 解析文件头，文件头格式：
  // | signature(4B：tole) | nid(4B) | key | iv |
  uint32_t signature = 0, nid = 0;
  if ((fread(&signature, sizeof(signature), 1, in_file.get()) != 1) || signature != kEncryptSignature) {
    return false;
  }
  if (fread(&nid, sizeof(nid), 1, in_file.get()) != 1) {
    return false;
  }
  auto cipher = EVP_get_cipherbynid(nid);
  if (!cipher) {
    return false;
  }
  std::vector<uint8_t> key(EVP_CIPHER_key_length(cipher));
  std::vector<uint8_t> iv(EVP_CIPHER_iv_length(cipher));
  if ((fread(key.data(), 1, key.size(), in_file.get()) != key.size()) ||
      (fread(iv.data(), 1, iv.size(), in_file.get()) != iv.size())) {
    return false;
  }

  if (origin_size) {
    auto pos = ftell(in_file.get());
    fseek(in_file.get(), 0, SEEK_END);
    auto size = ftell(in_file.get()) - pos;
    origin_size(size);
    fseek(in_file.get(), pos, SEEK_SET);
  }

  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) {
    return false;
  }

  if (EVP_DecryptInit_ex(ctx.get(), cipher, nullptr, key.data(), iv.data()) != 1) {
    return false;
  }

  // 分块解密避免一次性读取大文件
  constexpr size_t buffer_size = 64 * 1024;
  std::vector<uint8_t> ibuffer(buffer_size);
  std::vector<uint8_t> obuffer(buffer_size + AES_BLOCK_SIZE);
  size_t ilength = 0;
  int olength = 0;

  // 流式解密
  while ((ilength = fread(ibuffer.data(), 1, buffer_size, in_file.get())) > 0) {
    if (EVP_DecryptUpdate(ctx.get(), obuffer.data(), &olength, ibuffer.data(), ilength) != 1) {
      return false;
    }
    if (write_memory(obuffer.data(), olength) != olength) {
      return false;
    }
  }
  // 处理最终块
  if (EVP_DecryptFinal_ex(ctx.get(), obuffer.data(), &olength) != 1) {
    return false;
  }
  if (write_memory(obuffer.data(), olength) != olength) {
    return false;
  }

  return true;
}

#if defined(__linux__)

// 加载加密的动态库，直接解密至内存
static std::shared_ptr<void> LoadEncryptLibraryLinux(const std::string& lib_path) {
#  if defined(HAVE_MEMFD_CREATE) && HAVE_MEMFD_CREATE
  // 内存加载方案，创建内存文件描述符
  int memfd = syscall(SYS_memfd_create, "", MFD_CLOEXEC);
#  else
  // 回退方案：使用缓存文件
  char tmp_path[] = "/tmp/memfd-XXXXXX";
  int memfd = mkostemp(tmp_path, O_CLOEXEC);
  unlink(tmp_path);  // 删除磁盘文件
#  endif
  if (memfd == -1) {
    return nullptr;
  }
  ScopedClose close_memfd(memfd);

  if (!FileDecrypt(lib_path, [&](const void* data, size_t size) { return write(memfd, data, size); })) {
    return nullptr;
  }

  // 从内存打开动态库
  auto fdfn = "/proc/self/fd/" + std::to_string(memfd);
  auto handle = dlopen(fdfn.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    return nullptr;
  }
  return std::shared_ptr<void>(handle, [](void* handle) {
    if (handle) dlclose(handle);
  });
}

#elif defined(_WIN32)

static std::shared_ptr<void> LoadEncryptLibraryWindows(const std::string& lib_path) {
  std::vector<uint8_t> decrypted;
  if (!FileDecrypt(
          lib_path,
          [&](const uint8_t* data, size_t size) {
            decrypted.insert(decrypted.end(), data, data + size);
            return size;
          },
          [&](size_t size) { decrypted.reserve(size + AES_BLOCK_SIZE); })) {
    return nullptr;
  }
  decrypted.shrink_to_fit();

  auto handle = MemoryLoadLibrary(decrypted.data(), decrypted.size());
  if (!handle) {
    return nullptr;
  }
  return std::shared_ptr<void>(handle, [](void* handle) {
    if (handle) MemoryFreeLibrary(handle);
  });
}

#elif defined(__APPLE__) && defined(__MACH__)

static std::shared_ptr<void> LoadEncryptLibraryMac(const std::string& lib_path) {
  char tmp_path[] = "/tmp/memfd-XXXXXX";
  int memfd = mkostemp(tmp_path, O_CLOEXEC);
  if (memfd == -1) {
    return nullptr;
  }
  ScopedUnlink auto_unlink(tmp_path);
  ScopedClose auto_close_memfd(memfd);

  if (!FileDecrypt(lib_path, [&](const void* data, size_t size) { return write(memfd, data, size); })) {
    return nullptr;
  }

  auto handle = dlopen(tmp_path, RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    return nullptr;
  }

  return std::shared_ptr<void>(handle, [](void* handle) {
    if (handle) dlclose(handle);
  });
}

#endif  // defined(__linux__)

}  // namespace

SharedLibrary::~SharedLibrary() { UnloadLibrary(); }

bool SharedLibrary::LoadSharedLibrary(const std::string& lib_path) {
  if (IsLoaded()) {
    if (lib_path == lib_path_) {
      return true;
    } else {
      UnloadLibrary();
    }
  }

#if defined(__linux__) || (defined(__APPLE__) && defined(__MACH__))
  auto handle = dlopen(lib_path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (handle != nullptr) {
    handle_ = std::shared_ptr<void>(handle, [](void* handle) {
      if (handle) dlclose(handle);
    });
    lib_path_ = lib_path;
    return true;
  }
#elif defined(_WIN32)
  auto handle = LoadLibraryA(lib_path.c_str());
  if (handle != nullptr) {
    handle_ = std::shared_ptr<void>(static_cast<void*>(handle), [](void* handle) {
      if (handle) {
        auto module = static_cast<HMODULE>(handle);
        FreeLibrary(module);
      }
    });
    lib_path_ = lib_path;
    return true;
  }
#endif
  return false;
}

bool SharedLibrary::LoadEncryptLibrary(const std::string& lib_path, const std::string& key) {
  if (IsLoaded()) {
    if (lib_path == lib_path_) {
      return true;
    } else {
      UnloadLibrary();
    }
  }

  handle_ =
#if defined(__linux__)
      LoadEncryptLibraryLinux(lib_path);
#elif defined(__APPLE__) && defined(__MACH__)
      LoadEncryptLibraryMac(lib_path);
#elif defined(_WIN32)
      LoadEncryptLibraryWindows(lib_path);
#else
      nullptr;
#endif
  if (handle_) {
    lib_path_ = lib_path;
    return true;
  }
  return false;
}

void* SharedLibrary::FindFunctionPtr(const std::string& symbol) {
#if defined(__linux__) || (defined(__APPLE__) && defined(__MACH__))
  if (handle_) return dlsym(handle_.get(), symbol.c_str());
#elif defined(_WIN32)
  if (handle_) {
    return MemoryGetProcAddress(handle_.get(), symbol.c_str());
  }
#endif
  return nullptr;
}

void SharedLibrary::UnloadLibrary() {
  handle_.reset();
  lib_path_.clear();
}

}  // namespace vcpp
