#include "offsets.hpp"
#include "cfg.hpp"
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <json/json.h>

Offsets g_off;

static bool to_addr(const Json::Value &v, uintptr_t &out) {
  if (v.isUInt64()) {
    out = static_cast<uintptr_t>(v.asUInt64());
    return true;
  }
  if (v.isInt64() && v.asInt64() >= 0) {
    out = static_cast<uintptr_t>(v.asInt64());
    return true;
  }
  if (v.isString()) {
    std::string str = v.asString();
    if (str.empty() || str.find('\0') != std::string::npos) {
      return false;
    }
    size_t i = 0;
    while (i < str.size() && std::isspace(static_cast<unsigned char>(str[i]))) {
      ++i;
    }
    if (i >= str.size() || !std::isdigit(static_cast<unsigned char>(str[i]))) {
      return false;
    }
    errno = 0;
    char *end = nullptr;
    unsigned long long val = std::strtoull(str.c_str() + i, &end, 0);
    if (errno == ERANGE || end == str.c_str() + i) {
      return false;
    }
    while (*end && std::isspace(static_cast<unsigned char>(*end))) {
      ++end;
    }
    if (end == str.c_str() + str.size()) {
      out = static_cast<uintptr_t>(val);
      return true;
    }
  }
  return false;
}

static bool get_addr(const Json::Value &obj, const char *k, uintptr_t &out, std::string &err) {
  if (!obj.isMember(k) || !to_addr(obj[k], out) || out == 0) {
    err = std::string("missing or invalid key: ") + k;
    return false;
  }
  return true;
}

static bool get_arr(const Json::Value &obj, const char *k, std::vector<uintptr_t> &out,
                    std::string &err) {
  if (!obj.isMember(k) || !obj[k].isArray()) {
    err = std::string("missing or invalid array: ") + k;
    return false;
  }
  out.clear();
  for (const auto &el : obj[k]) {
    uintptr_t a = 0;
    if (!to_addr(el, a) || a == 0) {
      err = std::string("bad element in array: ") + k;
      return false;
    }
    out.push_back(a);
  }
  return true;
}

static const Json::Value *get_obj(const Json::Value &root, const char *k, std::string &err) {
  if (!root.isMember(k) || !root[k].isObject()) {
    err = std::string("missing section: ") + k;
    return nullptr;
  }
  return &root[k];
}

bool Offsets::load(std::string &err, bool need_client) {
  const auto dir = dll_dir();
  std::ifstream f(dir.empty() ? std::filesystem::path(L"offsets.json") : (dir / L"offsets.json"));
  if (!f.is_open() && !dir.empty()) {
    f.open(L"offsets.json");
  }
  if (!f.is_open()) {
    err = "cannot open offsets.json";
    return false;
  }

  Json::Value root;
  Json::CharReaderBuilder rb;
  std::string parse_err;
  if (!Json::parseFromStream(rb, f, &root, &parse_err) || !root.isObject()) {
    err = parse_err.empty() ? "failed to parse offsets.json" : parse_err;
    return false;
  }

  if (root.isMember("recoil") && root["recoil"].isObject()) {
    const auto &rec = root["recoil"];
    if (rec.isMember("decay") && rec["decay"].isNumeric()) {
      recoil_decay_val = rec["decay"].asFloat();
    }
    if (rec.isMember("min") && rec["min"].isNumeric()) {
      recoil_min_val = rec["min"].asFloat();
    }
  }

  const Json::Value *c = need_client ? get_obj(root, "client", err) : nullptr;
  if (need_client && !c)
    return false;
  const Json::Value *s = get_obj(root, "server", err);
  const Json::Value *e = get_obj(root, "engine", err);
  if (!s || !e)
    return false;

  bool ok = true;
  if (need_client) {
    ok = ok && get_addr(*c, "hz", cli.hz, err);
    ok = ok && get_addr(*c, "dt", cli.dt, err);
    ok = ok && get_addr(*c, "neg_dt", cli.neg_dt, err);
    ok = ok && get_addr(*c, "base_hz", cli.base_hz, err);
    ok = ok && get_addr(*c, "frame_dt", cli.frame_dt, err);
    ok = ok && get_addr(*c, "atk_timing", cli.atk_timing, err);
    ok = ok && get_addr(*c, "drop_interp", cli.drop_interp, err);
    ok = ok && get_addr(*c, "drop_interp_ret", cli.drop_interp_ret, err);
    ok = ok && get_addr(*c, "ent_interp_ok", cli.ent_interp_ok, err);
    ok = ok && get_addr(*c, "ent_move_mode", cli.ent_move_mode, err);
    ok = ok && get_addr(*c, "ent_force_draw", cli.ent_force_draw, err);
    ok = ok && get_addr(*c, "recoil_decay", cli.recoil_decay, err);
    ok = ok && get_addr(*c, "recoil_min", cli.recoil_min, err);
    ok = ok && get_arr(*c, "mul_sites", cli.mul_sites, err);
    ok = ok && get_arr(*c, "mov_sites", cli.mov_sites, err);
    if (!ok)
      return false;
  }

  ok = ok && get_addr(*s, "hz", srv.hz, err);
  ok = ok && get_addr(*s, "dt", srv.dt, err);
  ok = ok && get_addr(*s, "neg_dt", srv.neg_dt, err);
  ok = ok && get_addr(*s, "base_hz", srv.base_hz, err);
  ok = ok && get_addr(*s, "simd_hz", srv.simd_hz, err);
  ok = ok && get_addr(*s, "lerp_dt", srv.lerp_dt, err);
  ok = ok && get_addr(*s, "atk_timing", srv.atk_timing, err);
  ok = ok && get_addr(*s, "recoil_decay", srv.recoil_decay, err);
  ok = ok && get_addr(*s, "recoil_min", srv.recoil_min, err);
  ok = ok && get_arr(*s, "mul_sites", srv.mul_sites, err);
  ok = ok && get_arr(*s, "mov_sites", srv.mov_sites, err);
  if (!ok)
    return false;

  ok = ok && get_addr(*e, "main_dt_imm", eng.main_dt_imm, err);
  ok = ok && get_addr(*e, "alt_dt_imm", eng.alt_dt_imm, err);
  ok = ok && get_addr(*e, "denom_init", eng.denom_init, err);
  ok = ok && get_addr(*e, "main_dt", eng.main_dt, err);
  ok = ok && get_addr(*e, "ded_dt", eng.ded_dt, err);
  ok = ok && get_addr(*e, "filter_hz", eng.filter_hz, err);
  ok = ok && get_addr(*e, "fps_slot", eng.fps_slot, err);
  ok = ok && get_addr(*e, "srv_info_dt", eng.srv_info_dt, err);
  ok = ok && get_addr(*e, "tv_dt_a", eng.tv_dt_a, err);
  ok = ok && get_addr(*e, "tv_dt_b", eng.tv_dt_b, err);
  ok = ok && get_addr(*e, "margin_win", eng.margin_win, err);
  ok = ok && get_addr(*e, "pkt_margin_var", eng.pkt_margin_var, err);
  ok = ok && get_addr(*e, "clk_margin_var", eng.clk_margin_var, err);
  ok = ok && get_addr(*e, "pkt_margin_flags", eng.pkt_margin_flags, err);
  ok = ok && get_addr(*e, "clk_margin_flags", eng.clk_margin_flags, err);
  if (e->isMember("var_max_off")) {
    ok = ok && get_addr(*e, "var_max_off", eng.var_max_off, err);
  }
  if (e->isMember("host_hz_off")) {
    ok = ok && get_addr(*e, "host_hz_off", eng.host_hz_off, err);
  }
  return ok;
}
