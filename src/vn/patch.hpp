#pragma once
#include <cstdint>

bool patch_engine();
bool patch_server();
bool patch_client();
bool install_interp_hook(uintptr_t addr);
