// Copyright 2025 Tencent. All rights reserved.

#pragma once

#include <cstddef>

void* MemoryLoadLibrary(const void* data, size_t size);
void MemoryFreeLibrary(void* module);
void* MemoryGetProcAddress(void* module, const char* name);
