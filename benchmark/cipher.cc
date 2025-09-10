// Copyright 2025 Tencent. All rights reserved.

#include "benchmark/cipher.h"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "openssl/aes.h"
#include "openssl/evp.h"

namespace {

const EVP_CIPHER* GetCipher(EVPAesMethod type, size_t length) {
  switch (type) {
    case kEVPAesECB:
      if (length == 16) return EVP_aes_128_ecb();
      if (length == 24) return EVP_aes_192_ecb();
      if (length == 32) return EVP_aes_256_ecb();
    case kEVPAesCBC:
      if (length == 16) return EVP_aes_128_cbc();
      if (length == 24) return EVP_aes_192_cbc();
      if (length == 32) return EVP_aes_256_cbc();
    case kEVPAesCTR:
      if (length == 16) return EVP_aes_128_ctr();
      if (length == 24) return EVP_aes_192_ctr();
      if (length == 32) return EVP_aes_256_ctr();
    case kEVPAesOFB:
      if (length == 16) return EVP_aes_128_ofb();
      if (length == 24) return EVP_aes_192_ofb();
      if (length == 32) return EVP_aes_256_ofb();
    case kEVPAesGCM:
      if (length == 16) return EVP_aes_128_gcm();
      if (length == 24) return EVP_aes_192_gcm();
      if (length == 32) return EVP_aes_256_gcm();
  }
  return EVP_aes_256_ecb();
}

// 使用RAII管理EVP上下文
struct CipherCtxDeleter {
  void operator()(EVP_CIPHER_CTX* ctx) const {
    if (ctx) EVP_CIPHER_CTX_free(ctx);
  }
};

// 使用RAII管理文件指针
struct FileDeleter {
  void operator()(FILE* fp) const {
    if (fp) fclose(fp);
  }
};

}  // namespace

bool ReadBinaryFile(std::string& content, const std::string& filepath) {
  auto fp = fopen(filepath.c_str(), "rb");
  if (!fp) return false;

  fseek(fp, 0, SEEK_END);
  auto fsize = ftell(fp);
  content.resize(fsize);
  fseek(fp, 0, SEEK_SET);
  auto rsize = fread(content.data(), 1, fsize, fp);
  fclose(fp);
  return (fsize == rsize);
}

bool WriteBinaryFile(const std::string& content, const std::string& filepath) {
  FILE* fp = fopen(filepath.c_str(), "wb");
  if (!fp) {
    return false;
  }

  size_t written = fwrite(content.data(), sizeof(char), content.size(), fp);
  fclose(fp);

  return (written == content.size());
}

bool Encrypt(std::string& output, const std::string& input, const std::string& key, const std::string& iv,
             EVPAesMethod method) {
  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 获取密码算法
  const EVP_CIPHER* cipher = GetCipher(method, key.length());
  if (!cipher) return false;

  // 初始化加密上下文
  if (1 != EVP_EncryptInit_ex(ctx.get(), cipher, nullptr, reinterpret_cast<const uint8_t*>(key.data()),
                              reinterpret_cast<const uint8_t*>(iv.data()))) {
    return false;
  }

  // 预分配输出缓冲区（包含填充空间）
  output.resize(input.size() + AES_BLOCK_SIZE);
  int encrypted_len = 0;

  // 加密主数据块
  if (EVP_EncryptUpdate(ctx.get(), reinterpret_cast<uint8_t*>(output.data()), &encrypted_len,
                        reinterpret_cast<const uint8_t*>(input.data()), input.size()) != 1) {
    return false;
  }

  // 处理最终数据块
  int final_len = 0;
  if (EVP_EncryptFinal_ex(ctx.get(), reinterpret_cast<uint8_t*>(output.data()) + encrypted_len, &final_len) != 1) {
    return false;
  }

  // 调整输出到实际大小
  output.resize(encrypted_len + final_len);
  return true;
}

bool Decrypt(std::string& output, const std::string& input, const std::string& key, const std::string& iv,
             EVPAesMethod method) {
  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 获取密码算法
  const EVP_CIPHER* cipher = GetCipher(method, key.length());
  if (!cipher) return false;

  // 初始化解密上下文
  if (1 != EVP_DecryptInit_ex(ctx.get(), cipher, nullptr, reinterpret_cast<const uint8_t*>(key.data()),
                              reinterpret_cast<const uint8_t*>(iv.data()))) {
    return false;
  }

  // 预分配输出缓冲区（包含填充空间）
  output.resize(input.size() + AES_BLOCK_SIZE);
  int decrypted_len = 0;

  // 解密主数据块
  if (EVP_DecryptUpdate(ctx.get(), reinterpret_cast<uint8_t*>(output.data()), &decrypted_len,
                        reinterpret_cast<const uint8_t*>(input.data()), input.size()) != 1) {
    return false;
  }

  // 处理最终数据块
  int final_len = 0;
  if (EVP_DecryptFinal_ex(ctx.get(), reinterpret_cast<uint8_t*>(output.data()) + decrypted_len, &final_len) != 1) {
    return false;
  }

  // 调整输出到实际大小
  output.resize(decrypted_len + final_len);
  return true;
}

bool FileEncrypt(const std::string& out_path, const std::string& in_path, const std::string& key, const std::string& iv,
                 EVPAesMethod method) {
  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 获取密码算法
  const EVP_CIPHER* cipher = GetCipher(method, key.length());
  if (!cipher) return false;

  // 初始化解密上下文
  if (1 != EVP_EncryptInit_ex(ctx.get(), cipher, nullptr, reinterpret_cast<const uint8_t*>(key.data()),
                              reinterpret_cast<const uint8_t*>(iv.data()))) {
    return false;
  }

  // 打开输入文件
  std::unique_ptr<FILE, FileDeleter> in_file(fopen(in_path.c_str(), "rb"));
  if (!in_file) return false;

  // 打开输出文件
  std::unique_ptr<FILE, FileDeleter> out_file(fopen(out_path.c_str(), "wb"));
  if (!out_file) return false;

  // 设置缓冲区
  const size_t buffer_size = 16 * 1024;  // 16KB缓冲区
  std::vector<uint8_t> in_buf(buffer_size + AES_BLOCK_SIZE);
  std::vector<uint8_t> out_buf(buffer_size + AES_BLOCK_SIZE);

  int decrypted_len = 0;
  size_t bytes_read;

  // 流式解密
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

bool FileDecrypt(const std::string& out_path, const std::string& in_path, const std::string& key, const std::string& iv,
                 EVPAesMethod method) {
  std::unique_ptr<EVP_CIPHER_CTX, CipherCtxDeleter> ctx(EVP_CIPHER_CTX_new());
  if (!ctx) return false;

  // 获取密码算法
  const EVP_CIPHER* cipher = GetCipher(method, key.length());
  if (!cipher) return false;

  // 初始化解密上下文
  if (1 != EVP_DecryptInit_ex(ctx.get(), cipher, nullptr, reinterpret_cast<const uint8_t*>(key.data()),
                              reinterpret_cast<const uint8_t*>(iv.data()))) {
    return false;
  }

  // 打开输入文件
  std::unique_ptr<FILE, FileDeleter> in_file(fopen(in_path.c_str(), "rb"));
  if (!in_file) return false;

  // 打开输出文件
  std::unique_ptr<FILE, FileDeleter> out_file(fopen(out_path.c_str(), "wb"));
  if (!out_file) return false;

  // 设置缓冲区
  const size_t buffer_size = 16 * 1024;  // 16KB缓冲区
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
