#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <windows.h>

namespace mem {

constexpr uintptr_t min_addr = 0x10000;

bool readable(const void *ptr, size_t len);
bool write_raw(void *dst, const void *src, size_t len);

template <typename T> inline bool write(uintptr_t addr, const T &val) {
  return write_raw(reinterpret_cast<void *>(addr), &val, sizeof(T));
}

template <typename T> inline T read(uintptr_t addr) {
  T val{};
  std::memcpy(&val, reinterpret_cast<const void *>(addr), sizeof(T));
  return val;
}

bool retarget_mul(uintptr_t addr, uintptr_t old_dst, uintptr_t new_dst);
bool retarget_mov(uintptr_t addr, uintptr_t old_dst, uintptr_t new_dst);
bool retarget_atk(uintptr_t addr, uintptr_t new_dst);

struct Mod {
  uintptr_t base = 0;
  size_t size = 0;

  static Mod find(const char *name);
  explicit operator bool() const { return base != 0 && size != 0; }

  bool in_range(uintptr_t off, size_t len) const {
    return base != 0 && off > 0 && off <= size && len <= size - off;
  }

  uintptr_t rva(uintptr_t off) const { return in_range(off, 1) ? (base + off) : 0; }

  template <typename T> bool write(uintptr_t off, const T &val) const {
    return in_range(off, sizeof(T)) && mem::write<T>(base + off, val);
  }

  bool write_raw(uintptr_t off, const void *src, size_t len) const {
    return in_range(off, len) && mem::write_raw(reinterpret_cast<void *>(base + off), src, len);
  }

  template <typename T> T read(uintptr_t off) const {
    return in_range(off, sizeof(T)) ? mem::read<T>(base + off) : T{};
  }
};

template <typename Fn>
inline size_t retarget_all(const Mod &mod, std::span<const uintptr_t> rvas, Fn &&fn) {
  if (!mod) {
    return 0;
  }
  size_t cnt = 0;
  for (uintptr_t rva : rvas) {
    if (mod.in_range(rva, 9) && fn(mod.base + rva)) {
      cnt++;
    }
  }
  return cnt;
}

}
