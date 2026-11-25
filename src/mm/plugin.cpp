#include "cfg.hpp"
#include "log.hpp"
#include "mem.hpp"
#include "offsets.hpp"
#include "patch.hpp"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <windows.h>

HMODULE g_dll = nullptr;
Cfg g_cfg;

using msg_fn = void (*)(const char *fmt, ...);

static void con_print(const char *s) {
  static msg_fn fn = []() -> msg_fn {
    HMODULE m = GetModuleHandleA("tier0.dll");
    return m ? reinterpret_cast<msg_fn>(reinterpret_cast<void *>(GetProcAddress(m, "Msg")))
             : nullptr;
  }();
  if (fn) {
    fn("%s", s);
  }
}

static void emit(const std::string &s) {
  log_msg(s);
  std::string line = "[tickchanger] " + s + "\n";
  con_print(line.c_str());
}

struct PluginVTable {
  int (*api_ver)(void *);
  void *(*dtor)(void *, unsigned int);
  bool (*load)(void *, int, void *, char *, size_t, bool);
  void (*all_loaded)(void *);
  bool (*query)(void *, char *, size_t);
  bool (*unload)(void *, char *, size_t);
  bool (*pause)(void *, char *, size_t);
  bool (*unpause)(void *, char *, size_t);
  const char *(*author)(void *);
  const char *(*name)(void *);
  const char *(*desc)(void *);
  const char *(*url)(void *);
  const char *(*license)(void *);
  const char *(*ver)(void *);
  const char *(*date)(void *);
  const char *(*tag)(void *);
};

struct Plugin {
  const PluginVTable *vt;
};

static bool g_ok = false;
static uintptr_t g_srv_base = 0;

static int p_api_ver(void *) {
  return 18;
}
static void *p_dtor(void *self, unsigned int) {
  return self;
}

static bool p_load(void *, int, void *, char *err, size_t maxlen, bool late) {
  log_init();
  g_cfg.load();

  std::string load_err;
  if (!g_off.load(load_err, false)) {
    emit("offsets load failed: " + load_err);
    if (err && maxlen) {
      std::snprintf(err, maxlen, "%s", load_err.c_str());
    }
    return false;
  }

  std::ostringstream ss;
  ss << "metamod load | " << g_cfg.hz << " Hz | dt=" << g_cfg.dt << (late ? " (late)" : "");
  emit(ss.str());

  auto srv = mem::Mod::find("server.dll");
  if (!mem::Mod::find("engine2.dll") || !srv) {
    if (err && maxlen) {
      std::snprintf(err, maxlen, "engine2.dll or server.dll not loaded");
    }
    return false;
  }

  if (!patch_engine() || !patch_server()) {
    if (err && maxlen) {
      std::snprintf(err, maxlen, "patch failed (check offsets.json)");
    }
    return false;
  }

  g_srv_base = srv.base;
  g_ok = true;
  emit("ready (" + std::to_string(g_cfg.hz) + " Hz)");
  return true;
}

static void p_all_loaded(void *) {
  if (!g_ok) {
    return;
  }
  auto srv = mem::Mod::find("server.dll");
  if (srv && (srv.base != g_srv_base || srv.read<float>(g_off.srv.dt) != g_cfg.dt)) {
    if (patch_server()) {
      g_srv_base = srv.base;
    }
  }
}

static bool p_query(void *, char *, size_t) {
  return g_ok;
}

static bool p_unload(void *, char *err, size_t maxlen) {
  if (err && maxlen) {
    std::snprintf(err, maxlen, "cannot unload while server is running");
  }
  return false;
}

static bool p_pause(void *, char *, size_t) {
  return true;
}
static bool p_unpause(void *, char *, size_t) {
  return true;
}
static const char *p_author(void *) {
  return "HybridKernel (CSGOAU)";
}
static const char *p_name(void *) {
  return "CS2 Tickrate Changer";
}
static const char *p_desc(void *) {
  return "Server-side CS2 tickrate changer";
}
static const char *p_url(void *) {
  return "https://github.com/Hzqkii";
}
static const char *p_license(void *) {
  return "GPL-3.0";
}
static const char *p_ver(void *) {
  return "2.1.0";
}
static const char *p_date(void *) {
  return __DATE__;
}
static const char *p_tag(void *) {
  return "TICKCHANGER";
}

static constexpr PluginVTable g_vt = {
    &p_api_ver, &p_dtor, &p_load, &p_all_loaded, &p_query,   &p_unload, &p_pause, &p_unpause,
    &p_author,  &p_name, &p_desc, &p_url,        &p_license, &p_ver,    &p_date,  &p_tag,
};

static Plugin g_plugin = {&g_vt};

extern "C" __declspec(dllexport) void *CreateInterface(const char *name, int *code) {
  if (name && std::strcmp(name, "ISmmPlugin") == 0) {
    if (code) {
      *code = 0;
    }
    return &g_plugin;
  }
  if (code) {
    *code = 1;
  }
  return nullptr;
}

BOOL WINAPI DllMain(HINSTANCE mod, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_dll = mod;
    DisableThreadLibraryCalls(mod);
  }
  return TRUE;
}
