#pragma once
#include <cerrno>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <string>
#include <windows.h>
#include <shellapi.h>

extern HMODULE g_dll;

inline std::filesystem::path dll_dir() {
  if (!g_dll) {
    return {};
  }
  std::wstring buf(MAX_PATH, L'\0');
  while (true) {
    DWORD n = GetModuleFileNameW(g_dll, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0) {
      return {};
    }
    if (n < buf.size()) {
      buf.resize(n);
      return std::filesystem::path(buf).parent_path();
    }
    if (buf.size() >= 32768) {
      return {};
    }
    buf.resize(buf.size() * 2);
  }
}

inline bool parse_hz_w(const wchar_t *s, uint32_t min_v, uint32_t max_v, uint32_t &out) {
  if (!s) {
    return false;
  }
  while (*s == L' ' || *s == L'\t') {
    ++s;
  }
  if (*s < L'0' || *s > L'9') {
    return false;
  }
  errno = 0;
  wchar_t *end = nullptr;
  unsigned long v = std::wcstoul(s, &end, 10);
  while (end && (*end == L' ' || *end == L'\t')) {
    ++end;
  }
  if (errno == ERANGE || !end || *end != L'\0' || v < min_v || v > max_v) {
    return false;
  }
  out = static_cast<uint32_t>(v);
  return true;
}

struct Cfg {
  static constexpr uint32_t min_hz = 30;
  static constexpr uint32_t max_hz = 512;
  static constexpr uint32_t def_hz = 128;

  uint32_t hz = def_hz;
  float hz_f = static_cast<float>(def_hz);
  double hz_d = static_cast<double>(def_hz);
  float dt = 1.0f / static_cast<float>(def_hz);
  double dt_d = 1.0 / static_cast<double>(def_hz);

  void load() {
    const auto dir = dll_dir();
    std::ifstream f(dir.empty() ? std::filesystem::path(L"tickrate.txt") : (dir / L"tickrate.txt"));
    if (!f.is_open() && !dir.empty()) {
      f.open(L"tickrate.txt");
    }
    if (f.is_open()) {
      uint32_t v = 0;
      if ((f >> v) && v >= min_hz && v <= max_hz) {
        hz = v;
      }
    }

    int argc = 0;
    if (LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
      for (int i = 1; i + 1 < argc; ++i) {
        if (std::wcscmp(argv[i], L"-tickrate") == 0) {
          uint32_t v = 0;
          if (parse_hz_w(argv[i + 1], min_hz, max_hz, v)) {
            hz = v;
          }
        }
      }
      LocalFree(argv);
    }

    if (hz < min_hz || hz > max_hz) {
      hz = def_hz;
    }

    hz_f = static_cast<float>(hz);
    hz_d = static_cast<double>(hz);
    dt = 1.0f / hz_f;
    dt_d = 1.0 / hz_d;
  }
};

extern Cfg g_cfg;
