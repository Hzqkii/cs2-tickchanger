#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

int launch_and_inject(const fs::path &cs2_dir, const fs::path &dll_path, uint32_t hz,
                      const std::wstring &extra_args, bool dedicated);
