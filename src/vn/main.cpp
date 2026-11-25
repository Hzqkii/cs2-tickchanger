#include "cfg.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include "patch.hpp"
#include "MinHook.h"
#include <sstream>
#include <string>
#include <windows.h>

Cfg g_cfg;

struct ModState {
  uintptr_t base = 0;
  bool ok = false;
  int tries = 0;
};

static bool is_patched(mem::Mod mod, uintptr_t off) {
  return mod && off && mod.read<float>(off) == g_cfg.dt;
}

static bool lock_instance() {
  wchar_t name[64];
  swprintf_s(name, L"Local\\cs2_tickchanger_%lu", GetCurrentProcessId());
  HANDLE mtx = CreateMutexW(nullptr, TRUE, name);
  if (!mtx) {
    return false;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(mtx);
    return false;
  }
  return true;
}

static void sync_one(mem::Mod mod, uintptr_t dt_off, ModState &st, bool (*patch_fn)()) {
  if (!mod) {
    st = {};
    return;
  }
  if (mod.base != st.base) {
    st = {mod.base, false, 0};
  }
  if (st.ok && is_patched(mod, dt_off)) {
    return;
  }
  if (!st.ok && st.tries >= 3) {
    return;
  }
  st.tries++;
  st.ok = patch_fn();
}

DWORD WINAPI run_main(LPVOID) {
  if (!lock_instance()) {
    return 0;
  }

  log_init();
  g_cfg.load();

  std::string err;
  if (!g_off.load(err)) {
    log_msg("offsets load failed: " + err);
    return 1;
  }

  std::ostringstream ss;
  ss << "tickchanger | " << g_cfg.hz << " Hz | dt=" << g_cfg.dt;
  log_msg(ss.str());

  MH_STATUS mh = MH_Initialize();
  if (mh != MH_OK && mh != MH_ERROR_ALREADY_INITIALIZED) {
    log_msg("MH_Initialize failed: " + std::to_string(mh));
  }

  for (int i = 0; i < 600 && !mem::Mod::find("engine2.dll"); i++) {
    Sleep(50);
  }
  if (!mem::Mod::find("engine2.dll")) {
    log_msg("timed out waiting for engine2.dll");
    return 1;
  }

  patch_engine();

  bool srv_up = false;
  ModState cli_st{};
  ModState srv_st{};
  while (true) {
    auto cli = mem::Mod::find("client.dll");
    auto srv = mem::Mod::find("server.dll");
    bool now = static_cast<bool>(srv);
    if (now != srv_up) {
      log_msg(now ? "server.dll loaded" : "server.dll unloaded");
      srv_up = now;
    }
    sync_one(cli, g_off.cli.dt, cli_st, patch_client);
    sync_one(srv, g_off.srv.dt, srv_st, patch_server);
    Sleep(500);
  }
  return 0;
}
