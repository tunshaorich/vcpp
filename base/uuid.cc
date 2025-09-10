
#include "base/uuid.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

#include "absl/random/random.h"

namespace base {
std::string StdGenerateUuid() {
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_int_distribution<> dis(0, 255);

  std::stringstream ss;
  for (int i = 0; i < 16; i++) {
    int r = dis(gen);
    if (i == 6) {
      r = (r & 0x0f) | 0x40;  // set version to 4
    } else if (i == 8) {
      r = (r & 0x3f) | 0x80;  // set variant to RFC 4122
    }
    ss << std::hex << std::setw(2) << std::setfill('0') << r;
    if (i == 3 || i == 5 || i == 7 || i == 9) {
      ss << "-";
    }
  }
  return ss.str();
}

// RFC 4122
// urn:uuid:123e4567-e89b-12d3-a456-426655440000
std::string AbslGenerateUuid() {
  static absl::BitGen gen;
  static std::string_view uuid_chars = "0123456789abcdefABCDEF";
  static constexpr int kUUIDSize = 36;
  std::string uuid_str(kUUIDSize, '\0');
  std::string::size_type uuid_pos = 0;

  for (int i = 0; i < 16; ++i) {
    int die_roll = absl::Uniform(gen, 0, 255);
    if (i == 6) die_roll = (die_roll & 0x0F) | 0x40;  // version 4
    if (i == 8) die_roll = (die_roll & 0x3F) | 0x80;  // variant 1

    uuid_str[uuid_pos++] = uuid_chars[die_roll & 0x0f];  // 低8位
    uuid_str[uuid_pos++] = uuid_chars[die_roll >> 4];    // 高8位
    bool has_hyphen = (i == 3 || i == 5 || i == 7 || i == 9);
    if (has_hyphen) {
      uuid_str[uuid_pos++] = '-';
    }
  }

  return uuid_str;
}

static unsigned GenerateSeed() {
  try {
    // 由于 random_device 可能失效返回相同数值，在返回结果中引入时间戳
    return std::random_device()() ^
           std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch())
               .count();
  } catch (...) {
    // random_device可能会抛出异常，异常后使用时间戳代替
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
  }
}

std::string StdGenerateUniqueId() {
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_int_distribution<> uniform_dist(0, 35);
  std::stringstream ss;
  for (int i = 0; i < 6; i++) {
    int r = uniform_dist(gen);
    if (r < 10) {
      ss << r;
    } else {
      ss << static_cast<char>('a' + (r - 10));
    }
  }
  return ss.str();
}

std::string AbslGenerateUniqueId() {
  static constexpr std::string_view kCharPool = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  static constexpr int kPoolSize = kCharPool.length();
  static constexpr int kIdSize = 6;
  static absl::BitGen gen;
  std::string id_str(kIdSize, '\0');

  for (int i = 0; i < kIdSize; ++i) {
    int die_roll = absl::Uniform(gen, 0, kPoolSize - 1);
    id_str[i] = kCharPool[die_roll];
  }

  return id_str;
}

std::string AbslGenerateUniqueId2() {
  static constexpr std::string_view kCharPool = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
  static constexpr int kPoolSize = kCharPool.length();
  static constexpr int kIdSize = 6;
  static absl::BitGen gen;
  std::string id_str(kIdSize, '\0');

  for (int i = 0; i < kIdSize; ++i) {
    int die_roll = absl::Uniform(gen, 0, kPoolSize - 1);
    id_str[i] = kCharPool[die_roll];
  }

  return id_str;
}

std::string StdGenerateRandomId() {
  std::default_random_engine engine(GenerateSeed());
  std::uniform_int_distribution uniform_dist(0, 35);
  std::stringstream ss;
  for (int i = 0; i < 6; ++i) {
    auto r = uniform_dist(engine);
    if (r < 10) {
      ss << r;
    } else {
      ss << static_cast<char>('a' + (r - 10));
    }
  }
  return ss.str();
}

}  // namespace base
