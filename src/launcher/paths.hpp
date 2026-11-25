#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

fs::path self_dir();
fs::path normalize_cs2_dir(const fs::path &in);
fs::path find_cs2_auto();
fs::path browse_cs2_exe(void *owner_hwnd = nullptr);
fs::path find_mod_dll();
uint32_t read_tickrate();
void write_tickrate(uint32_t hz);
