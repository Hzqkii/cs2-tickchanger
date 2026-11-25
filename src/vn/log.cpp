#include "log.hpp"
#include "cfg.hpp"
#include <cstdio>
#include <fstream>
#include <mutex>
#include <windows.h>

static std::ofstream g_file;
static std::mutex g_mtx;

void log_init() {
  std::lock_guard<std::mutex> lk(g_mtx);
  const auto dir = dll_dir();
  g_file.open(dir.empty() ? std::filesystem::path(L"cs2-tickchanger.log")
                          : (dir / L"cs2-tickchanger.log"),
              std::ios::out | std::ios::trunc);
  if (!g_file.is_open() && !dir.empty()) {
    g_file.open(L"cs2-tickchanger.log", std::ios::out | std::ios::trunc);
  }
  if (g_file.is_open()) {
    g_file << "----- tickchanger -----\n";
    g_file.flush();
  }
}

void log_msg(const std::string &msg) {
  std::lock_guard<std::mutex> lk(g_mtx);

  SYSTEMTIME st;
  GetLocalTime(&st);

  char ts[32];
  std::snprintf(ts, sizeof(ts), "[%02u:%02u:%02u] ", st.wHour, st.wMinute, st.wSecond);
  std::string line = std::string(ts) + msg + "\n";

  OutputDebugStringA(line.c_str());

  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (out && out != INVALID_HANDLE_VALUE) {
    DWORD mode = 0;
    DWORD written = 0;
    if (GetConsoleMode(out, &mode)) {
      WriteConsoleA(out, line.c_str(), static_cast<DWORD>(line.size()), &written, nullptr);
    } else {
      WriteFile(out, line.c_str(), static_cast<DWORD>(line.size()), &written, nullptr);
    }
  }

  if (g_file.is_open()) {
    g_file << line;
    g_file.flush();
  }
}
