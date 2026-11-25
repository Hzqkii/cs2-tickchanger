#include <windows.h>

DWORD WINAPI run_main(LPVOID);

HMODULE g_dll = nullptr;

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_dll = mod;
    DisableThreadLibraryCalls(mod);
    HANDLE t = CreateThread(nullptr, 0, run_main, nullptr, 0, nullptr);
    if (!t) {
      return FALSE;
    }
    CloseHandle(t);
  }
  return TRUE;
}
