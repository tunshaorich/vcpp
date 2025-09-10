// Copyright 2025 Tencent. All rights reserved.

#pragma once

#include <string>

enum EVPAesMethod {
  kEVPAesECB,
  kEVPAesCBC,
  kEVPAesCTR,
  kEVPAesOFB,
  kEVPAesGCM,
};

bool ReadBinaryFile(std::string& content, const std::string& filepath);
bool WriteBinaryFile(const std::string& content, const std::string& filepath);

bool Encrypt(std::string& output, const std::string& input, const std::string& key, const std::string& iv,
             EVPAesMethod method = kEVPAesECB);
bool Decrypt(std::string& output, const std::string& input, const std::string& key, const std::string& iv,
             EVPAesMethod method = kEVPAesECB);

bool FileEncrypt(const std::string& out_path, const std::string& in_path, const std::string& key, const std::string& iv,
                 EVPAesMethod method = kEVPAesECB);
bool FileDecrypt(const std::string& out_path, const std::string& in_path, const std::string& key, const std::string& iv,
                 EVPAesMethod method = kEVPAesECB);
