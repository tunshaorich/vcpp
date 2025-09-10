// Copyright 2025 Tencent. All rights reserved.

#pragma once

#if defined(_WIN32)
#  if defined(PLUGIN_EXPORTS)
#    define PLUGIN_EXPORT __declspec(dllexport)
#  else
#    define PLUGIN_EXPORT __declspec(dllimport)
#  endif  // defined(PLUGIN_EXPORTS)
#else     // defined(_WIN32)
#  if defined(PLUGIN_EXPORTS)
#    define PLUGIN_EXPORT __attribute__((visibility("default")))
#  else
#    define PLUGIN_EXPORT
#  endif  // defined(PLUGIN_EXPORTS)
#endif

#define PLUGIN_CAPI extern "C" PLUGIN_EXPORT
