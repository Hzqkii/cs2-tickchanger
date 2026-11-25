#include "paths.hpp"
#include <windows.h>
#include <commdlg.h>
#include <fstream>
#include <vector>

fs::path self_dir() {
  std::wstring buf(MAX_PATH, L'\0');
  while (true) {
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0) {
      return {};
    }
    if (n < buf.size()) {
      buf.resize(n);
      return fs::path(buf).parent_path();
    }
    if (buf.size() >= 32768) {
      return {};
    }
    buf.resize(buf.size() * 2);
  }
}

fs::path normalize_cs2_dir(const fs::path &in) {
  if (in.empty()) {
    return {};
  }
  std::error_code ec;
  fs::path p = in;
  if (fs::is_regular_file(p, ec) && _wcsicmp(p.filename().c_str(), L"cs2.exe") == 0) {
    p = p.parent_path();
  }
  if (fs::is_regular_file(p / "cs2.exe", ec)) {
    return p;
  }
  if (fs::is_regular_file(p / "game" / "bin" / "win64" / "cs2.exe", ec)) {
    return p / "game" / "bin" / "win64";
  }
  if (fs::is_regular_file(p / "bin" / "win64" / "cs2.exe", ec)) {
    return p / "bin" / "win64";
  }
  return {};
}

static fs::path steam_dir() {
  HKEY key = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Valve\\Steam", 0, KEY_READ, &key) !=
      ERROR_SUCCESS) {
    return {};
  }
  wchar_t buf[MAX_PATH] = {};
  DWORD sz = sizeof(buf) - sizeof(wchar_t);
  LONG rc =
      RegQueryValueExW(key, L"SteamPath", nullptr, nullptr, reinterpret_cast<LPBYTE>(buf), &sz);
  RegCloseKey(key);
  if (rc != ERROR_SUCCESS) {
    return {};
  }
  buf[sz / sizeof(wchar_t)] = L'\0';
  return fs::path(buf);
}

static std::vector<fs::path> steam_libs(const fs::path &root) {
  std::vector<fs::path> libs;
  if (root.empty()) {
    return libs;
  }
  libs.push_back(root);

  std::ifstream f(root / "steamapps" / "libraryfolders.vdf");
  if (!f.is_open()) {
    return libs;
  }

  std::string line;
  while (std::getline(f, line)) {
    size_t k = line.find("\"path\"");
    if (k == std::string::npos) {
      continue;
    }
    size_t q1 = line.find('"', k + 6);
    if (q1 == std::string::npos) {
      continue;
    }
    size_t q2 = line.find('"', q1 + 1);
    if (q2 == std::string::npos) {
      continue;
    }

    std::string clean;
    clean.reserve(q2 - q1 - 1);
    for (size_t i = q1 + 1; i < q2; ++i) {
      if (line[i] == '\\' && i + 1 < q2 && (line[i + 1] == '\\' || line[i + 1] == '"')) {
        ++i;
      }
      clean.push_back(line[i]);
    }
    std::error_code ec;
    fs::path p(std::u8string(reinterpret_cast<const char8_t *>(clean.data()), clean.size()));
    if (fs::is_directory(p, ec)) {
      libs.push_back(p);
    }
  }
  return libs;
}

fs::path find_cs2_auto() {
  if (auto p = normalize_cs2_dir(self_dir()); !p.empty()) {
    return p;
  }
  if (auto p = normalize_cs2_dir(fs::current_path()); !p.empty()) {
    return p;
  }

  const fs::path rel = fs::path("steamapps") / "common" / "Counter-Strike Global Offensive" /
                       "game" / "bin" / "win64";
  for (const auto &lib : steam_libs(steam_dir())) {
    std::error_code ec;
    fs::path p = lib / rel;
    if (fs::is_regular_file(p / "cs2.exe", ec)) {
      return p;
    }
  }
  return {};
}

fs::path browse_cs2_exe(void *owner_hwnd) {
  wchar_t file[MAX_PATH] = {};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = static_cast<HWND>(owner_hwnd);
  ofn.lpstrFilter = L"CS2 Executable (cs2.exe)\0cs2.exe\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.lpstrTitle = L"Select cs2.exe";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&ofn)) {
    return normalize_cs2_dir(fs::path(file));
  }
  return {};
}

fs::path find_mod_dll() {
  fs::path dir = self_dir();
  const fs::path candidates[] = {
      dir / "tickchanger.dll",
      dir / "build" / "bin" / "tickchanger.dll",
      dir.parent_path() / "build" / "bin" / "tickchanger.dll",
  };
  std::error_code ec;
  for (const auto &c : candidates) {
    if (fs::is_regular_file(c, ec) && !ec) {
      return c;
    }
  }
  return {};
}

uint32_t read_tickrate() {
  std::ifstream f(self_dir() / "tickrate.txt");
  uint32_t v = 128;
  if ((f >> v) && v >= 30 && v <= 512) {
    return v;
  }
  return 128;
}

void write_tickrate(uint32_t hz) {
  if (hz < 30 || hz > 512) {
    hz = 128;
  }
  std::ofstream f(self_dir() / "tickrate.txt", std::ios::trunc);
  if (f.is_open()) {
    f << hz;
  }
}
