#include "patch.hpp"
#include "cfg.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include <cstdint>
#include <cstring>

static bool patch_denom(uintptr_t addr, uint32_t hz, uint32_t field_off) {
  if (!addr || !mem::readable(reinterpret_cast<const void *>(addr), 16)) {
    return false;
  }
  const auto *cur = reinterpret_cast<const uint8_t *>(addr);
  const bool raw =
      (cur[0] == 0x8B && cur[1] == 0x44 && cur[2] == 0x24 && cur[4] == 0xC7 && cur[5] == 0x86);
  const bool done = (cur[0] == 0x31 && cur[1] == 0xD2 && cur[2] == 0x89 && cur[3] == 0x96);
  if (!raw && !done) {
    return false;
  }

  uint8_t code[16] = {
      0x31, 0xD2, 0x89, 0x96, 0x00, 0x00, 0x00, 0x00,
      0xB8, 0x00, 0x00, 0x00, 0x00, 0x85, 0xC0, 0x90,
  };
  std::memcpy(code + 4, &field_off, sizeof(field_off));
  std::memcpy(code + 9, &hz, sizeof(hz));
  return mem::write_raw(reinterpret_cast<void *>(addr), code, sizeof(code));
}

static bool patch_cvar_max(mem::Mod eng, uintptr_t var_rva, uintptr_t max_off, float win) {
  if (!eng.in_range(var_rva, sizeof(uintptr_t)) ||
      !mem::readable(reinterpret_cast<const void *>(eng.rva(var_rva)), sizeof(uintptr_t))) {
    return false;
  }
  uintptr_t var = eng.read<uintptr_t>(var_rva);
  if (!var) {
    return true;
  }
  if (!mem::readable(reinterpret_cast<const void *>(var + max_off), sizeof(float))) {
    return false;
  }
  return mem::write<float>(var + max_off, win);
}

bool patch_engine() {
  auto eng = mem::Mod::find("engine2.dll");
  if (!eng) {
    return false;
  }

  const auto &e = g_off.eng;
  bool ok = true;
  if (!eng.write(e.main_dt_imm, g_cfg.dt)) {
    ok = false;
  }
  if (!eng.write(e.alt_dt_imm, g_cfg.dt)) {
    ok = false;
  }

  if (!eng.in_range(e.denom_init, 16) ||
      !patch_denom(eng.rva(e.denom_init), g_cfg.hz, static_cast<uint32_t>(e.host_hz_off))) {
    log_msg("engine denom patch failed");
    ok = false;
  }

  if (!eng.write(e.main_dt, g_cfg.dt)) {
    ok = false;
  }
  if (!eng.write(e.ded_dt, g_cfg.dt_d)) {
    ok = false;
  }
  if (!eng.write(e.srv_info_dt, g_cfg.dt)) {
    ok = false;
  }
  if (!eng.write(e.tv_dt_a, g_cfg.dt)) {
    ok = false;
  }
  if (!eng.write(e.tv_dt_b, g_cfg.dt)) {
    ok = false;
  }
  if (!eng.write(e.filter_hz, g_cfg.hz_d)) {
    ok = false;
  }
  if (!eng.write(e.fps_slot, g_cfg.hz_f)) {
    ok = false;
  }

  float win = 256.0f / g_cfg.hz_f;
  if (!eng.write(e.margin_win, win)) {
    ok = false;
  }

  if (!eng.write(e.pkt_margin_flags, 0u)) {
    ok = false;
  }
  if (!eng.write(e.clk_margin_flags, 0u)) {
    ok = false;
  }
  if (!patch_cvar_max(eng, e.pkt_margin_var, e.var_max_off, win)) {
    log_msg("pkt margin cvar patch failed");
    ok = false;
  }
  if (!patch_cvar_max(eng, e.clk_margin_var, e.var_max_off, win)) {
    log_msg("clk margin cvar patch failed");
    ok = false;
  }

  log_msg(ok ? "engine2.dll patched" : "engine2.dll patch errors");
  return ok;
}
