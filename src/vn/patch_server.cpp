#include "patch.hpp"
#include "cfg.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include <string>

bool patch_server() {
  auto srv = mem::Mod::find("server.dll");
  if (!srv) {
    return false;
  }

  const auto &s = g_off.srv;
  bool ok = true;
  if (!srv.write(s.hz, g_cfg.hz_f)) {
    ok = false;
  }
  if (!srv.write(s.dt, g_cfg.dt)) {
    ok = false;
  }
  if (!srv.write(s.neg_dt, -g_cfg.dt)) {
    ok = false;
  }
  if (!srv.write(s.lerp_dt, g_cfg.dt)) {
    ok = false;
  }

  float lanes[4] = {g_cfg.hz_f, g_cfg.hz_f, g_cfg.hz_f, g_cfg.hz_f};
  if (!srv.write_raw(s.simd_hz, lanes, sizeof(lanes))) {
    ok = false;
  }

  if (!mem::retarget_atk(srv.rva(s.atk_timing), srv.rva(s.hz))) {
    log_msg("server atk timing patch failed");
    ok = false;
  }

  const uintptr_t old_hz = srv.rva(s.base_hz);
  const uintptr_t new_hz = srv.rva(s.hz);

  size_t mul_n = mem::retarget_all(
      srv, s.mul_sites, [&](uintptr_t a) { return mem::retarget_mul(a, old_hz, new_hz); });
  size_t mov_n = mem::retarget_all(
      srv, s.mov_sites, [&](uintptr_t a) { return mem::retarget_mov(a, old_hz, new_hz); });

  if (mul_n != s.mul_sites.size()) {
    log_msg("server mul sites mismatch: " + std::to_string(mul_n) + "/" +
            std::to_string(s.mul_sites.size()));
    ok = false;
  }
  if (mov_n != s.mov_sites.size()) {
    log_msg("server mov sites mismatch: " + std::to_string(mov_n) + "/" +
            std::to_string(s.mov_sites.size()));
    ok = false;
  }

  if (!srv.write(s.recoil_decay, g_off.recoil_decay_val)) {
    ok = false;
  }
  if (!srv.write(s.recoil_min, g_off.recoil_min_val)) {
    ok = false;
  }

  log_msg(ok ? "server.dll patched" : "server.dll patch errors");
  return ok;
}
