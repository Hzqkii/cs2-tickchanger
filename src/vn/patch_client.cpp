#include "patch.hpp"
#include "cfg.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include <string>

bool patch_client() {
  auto cli = mem::Mod::find("client.dll");
  if (!cli) {
    return false;
  }

  const auto &c = g_off.cli;
  bool ok = true;
  if (!cli.write(c.hz, g_cfg.hz_f)) {
    ok = false;
  }
  if (!cli.write(c.dt, g_cfg.dt)) {
    ok = false;
  }
  if (!cli.write(c.neg_dt, -g_cfg.dt)) {
    ok = false;
  }
  if (!cli.write(c.frame_dt, g_cfg.dt)) {
    ok = false;
  }

  if (!mem::retarget_atk(cli.rva(c.atk_timing), cli.rva(c.hz))) {
    log_msg("client atk timing patch failed");
    ok = false;
  }

  const uintptr_t old_hz = cli.rva(c.base_hz);
  const uintptr_t new_hz = cli.rva(c.hz);

  size_t mul_n = mem::retarget_all(
      cli, c.mul_sites, [&](uintptr_t a) { return mem::retarget_mul(a, old_hz, new_hz); });
  size_t mov_n = mem::retarget_all(
      cli, c.mov_sites, [&](uintptr_t a) { return mem::retarget_mov(a, old_hz, new_hz); });

  if (mul_n != c.mul_sites.size()) {
    log_msg("client mul sites mismatch: " + std::to_string(mul_n) + "/" +
            std::to_string(c.mul_sites.size()));
    ok = false;
  }
  if (mov_n != c.mov_sites.size()) {
    log_msg("client mov sites mismatch: " + std::to_string(mov_n) + "/" +
            std::to_string(c.mov_sites.size()));
    ok = false;
  }

  if (!cli.in_range(c.drop_interp, 7) || !install_interp_hook(cli.rva(c.drop_interp))) {
    log_msg("interp hook failed");
    ok = false;
  }

  if (!cli.write(c.recoil_decay, g_off.recoil_decay_val)) {
    ok = false;
  }
  if (!cli.write(c.recoil_min, g_off.recoil_min_val)) {
    ok = false;
  }

  log_msg(ok ? "client.dll patched" : "client.dll patch errors");
  return ok;
}
