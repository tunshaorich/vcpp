#pragma once

#include <string>

#include "base/base_export.h"

namespace base {
std::string StdGenerateUuid();

// RFC 4122
// urn:uuid:123e4567-e89b-12d3-a456-426655440000
std::string AbslGenerateUuid();

std::string StdGenerateUniqueId();
std::string StdGenerateRandomId();
std::string AbslGenerateUniqueId();
BASE_EXPORT std::string AbslGenerateUniqueId2();

}  // namespace base
