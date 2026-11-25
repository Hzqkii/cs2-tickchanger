#include "mem.hpp"
#include <cctype>
#include <cstring>
#include <string>
#include <tlhelp32.h>

static bool patch_rip(uint8_t *insn, size_t disp_off, size_t len, uintptr_t old_dst,
                      uintptr_t new_dst) {
  if (!insn || !old_dst || !new_dst || !mem::readable(insn, len))
    return false;

  int32_t cur_disp = 0;
  std::memcpy(&cur_disp, insn + disp_off, sizeof(cur_disp));
  uintptr_t next_ip = reinterpret_cast<uintptr_t>(insn) + len;
  uintptr_t cur_dst = static_cast<uintptr_t>(static_cast<int64_t>(next_ip) + cur_disp);
  if (cur_dst == new_dst)
    return true;
  if (cur_dst != old_dst)
    return false;

  int64_t diff = static_cast<int64_t>(new_dst) - static_cast<int64_t>(next_ip);
  if (diff < INT32_MIN || diff > INT32_MAX)
    return false;

  int32_t next_disp = static_cast<int32_t>(diff);
  return mem::write_raw(insn + disp_off, &next_disp, sizeof(next_disp));
}

static bool match_sse_rip(uint8_t *p, uint8_t op, uintptr_t old_dst, uintptr_t new_dst) {
  // xmm0-xmm7 (mulss/movss [rip+disp32])
  if (p[0] == 0xF3 && p[1] == 0x0F && p[2] == op && (p[3] & 0xC7) == 0x05) {
    return patch_rip(p, 4, 8, old_dst, new_dst);
  }

  // xmm8-xmm15 (REX + mulss/movss [rip+disp32])
  if (p[0] == 0xF3 && (p[1] & 0xF0) == 0x40 && p[2] == 0x0F && p[3] == op &&
      (p[4] & 0xC7) == 0x05) {
    return patch_rip(p, 5, 9, old_dst, new_dst);
  }
  return false;
}

static bool contains_ci(const char *hay, const char *needle) {
  size_t nlen = std::strlen(needle);
  for (; *hay; ++hay) {
    if (_strnicmp(hay, needle, nlen) == 0) {
      return true;
    }
  }
  return false;
}

namespace mem {

bool readable(const void *ptr, size_t len) {
  uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
  if (!ptr || len == 0 || addr < min_addr || addr + len < addr) {
    return false;
  }
  MEMORY_BASIC_INFORMATION mbi{};
  if (!VirtualQuery(ptr, &mbi, sizeof(mbi))) {
    return false;
  }
  if (mbi.State != MEM_COMMIT) {
    return false;
  }
  if ((mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
    return false;
  }
  uintptr_t region_end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
  return addr + len <= region_end;
}

static size_t pe_image_size(uintptr_t base) {
  if (!base || !mem::readable(reinterpret_cast<const void *>(base), sizeof(IMAGE_DOS_HEADER))) {
    return 0;
  }
  IMAGE_DOS_HEADER dos{};
  std::memcpy(&dos, reinterpret_cast<const void *>(base), sizeof(dos));
  if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0) {
    return 0;
  }
  uintptr_t nt_addr = base + static_cast<uintptr_t>(dos.e_lfanew);
  if (!mem::readable(reinterpret_cast<const void *>(nt_addr), sizeof(IMAGE_NT_HEADERS))) {
    return 0;
  }
  IMAGE_NT_HEADERS nt{};
  std::memcpy(&nt, reinterpret_cast<const void *>(nt_addr), sizeof(nt));
  if (nt.Signature != IMAGE_NT_SIGNATURE) {
    return 0;
  }
  return nt.OptionalHeader.SizeOfImage;
}

bool write_raw(void *dst, const void *src, size_t len) {
  if (!dst || !src || len == 0)
    return false;
  DWORD old_prot = 0;
  if (!VirtualProtect(dst, len, PAGE_EXECUTE_READWRITE, &old_prot))
    return false;
  std::memcpy(dst, src, len);
  DWORD tmp_prot = 0;
  bool ok = VirtualProtect(dst, len, old_prot, &tmp_prot) != 0;
  ok = (FlushInstructionCache(GetCurrentProcess(), dst, len) != 0) && ok;
  return ok;
}

bool retarget_mul(uintptr_t addr, uintptr_t old_dst, uintptr_t new_dst) {
  if (!addr || !readable(reinterpret_cast<const void *>(addr), 9))
    return false;
  return match_sse_rip(reinterpret_cast<uint8_t *>(addr), 0x59, old_dst, new_dst);
}

bool retarget_mov(uintptr_t addr, uintptr_t old_dst, uintptr_t new_dst) {
  if (!addr || !readable(reinterpret_cast<const void *>(addr), 9))
    return false;
  return match_sse_rip(reinterpret_cast<uint8_t *>(addr), 0x10, old_dst, new_dst);
}

bool retarget_atk(uintptr_t addr, uintptr_t new_dst) {
  if (!addr || !new_dst || !readable(reinterpret_cast<const void *>(addr), 9))
    return false;
  auto *p = reinterpret_cast<uint8_t *>(addr);
  static constexpr uint8_t sig[] = {0xF3, 0x44, 0x0F, 0x10, 0x1D};
  if (std::memcmp(p, sig, sizeof(sig)) != 0)
    return false;

  int64_t diff = static_cast<int64_t>(new_dst) - static_cast<int64_t>(addr + 9);
  if (diff < INT32_MIN || diff > INT32_MAX)
    return false;

  int32_t disp = static_cast<int32_t>(diff);
  return write_raw(p + 5, &disp, sizeof(disp));
}

Mod Mod::find(const char *name) {
  if (!name)
    return {0, 0};
  if (_stricmp(name, "server.dll") != 0) {
    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(name));
    size_t sz = pe_image_size(base);
    return sz ? Mod{base, sz} : Mod{0, 0};
  }

  HANDLE snap = INVALID_HANDLE_VALUE;
  for (int i = 0; i < 8; ++i) {
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE || GetLastError() != ERROR_BAD_LENGTH) {
      break;
    }
    Sleep(5);
  }
  if (snap == INVALID_HANDLE_VALUE) {
    return {0, 0};
  }

  Mod found{0, 0};
  MODULEENTRY32 me{};
  me.dwSize = sizeof(me);
  if (Module32First(snap, &me)) {
    do {
      if (_stricmp(me.szModule, "server.dll") == 0) {
        if (!contains_ci(me.szExePath, "metamod")) {
          found = {reinterpret_cast<uintptr_t>(me.modBaseAddr), me.modBaseSize};
          break;
        }
      }
    } while (Module32Next(snap, &me));
  }
  CloseHandle(snap);
  return found;
}

}
