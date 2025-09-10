// Copyright 2025 Tencent. All rights reserved.

#include "base/version.h"

#include <string_view>

namespace base {

#define __DOCS_MAKE_STRING(x) (#x)
#define __DOCS_STRING(x) __DOCS_MAKE_STRING(x)
#ifdef DOCS_VERSION
static constexpr std::string_view kVersionInfo = __DOCS_STRING(DOCS_VERSION);
#else
static constexpr std::string_view kVersionInfo = __DOCS_STRING(__DATE__##__TIME__);
#endif  // DOCS_VERSION
#undef __DOCS_MAKE_STRING
#undef __DOCS_STRING

std::string_view GetVersion() { return kVersionInfo; }
}  // namespace base
