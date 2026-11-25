#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct ClientOff {
  uintptr_t hz = 0;
  uintptr_t dt = 0;
  uintptr_t neg_dt = 0;
  uintptr_t base_hz = 0;
  uintptr_t frame_dt = 0;
  uintptr_t atk_timing = 0;
  uintptr_t drop_interp = 0;
  uintptr_t drop_interp_ret = 0;
  uintptr_t ent_interp_ok = 0;
  uintptr_t ent_move_mode = 0;
  uintptr_t ent_force_draw = 0;
  uintptr_t recoil_decay = 0;
  uintptr_t recoil_min = 0;
  std::vector<uintptr_t> mul_sites;
  std::vector<uintptr_t> mov_sites;
};

struct ServerOff {
  uintptr_t hz = 0;
  uintptr_t dt = 0;
  uintptr_t neg_dt = 0;
  uintptr_t base_hz = 0;
  uintptr_t simd_hz = 0;
  uintptr_t lerp_dt = 0;
  uintptr_t atk_timing = 0;
  uintptr_t recoil_decay = 0;
  uintptr_t recoil_min = 0;
  std::vector<uintptr_t> mul_sites;
  std::vector<uintptr_t> mov_sites;
};

struct EngineOff {
  uintptr_t main_dt_imm = 0;
  uintptr_t alt_dt_imm = 0;
  uintptr_t denom_init = 0;
  uintptr_t main_dt = 0;
  uintptr_t ded_dt = 0;
  uintptr_t filter_hz = 0;
  uintptr_t fps_slot = 0;
  uintptr_t srv_info_dt = 0;
  uintptr_t tv_dt_a = 0;
  uintptr_t tv_dt_b = 0;
  uintptr_t margin_win = 0;
  uintptr_t pkt_margin_var = 0;
  uintptr_t clk_margin_var = 0;
  uintptr_t pkt_margin_flags = 0;
  uintptr_t clk_margin_flags = 0;
  uintptr_t var_max_off = 0x58;
  uintptr_t host_hz_off = 0x170;
};

struct Offsets {
  float recoil_decay_val = -4.50f;
  float recoil_min_val = 0.140625f;
  ClientOff cli;
  ServerOff srv;
  EngineOff eng;

  bool load(std::string &err, bool need_client = true);
};

extern Offsets g_off;
