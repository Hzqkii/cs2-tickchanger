#include "patch.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include "MinHook.h"
#include <cstdint>
#include <cstring>

#if defined(_MSC_VER)
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#define NOINLINE __declspec(noinline)
#else
#define _ReturnAddress() __builtin_return_address(0)
#define NOINLINE __attribute__((noinline))
#endif

using drop_fn = void (*)(void *, int);
static drop_fn orig_drop = nullptr;
static uintptr_t ret_site = 0;

static bool static_prop(void *ent) {
  if (!ent) {
    return false;
  }
  uintptr_t a = reinterpret_cast<uintptr_t>(ent);
  if (a < mem::min_addr) {
    return false;
  }

  uint8_t interp_ok = *reinterpret_cast<const uint8_t *>(a + g_off.cli.ent_interp_ok);
  int32_t move_mode = *reinterpret_cast<const int32_t *>(a + g_off.cli.ent_move_mode);
  uint8_t force_draw = *reinterpret_cast<const uint8_t *>(a + g_off.cli.ent_force_draw);
  return !interp_ok && move_mode == 0 && !force_draw;
}

static NOINLINE void hooked_drop(void *ent, int list) {
  if (ret_site && reinterpret_cast<uintptr_t>(_ReturnAddress()) == ret_site) {
    if (list >= 5 && static_prop(ent)) {
      return;
    }
  }
  if (orig_drop) {
    orig_drop(ent, list);
  }
}

bool install_interp_hook(uintptr_t addr) {
  static uintptr_t installed_addr = 0;
  if (!addr) {
    return false;
  }

  static constexpr uint8_t prolog[] = {0x40, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x48};
  if (!mem::readable(reinterpret_cast<const void *>(addr), sizeof(prolog))) {
    log_msg("interp addr unreadable");
    return false;
  }

  void *dst = reinterpret_cast<void *>(addr);
  const bool has_prolog = std::memcmp(dst, prolog, sizeof(prolog)) == 0;
  if (installed_addr == addr && !has_prolog) {
    return true;
  }
  if (installed_addr != 0) {
    MH_RemoveHook(reinterpret_cast<void *>(installed_addr));
    installed_addr = 0;
    orig_drop = nullptr;
  }

  if (auto cli = mem::Mod::find("client.dll")) {
    ret_site = cli.rva(g_off.cli.drop_interp_ret);
  }

  if (!has_prolog) {
    log_msg("interp prolog mismatch");
    return false;
  }

  if (MH_CreateHook(dst, reinterpret_cast<void *>(&hooked_drop),
                    reinterpret_cast<void **>(&orig_drop)) != MH_OK) {
    return false;
  }
  if (MH_EnableHook(dst) != MH_OK) {
    MH_RemoveHook(dst);
    orig_drop = nullptr;
    return false;
  }

  installed_addr = addr;
  log_msg("interp hook installed");
  return true;
}
