#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

struct LaunchOpts {
  fs::path cs2_dir;
  fs::path dll_path;
  uint32_t hz = 128;
  std::wstring extra_args;
};

bool show_launcher_ui(LaunchOpts &opts);
