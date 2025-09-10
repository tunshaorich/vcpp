// Copyright 2025 Tencent. All rights reserved.

#if defined(_WIN32)

#  include "host/memory_module.h"

#  include <stddef.h>
#  include <windows.h>
#  include <winnt.h>

#  include <cstdint>
#  include <cstdlib>

#  ifdef _WIN64
#    if _M_X64
constexpr uint32_t kHostMachine = IMAGE_FILE_MACHINE_AMD64;
#    elif _M_ARM64
constexpr uint32_t kHostMachine = IMAGE_FILE_MACHINE_ARM64;
#    else
#      error "Unknown machine type"
#    endif  // _M_X64
#  else
constexpr uint32_t kHostMachine = IMAGE_FILE_MACHINE_I386;
#  endif  // _WIN64
constexpr uint32_t kSizeOfRelocation = sizeof(IMAGE_BASE_RELOCATION);

typedef bool(WINAPI *DllEntryProc)(HINSTANCE hinstDLL, uint32_t fdwReason, void *lpReserved);

struct ExportNameEntry {
  const char *name;
  uint16_t index;
};

#  ifdef _WIN64
struct PointerNodeList {
  struct PointerNodeList *next = nullptr;
  void *address = nullptr;
};
#  endif  // _WIN64

typedef struct {
  PIMAGE_NT_HEADERS headers;
  uint8_t *code_base;
  void **modules;
  int module_count;
  bool initialized;
  bool is_dll;
  bool is_relocated;
  ExportNameEntry *name_exports_table;
  uint32_t page_size;
#  ifdef _WIN64
  PointerNodeList *blockedMemory;
#  endif  // _WIN64
} MEMORYMODULE, *PMEMORYMODULE;

struct SECTIONFINALIZEDATA {
  void *address;
  void *aligned_address;
  SIZE_T size;
  uint32_t characteristics;
  bool last;
};

#  define GET_HEADER_DICTIONARY(module, idx) &(module)->headers->OptionalHeader.DataDirectory[idx]

static inline uintptr_t AlignValueDown(uintptr_t value, uintptr_t alignment) { return value & ~(alignment - 1); }

static inline void *AlignAddressDown(void *address, uintptr_t alignment) {
  return (void *)AlignValueDown((uintptr_t)address, alignment);
}

static inline size_t AlignValueUp(size_t value, size_t alignment) { return (value + alignment - 1) & ~(alignment - 1); }

static inline void *OffsetPointer(void *data, ptrdiff_t offset) { return (void *)((uintptr_t)data + offset); }

#  ifdef _WIN64
static void FreePointerList(PointerNodeList *head) {
  PointerNodeList *node = head;
  while (node) {
    PointerNodeList *next;
    VirtualFree(node->address, 0, MEM_RELEASE);
    next = node->next;
    free(node);
    node = next;
  }
}
#  endif  // _WIN64

static bool CheckSize(size_t size, size_t expected) {
  if (size < expected) {
    SetLastError(ERROR_INVALID_DATA);
    return false;
  }

  return true;
}

static bool CopySections(const uint8_t *data, size_t size, PIMAGE_NT_HEADERS old_headers, PMEMORYMODULE module) {
  uint8_t *codeBase = module->code_base;
  uint8_t *dest;
  PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(module->headers);
  for (int i = 0; i < module->headers->FileHeader.NumberOfSections; i++, section++) {
    if (section->SizeOfRawData == 0) {
      // section doesn't contain data in the dll itself, but may define
      // uninitialized data
      uint32_t section_size = old_headers->OptionalHeader.SectionAlignment;
      if (section_size > 0) {
        dest = (uint8_t *)VirtualAlloc(codeBase + section->VirtualAddress, section_size, MEM_COMMIT, PAGE_READWRITE);
        if (dest == nullptr) {
          return false;
        }

        // Always use position from file to support alignments smaller
        // than page size (allocation above will align to page size).
        dest = codeBase + section->VirtualAddress;
        // NOTE: On 64bit systems we truncate to 32bit here but expand
        // again later when "PhysicalAddress" is used.
        section->Misc.PhysicalAddress = (uint32_t)((uintptr_t)dest & 0xffffffff);
        memset(dest, 0, section_size);
      }

      // section is empty
      continue;
    }

    if (!CheckSize(size, section->PointerToRawData + section->SizeOfRawData)) {
      return false;
    }

    // commit memory block and copy data from dll
    dest =
        (uint8_t *)VirtualAlloc(codeBase + section->VirtualAddress, section->SizeOfRawData, MEM_COMMIT, PAGE_READWRITE);
    if (dest == nullptr) {
      return false;
    }

    // Always use position from file to support alignments smaller
    // than page size (allocation above will align to page size).
    dest = codeBase + section->VirtualAddress;
    memcpy(dest, data + section->PointerToRawData, section->SizeOfRawData);
    // NOTE: On 64bit systems we truncate to 32bit here but expand
    // again later when "PhysicalAddress" is used.
    section->Misc.PhysicalAddress = (uint32_t)((uintptr_t)dest & 0xffffffff);
  }

  return true;
}

static SIZE_T GetRealSectionSize(PMEMORYMODULE module, PIMAGE_SECTION_HEADER section) {
  uint32_t size = section->SizeOfRawData;
  if (size == 0) {
    if (section->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) {
      size = module->headers->OptionalHeader.SizeOfInitializedData;
    } else if (section->Characteristics & IMAGE_SCN_CNT_UNINITIALIZED_DATA) {
      size = module->headers->OptionalHeader.SizeOfUninitializedData;
    }
  }
  return static_cast<SIZE_T>(size);
}

static bool FinalizeSection(PMEMORYMODULE module, SECTIONFINALIZEDATA *section) {
  if (section->size == 0) {
    return true;
  }

  if (section->characteristics & IMAGE_SCN_MEM_DISCARDABLE) {
    // section is not needed any more and can safely be freed
    if (section->address == section->aligned_address &&
        (section->last || module->headers->OptionalHeader.SectionAlignment == module->page_size ||
         (section->size % module->page_size) == 0)) {
      // Only allowed to decommit whole pages
      VirtualFree(section->address, section->size, MEM_DECOMMIT);
    }
    return true;
  }

  // determine protection flags based on characteristics
  bool executable = (section->characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
  bool readable = (section->characteristics & IMAGE_SCN_MEM_READ) != 0;
  bool writeable = (section->characteristics & IMAGE_SCN_MEM_WRITE) != 0;

  // Protection flags for memory pages (Executable, Readable, Writeable)
  static uint32_t ProtectionFlags[2][2][2] = {
      {
          // not executable
          {PAGE_NOACCESS, PAGE_WRITECOPY},
          {PAGE_READONLY, PAGE_READWRITE},
      },
      {
          // executable
          {PAGE_EXECUTE, PAGE_EXECUTE_WRITECOPY},
          {PAGE_EXECUTE_READ, PAGE_EXECUTE_READWRITE},
      },
  };

  uint32_t protect = ProtectionFlags[executable][readable][writeable];
  if (section->characteristics & IMAGE_SCN_MEM_NOT_CACHED) {
    protect |= PAGE_NOCACHE;
  }

  // change memory access flags
  DWORD oldProtect;
  return VirtualProtect(section->address, section->size, protect, &oldProtect) != 0;
}

static bool FinalizeSections(PMEMORYMODULE module) {
  PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(module->headers);
#  ifdef _WIN64
  // "PhysicalAddress" might have been truncated to 32bit above, expand to 64bits again.
  uintptr_t image_offset = ((uintptr_t)module->headers->OptionalHeader.ImageBase & 0xffffffff00000000);
#  else   // for 32bit systems
  static const uintptr_t image_offset = 0;
#  endif  // _WIN64
  SECTIONFINALIZEDATA sectionData;
  sectionData.address = (void *)((uintptr_t)section->Misc.PhysicalAddress | image_offset);
  sectionData.aligned_address = AlignAddressDown(sectionData.address, module->page_size);
  sectionData.size = GetRealSectionSize(module, section);
  sectionData.characteristics = section->Characteristics;
  sectionData.last = false;
  section++;

  // loop through all sections and change access flags
  for (int i = 1; i < module->headers->FileHeader.NumberOfSections; i++, section++) {
    void *sectionAddress = (void *)((uintptr_t)section->Misc.PhysicalAddress | image_offset);
    void *alignedAddress = AlignAddressDown(sectionAddress, module->page_size);
    SIZE_T sectionSize = GetRealSectionSize(module, section);
    // Combine access flags of all sections that share a page
    // TODO(fancycode): We currently share flags of a trailing large section
    //   with the page of a first small section. This should be optimized.
    if (sectionData.aligned_address == alignedAddress ||
        (uintptr_t)sectionData.address + sectionData.size > (uintptr_t)alignedAddress) {
      // Section shares page with previous
      if ((section->Characteristics & IMAGE_SCN_MEM_DISCARDABLE) == 0 ||
          (sectionData.characteristics & IMAGE_SCN_MEM_DISCARDABLE) == 0) {
        sectionData.characteristics =
            (sectionData.characteristics | section->Characteristics) & ~IMAGE_SCN_MEM_DISCARDABLE;
      } else {
        sectionData.characteristics |= section->Characteristics;
      }
      sectionData.size = (((uintptr_t)sectionAddress) + ((uintptr_t)sectionSize)) - (uintptr_t)sectionData.address;
      continue;
    }

    if (!FinalizeSection(module, &sectionData)) {
      return false;
    }
    sectionData.address = sectionAddress;
    sectionData.aligned_address = alignedAddress;
    sectionData.size = sectionSize;
    sectionData.characteristics = section->Characteristics;
  }
  sectionData.last = true;
  if (!FinalizeSection(module, &sectionData)) {
    return false;
  }
  return true;
}

static bool ExecuteTLS(PMEMORYMODULE module) {
  uint8_t *codeBase = module->code_base;
  PIMAGE_DATA_DIRECTORY directory = GET_HEADER_DICTIONARY(module, IMAGE_DIRECTORY_ENTRY_TLS);
  if (directory->VirtualAddress == 0) {
    return true;
  }

  PIMAGE_TLS_DIRECTORY tls = (PIMAGE_TLS_DIRECTORY)(codeBase + directory->VirtualAddress);
  PIMAGE_TLS_CALLBACK *callback = (PIMAGE_TLS_CALLBACK *)tls->AddressOfCallBacks;
  if (callback) {
    while (*callback) {
      (*callback)((void *)codeBase, DLL_PROCESS_ATTACH, nullptr);
      callback++;
    }
  }
  return true;
}

static bool PerformBaseRelocation(PMEMORYMODULE module, ptrdiff_t delta) {
  uint8_t *codeBase = module->code_base;
  PIMAGE_DATA_DIRECTORY directory = GET_HEADER_DICTIONARY(module, IMAGE_DIRECTORY_ENTRY_BASERELOC);
  if (directory->Size == 0) {
    return (delta == 0);
  }

  PIMAGE_BASE_RELOCATION relocation = (PIMAGE_BASE_RELOCATION)(codeBase + directory->VirtualAddress);
  for (; relocation->VirtualAddress > 0;) {
    uint8_t *dest = codeBase + relocation->VirtualAddress;
    uint16_t *relInfo = (uint16_t *)OffsetPointer(relocation, kSizeOfRelocation);
    for (uint32_t i = 0; i < ((relocation->SizeOfBlock - kSizeOfRelocation) / 2); i++, relInfo++) {
      // the upper 4 bits define the type of relocation
      int type = *relInfo >> 12;
      // the lower 12 bits define the offset
      int offset = *relInfo & 0xfff;

      switch (type) {
        case IMAGE_REL_BASED_ABSOLUTE:
          // skip relocation
          break;

        case IMAGE_REL_BASED_HIGHLOW: {
          // change complete 32 bit address
          uint32_t *patchAddrHL = (uint32_t *)(dest + offset);
          *patchAddrHL += (uint32_t)delta;
        } break;

#  ifdef _WIN64
        case IMAGE_REL_BASED_DIR64: {
          uintptr_t *patchAddr64 = (uintptr_t *)(dest + offset);
          *patchAddr64 += static_cast<uintptr_t>(delta);
        } break;
#  endif  // _WIN64

        default:
          break;
      }
    }

    // advance to next relocation block
    relocation = (PIMAGE_BASE_RELOCATION)OffsetPointer(relocation, relocation->SizeOfBlock);
  }
  return true;
}

static bool BuildImportTable(PMEMORYMODULE module) {
  uint8_t *codeBase = module->code_base;
  bool result = true;

  PIMAGE_DATA_DIRECTORY directory = GET_HEADER_DICTIONARY(module, IMAGE_DIRECTORY_ENTRY_IMPORT);
  if (directory->Size == 0) {
    return true;
  }

  PIMAGE_IMPORT_DESCRIPTOR descriptor = (PIMAGE_IMPORT_DESCRIPTOR)(codeBase + directory->VirtualAddress);
  for (; !IsBadReadPtr(descriptor, sizeof(IMAGE_IMPORT_DESCRIPTOR)) && descriptor->Name; descriptor++) {
    uintptr_t *thunkRef;
    FARPROC *funcRef;
    HMODULE handle = LoadLibraryA((const char *)(codeBase + descriptor->Name));
    if (handle == nullptr) {
      SetLastError(ERROR_MOD_NOT_FOUND);
      result = false;
      break;
    }

    void **tmp = (void **)realloc(module->modules, (module->module_count + 1) * (sizeof(void *)));
    if (tmp == nullptr) {
      FreeLibrary(handle);
      SetLastError(ERROR_OUTOFMEMORY);
      result = false;
      break;
    }
    module->modules = tmp;

    module->modules[module->module_count++] = handle;
    if (descriptor->OriginalFirstThunk) {
      thunkRef = (uintptr_t *)(codeBase + descriptor->OriginalFirstThunk);
      funcRef = (FARPROC *)(codeBase + descriptor->FirstThunk);
    } else {
      // no hint table
      thunkRef = (uintptr_t *)(codeBase + descriptor->FirstThunk);
      funcRef = (FARPROC *)(codeBase + descriptor->FirstThunk);
    }
    for (; *thunkRef; thunkRef++, funcRef++) {
      if (IMAGE_SNAP_BY_ORDINAL(*thunkRef)) {
        *funcRef = GetProcAddress(handle, (const char *)IMAGE_ORDINAL(*thunkRef));
      } else {
        PIMAGE_IMPORT_BY_NAME thunkData = (PIMAGE_IMPORT_BY_NAME)(codeBase + (*thunkRef));
        *funcRef = GetProcAddress(handle, (const char *)&thunkData->Name);
      }
      if (*funcRef == 0) {
        result = false;
        break;
      }
    }

    if (!result) {
      FreeLibrary(handle);
      SetLastError(ERROR_PROC_NOT_FOUND);
      break;
    }
  }

  return result;
}

void *MemoryLoadLibrary(const void *data, size_t size) {
  if (!CheckSize(size, sizeof(IMAGE_DOS_HEADER))) {
    return nullptr;
  }
  const auto dos_header = reinterpret_cast<const IMAGE_DOS_HEADER *>(data);
  if (dos_header->e_magic != IMAGE_DOS_SIGNATURE) {
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return nullptr;
  }

  if (!CheckSize(size, dos_header->e_lfanew + sizeof(IMAGE_NT_HEADERS))) {
    return nullptr;
  }
  PIMAGE_NT_HEADERS old_header = (PIMAGE_NT_HEADERS) & ((const uint8_t *)(data))[dos_header->e_lfanew];
  if (old_header->Signature != IMAGE_NT_SIGNATURE) {
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return nullptr;
  }

  if (old_header->FileHeader.Machine != kHostMachine) {
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return nullptr;
  }

  if (old_header->OptionalHeader.SectionAlignment & 1) {
    // Only support section alignments that are a multiple of 2
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return nullptr;
  }

  PIMAGE_SECTION_HEADER section = IMAGE_FIRST_SECTION(old_header);
  size_t optional_section_size = old_header->OptionalHeader.SectionAlignment;
  size_t last_section_end = 0;
  for (uint32_t i = 0; i < old_header->FileHeader.NumberOfSections; i++, section++) {
    size_t end_of_section;
    if (section->SizeOfRawData == 0) {
      // Section without data in the DLL
      end_of_section = section->VirtualAddress + optional_section_size;
    } else {
      end_of_section = section->VirtualAddress + section->SizeOfRawData;
    }

    if (end_of_section > last_section_end) {
      last_section_end = end_of_section;
    }
  }

  SYSTEM_INFO system_info;
  GetNativeSystemInfo(&system_info);
  size_t aligned_image_size = AlignValueUp(old_header->OptionalHeader.SizeOfImage, system_info.dwPageSize);
  if (aligned_image_size != AlignValueUp(last_section_end, system_info.dwPageSize)) {
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return nullptr;
  }

  // reserve memory for image of library
  // XXX: is it correct to commit the complete memory region at once?
  //      calling DllEntry raises an exception if we don't...
  uint8_t *code = (uint8_t *)VirtualAlloc(reinterpret_cast<void *>(old_header->OptionalHeader.ImageBase),
                                          aligned_image_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

  if (code == nullptr) {
    // try to allocate memory at arbitrary position
    code = (uint8_t *)VirtualAlloc(nullptr, aligned_image_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (code == nullptr) {
      SetLastError(ERROR_OUTOFMEMORY);
      return nullptr;
    }
  }

#  ifdef _WIN64
  PointerNodeList *blocked_memory = nullptr;
  // Memory block may not span 4 GB boundaries.
  while ((((uintptr_t)code) >> 32) < (((uintptr_t)(code + aligned_image_size)) >> 32)) {
    PointerNodeList *node = (PointerNodeList *)malloc(sizeof(PointerNodeList));
    if (!node) {
      VirtualFree(code, 0, MEM_RELEASE);
      FreePointerList(blocked_memory);
      SetLastError(ERROR_OUTOFMEMORY);
      return nullptr;
    }

    node->next = blocked_memory;
    node->address = code;
    blocked_memory = node;

    code = (uint8_t *)VirtualAlloc(nullptr, aligned_image_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (code == nullptr) {
      FreePointerList(blocked_memory);
      SetLastError(ERROR_OUTOFMEMORY);
      return nullptr;
    }
  }
#  endif  // _WIN64

  PMEMORYMODULE module = (PMEMORYMODULE)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(MEMORYMODULE));
  if (module == nullptr) {
    VirtualFree(code, 0, MEM_RELEASE);
#  ifdef _WIN64
    FreePointerList(blocked_memory);
#  endif  // _WIN64
    SetLastError(ERROR_OUTOFMEMORY);
    return nullptr;
  }

  module->code_base = code;
  module->is_dll = (old_header->FileHeader.Characteristics & IMAGE_FILE_DLL) != 0;
  module->page_size = system_info.dwPageSize;
#  ifdef _WIN64
  module->blockedMemory = blocked_memory;
#  endif  // _WIN64

  do {
    if (!CheckSize(size, old_header->OptionalHeader.SizeOfHeaders)) {
      break;
    }

    // commit memory for headers
    uint8_t *headers =
        (uint8_t *)VirtualAlloc(code, old_header->OptionalHeader.SizeOfHeaders, MEM_COMMIT, PAGE_READWRITE);

    // copy PE header to code
    memcpy(headers, dos_header, old_header->OptionalHeader.SizeOfHeaders);
    module->headers = (PIMAGE_NT_HEADERS) & ((const uint8_t *)(headers))[dos_header->e_lfanew];

    // update position
    module->headers->OptionalHeader.ImageBase = (uintptr_t)code;

    // copy sections from DLL file block to new memory location
    if (!CopySections((const uint8_t *)data, size, old_header, module)) {
      break;
    }

    // adjust base address of imported data
    ptrdiff_t locationDelta =
        (ptrdiff_t)(module->headers->OptionalHeader.ImageBase - old_header->OptionalHeader.ImageBase);
    if (locationDelta != 0) {
      module->is_relocated = PerformBaseRelocation(module, locationDelta);
    } else {
      module->is_relocated = true;
    }

    // load required dlls and adjust function table of imports
    if (!BuildImportTable(module)) {
      break;
    }

    // mark memory pages depending on section headers and release
    // sections that are marked as "discardable"
    if (!FinalizeSections(module)) {
      break;
    }

    // TLS callbacks are executed BEFORE the main loading
    if (!ExecuteTLS(module)) {
      break;
    }

    // get entry point of loaded library
    if (module->headers->OptionalHeader.AddressOfEntryPoint != 0) {
      if (module->is_dll) {
        DllEntryProc DllEntry = (DllEntryProc)(void *)(code + module->headers->OptionalHeader.AddressOfEntryPoint);
        // notify library about attaching to process
        bool successfull = (*DllEntry)((HINSTANCE)code, DLL_PROCESS_ATTACH, 0);
        if (!successfull) {
          SetLastError(ERROR_DLL_INIT_FAILED);
          break;
        }
        module->initialized = true;
      }
    }

    return static_cast<void *>(module);
  } while (false);

  // cleanup
  MemoryFreeLibrary(module);
  return nullptr;
}

static int _compare(const void *a, const void *b) {
  const struct ExportNameEntry *p1 = (const struct ExportNameEntry *)a;
  const struct ExportNameEntry *p2 = (const struct ExportNameEntry *)b;
  return strcmp(p1->name, p2->name);
}

static int _find(const void *a, const void *b) {
  const char **name = (const char **)a;
  const struct ExportNameEntry *p = (const struct ExportNameEntry *)b;
  return strcmp(*name, p->name);
}

void *MemoryGetProcAddress(void *mod, const char *name) {
  PMEMORYMODULE module = static_cast<PMEMORYMODULE>(mod);
  if (module == nullptr) {
    return nullptr;
  }

  uint8_t *code_base = module->code_base;
  uint32_t index = 0;
  PIMAGE_DATA_DIRECTORY directory = GET_HEADER_DICTIONARY(module, IMAGE_DIRECTORY_ENTRY_EXPORT);
  if (directory->Size == 0) {
    // no export table found
    SetLastError(ERROR_PROC_NOT_FOUND);
    return nullptr;
  }

  PIMAGE_EXPORT_DIRECTORY exports = (PIMAGE_EXPORT_DIRECTORY)(code_base + directory->VirtualAddress);
  if (exports->NumberOfNames == 0 || exports->NumberOfFunctions == 0) {
    // DLL doesn't export anything
    SetLastError(ERROR_PROC_NOT_FOUND);
    return nullptr;
  }

  if (HIWORD(name) == 0) {
    // load function by ordinal value
    if (LOWORD(name) < exports->Base) {
      SetLastError(ERROR_PROC_NOT_FOUND);
      return nullptr;
    }

    index = LOWORD(name) - exports->Base;
  } else {
    const ExportNameEntry *found;

    // Lazily build name table and sort it by names
    if (!module->name_exports_table) {
      uint32_t *name_ref = (uint32_t *)(code_base + exports->AddressOfNames);
      uint16_t *ordinal = (uint16_t *)(code_base + exports->AddressOfNameOrdinals);
      auto *entry = (ExportNameEntry *)malloc(exports->NumberOfNames * sizeof(ExportNameEntry));
      if (!entry) {
        SetLastError(ERROR_OUTOFMEMORY);
        return nullptr;
      }
      module->name_exports_table = entry;
      for (uint32_t i = 0; i < exports->NumberOfNames; i++, name_ref++, ordinal++, entry++) {
        entry->name = (const char *)(code_base + (*name_ref));
        entry->index = *ordinal;
      }
      qsort(module->name_exports_table, exports->NumberOfNames, sizeof(ExportNameEntry), _compare);
    }

    // search function name in list of exported names with binary search
    found = (const ExportNameEntry *)bsearch(&name, module->name_exports_table, exports->NumberOfNames,
                                             sizeof(ExportNameEntry), _find);
    if (!found) {
      // exported symbol not found
      SetLastError(ERROR_PROC_NOT_FOUND);
      return nullptr;
    }

    index = found->index;
  }

  if (index > exports->NumberOfFunctions) {
    // name <-> ordinal number don't match
    SetLastError(ERROR_PROC_NOT_FOUND);
    return nullptr;
  }

  // AddressOfFunctions contains the RVAs to the "real" functions
  return (void *)(code_base + (*(uint32_t *)(code_base + exports->AddressOfFunctions + (index * 4))));
}

void MemoryFreeLibrary(void *mod) {
  PMEMORYMODULE module = static_cast<PMEMORYMODULE>(mod);
  if (module == nullptr) {
    return;
  }

  if (module->initialized) {
    // notify library about detaching from process
    DllEntryProc DllEntry =
        (DllEntryProc)(void *)(module->code_base + module->headers->OptionalHeader.AddressOfEntryPoint);
    (*DllEntry)((HINSTANCE)module->code_base, DLL_PROCESS_DETACH, 0);
  }

  free(module->name_exports_table);
  if (module->modules != nullptr) {
    // free previously opened libraries
    for (int i = 0; i < module->module_count; ++i) {
      if (module->modules[i] != nullptr) {
        FreeLibrary(static_cast<HMODULE>(module->modules[i]));
      }
    }
    free(module->modules);
  }

  if (module->code_base != nullptr) {
    // release memory of library
    VirtualFree(module->code_base, 0, MEM_RELEASE);
  }

#  ifdef _WIN64
  FreePointerList(module->blockedMemory);
#  endif  // _WIN64
  HeapFree(GetProcessHeap(), 0, module);
}

#endif  // defined (_WIN32)
