// Copyright 2025 Tencent. All rights reserved.

#pragma once

#if defined(COMPONENT_BUILD)
#  if defined(_WIN32)

#    if defined(BASE_EXPORTS)
#      define BASE_EXPORT __declspec(dllexport)
#    else
#      define BASE_EXPORT __declspec(dllimport)
#    endif  // defined(BASE_EXPORTS)

#  else  // !defined(_WIN32)
#    if defined(BASE_EXPORTS)
#      define BASE_EXPORT __attribute__((visibility("default")))
#    else
#      define BASE_EXPORT
#    endif  // defined(BASE_EXPORTS)
#  endif    // defined(_WIN32)

#else  // defined(COMPONENT_BUILD)
#  define BASE_EXPORT
#endif
