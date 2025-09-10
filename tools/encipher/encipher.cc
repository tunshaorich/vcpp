// Copyright 2025 Tencent. All rights reserved.
//
// 加密工具
// 如有需要，可以补上加密方式和密钥

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "absl/flags/flag.h"
#include "absl/flags/parse.h"
#include "absl/flags/usage.h"
#include "absl/flags/usage_config.h"
#include "openssl/aes.h"
#include "openssl/evp.h"
#include "openssl/rand.h"
#include "openssl/types.h"

#ifndef APP_VERSION
#  define APP_VERSION "2.0.0"
#endif

ABSL_FLAG(std::string, i, "path/to/input", "输入文件路径");
ABSL_FLAG(std::string, o, "path/to/output", "输出文件路径");
ABSL_FLAG(bool, d, false, "是否为解密，解密模式无需指定加密模式");
ABSL_FLAG(std::string, mode, "aes-256-cbc", "加密方式");

namespace cipher {

constexpr uint32_t kEncryptSignature = 0x656c6f74;  // 'tole' in little-endian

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

struct CryptoParams {
  std::string cipher;        // 加密模式, e.g. "aes-256-cbc" or "aes-256-gcm"
  std::vector<uint8_t> key;  // 加密密钥
  std::vector<uint8_t> iv;   // 初始向量
};

std::vector<uint8_t> GenerateRandomData(int size) {
  std::vector<uint8_t> data;
  data.resize(size);
  RAND_bytes(reinterpret_cast<uint8_t*>(data.data()), size);
  return data;
}

// 生成文件头，文件头格式：
// | signature(4B：tole) | nid(4B) | key | iv |
static bool WriteFileHeader(const EVP_CIPHER* cipher, const CryptoParams& params, FILE* out_file) {
  // 写入文件头
  const uint32_t nid = EVP_CIPHER_get_nid(cipher);
  const size_t key_size = params.key.size();
  const size_t iv_size = params.iv.size();
  if (key_size != EVP_CIPHER_key_length(cipher) || iv_size != EVP_CIPHER_iv_length(cipher)) {
    return false;
  }
  if (fwrite(&kEncryptSignature, 1, sizeof(kEncryptSignature), out_file) != sizeof(kEncryptSignature)) {
    return false;
  }
  if (fwrite(&nid, 1, sizeof(nid), out_file) != sizeof(nid)) {
    return false;
  }
  if (fwrite(params.key.data(), 1, key_size, out_file) != key_size) {
    return false;
  }
  if (fwrite(params.iv.data(), 1, iv_size, out_file) != iv_size) {
    return false;
  }
  return true;
}

static bool EncryptFile(std::string_view input_path, std::string_view output_path, const CryptoParams& params) {
  // 打开输入文件
  std::unique_ptr<FILE, CFileDeleter> in_file(fopen(input_path.data(), "rb"));
  if (!in_file) return false;

  // 打开输出文件
  std::unique_ptr<FILE, CFileDeleter> out_file(fopen(output_path.data(), "wb"));
  if (!out_file) return false;

  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 获取密码算法
  const auto cipher = EVP_get_cipherbyname(params.cipher.c_str());
  if (!cipher) return false;

  // 写入文件头
  if (!WriteFileHeader(cipher, params, out_file.get())) {
    return false;
  }

  // 初始化加密上下文
  if (1 != EVP_EncryptInit_ex(ctx.get(), cipher, nullptr, params.key.data(), params.iv.data())) {
    return false;
  }

  // 设置缓冲区
  const size_t buffer_size = 64 * 1024;
  std::vector<uint8_t> in_buf(buffer_size + AES_BLOCK_SIZE);
  std::vector<uint8_t> out_buf(buffer_size + AES_BLOCK_SIZE);

  int decrypted_len = 0;
  size_t bytes_read;

  // 流式加密
  while ((bytes_read = fread(in_buf.data(), 1, buffer_size, in_file.get())) > 0) {
    if (EVP_EncryptUpdate(ctx.get(), out_buf.data(), &decrypted_len, in_buf.data(), bytes_read) != 1) {
      return false;
    }
    fwrite(out_buf.data(), 1, decrypted_len, out_file.get());
  }

  // 处理最终块
  if (EVP_EncryptFinal_ex(ctx.get(), out_buf.data(), &decrypted_len) != 1) {
    return false;
  }
  fwrite(out_buf.data(), 1, decrypted_len, out_file.get());

  return true;
}

static bool DecryptFile(std::string_view input_path, std::string_view output_path, CryptoParams& params) {
  // 打开输入文件
  std::unique_ptr<FILE, CFileDeleter> in_file(fopen(input_path.data(), "rb"));
  if (!in_file) return false;

  // 打开输出文件
  std::unique_ptr<FILE, CFileDeleter> out_file(fopen(output_path.data(), "wb"));
  if (!out_file) return false;

  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 读取文件头
  uint32_t signature;
  uint32_t nid;
  if (fread(&signature, 1, sizeof(signature), in_file.get()) != sizeof(signature)) {
    return false;
  }
  if (fread(&nid, 1, sizeof(nid), in_file.get()) != sizeof(nid)) {
    return false;
  }
  // 验证文件头
  if (signature != kEncryptSignature) {
    return false;
  }

  // 获取密码算法
  const auto cipher = EVP_get_cipherbynid(nid);
  if (!cipher) return false;

  params.cipher = EVP_CIPHER_name(cipher);
  // 读取key和iv
  std::vector<uint8_t> key(EVP_CIPHER_key_length(cipher));
  std::vector<uint8_t> iv(EVP_CIPHER_iv_length(cipher));
  if (fread(key.data(), 1, key.size(), in_file.get()) != key.size()) {
    return false;
  }
  if (fread(iv.data(), 1, iv.size(), in_file.get()) != iv.size()) {
    return false;
  }
  if (1 != EVP_DecryptInit_ex(ctx.get(), cipher, nullptr, key.data(), iv.data())) {
    return false;
  }

  // 设置缓冲区
  const size_t buffer_size = 64 * 1024;
  std::vector<uint8_t> in_buf(buffer_size + AES_BLOCK_SIZE);
  std::vector<uint8_t> out_buf(buffer_size + AES_BLOCK_SIZE);
  int decrypted_len = 0;
  size_t bytes_read;

  // 流式解密
  while ((bytes_read = fread(in_buf.data(), 1, buffer_size, in_file.get())) > 0) {
    if (EVP_DecryptUpdate(ctx.get(), out_buf.data(), &decrypted_len, in_buf.data(), bytes_read) != 1) {
      return false;
    }
    fwrite(out_buf.data(), 1, decrypted_len, out_file.get());
  }

  // 处理最终块
  if (EVP_DecryptFinal_ex(ctx.get(), out_buf.data(), &decrypted_len) != 1) {
    return false;
  }
  fwrite(out_buf.data(), 1, decrypted_len, out_file.get());

  return true;
}

static void SetCustomUsageConfig() {
  absl::FlagsUsageConfig config;
  config.version_string = []() { return APP_VERSION "\nBuilt on " __DATE__ " " __TIME__; };
  config.normalize_filename = [](std::string_view filename) {
    return std::filesystem::path(filename).filename().string();
  };

  absl::SetFlagsUsageConfig(config);
  absl::SetProgramUsageMessage("--i=INPUT --o=OUTPUT [--d/--mode=MODE]");
}

int Main(int argc, char** argv) {
  SetCustomUsageConfig();
  absl::ParseCommandLine(argc, argv);
  auto input = absl::GetFlag(FLAGS_i);
  auto output = absl::GetFlag(FLAGS_o);
  auto decrypt = absl::GetFlag(FLAGS_d);

  CryptoParams params;
  bool result = false;

  // 解密模式
  if (decrypt) {
    result = DecryptFile(input, output, params);
  } else {  // 加密模式
    auto cipher_name = absl::GetFlag(FLAGS_mode);
    auto cipher = EVP_get_cipherbyname(cipher_name.c_str());
    if (!cipher) {
      std::cerr << "Unsupported cipher mode: " << cipher_name << std::endl;
      return 1;
    }
    auto key = GenerateRandomData(EVP_CIPHER_key_length(cipher));
    auto iv = GenerateRandomData(EVP_CIPHER_iv_length(cipher));
    params.cipher = cipher_name;
    params.key = key;
    params.iv = iv;
    result = EncryptFile(input, output, params);
  }

  std::cout << "Input : " << input << std::endl;
  std::cout << "Output : " << output << std::endl;
  std::cout << "Action : " << (decrypt ? "Decrypt" : "Encrypt") << std::endl;
  std::cout << "Cipher : " << params.cipher << std::endl;
  std::cout << "Result : " << (result ? "Success" : "Failed") << std::endl;

  return 0;
}
}  // namespace cipher

int main(int argc, char** argv) { return cipher::Main(argc, argv); }
