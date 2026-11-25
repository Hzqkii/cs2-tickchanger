#include "inject.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <chrono>
#include <cstdio>
#include <thread>

enum class WaitRes { loaded, timeout, exited };

static bool mod_loaded(DWORD pid, const wchar_t *mod) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
  if (snap == INVALID_HANDLE_VALUE) {
    return false;
  }
  MODULEENTRY32W me{};
  me.dwSize = sizeof(me);
  bool found = false;
  if (Module32FirstW(snap, &me)) {
    do {
      if (_wcsicmp(me.szModule, mod) == 0) {
        found = true;
        break;
      }
    } while (Module32NextW(snap, &me));
  }
  CloseHandle(snap);
  return found;
}

static WaitRes wait_mod(DWORD pid, HANDLE proc, const wchar_t *mod, std::chrono::seconds timeout) {
  using namespace std::chrono;
  auto end = steady_clock::now() + timeout;
  while (steady_clock::now() < end) {
    if (proc && WaitForSingleObject(proc, 0) == WAIT_OBJECT_0) {
      return WaitRes::exited;
    }
    if (mod_loaded(pid, mod)) {
      return WaitRes::loaded;
    }
    std::this_thread::sleep_for(100ms);
  }
  return WaitRes::timeout;
}

static bool inject_dll(DWORD pid, HANDLE proc, const fs::path &dll_path) {
  const std::wstring path = dll_path.wstring();
  size_t bytes = (path.size() + 1) * sizeof(wchar_t);
  void *remote = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!remote) {
    return false;
  }

  SIZE_T written = 0;
  if (!WriteProcessMemory(proc, remote, path.c_str(), bytes, &written) || written != bytes) {
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    return false;
  }

  HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
  auto load_lib = k32 ? reinterpret_cast<LPTHREAD_START_ROUTINE>(
                            reinterpret_cast<void *>(GetProcAddress(k32, "LoadLibraryW")))
                      : nullptr;
  if (!load_lib) {
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    return false;
  }

  HANDLE th = CreateRemoteThread(proc, nullptr, 0, load_lib, remote, 0, nullptr);
  if (!th) {
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    return false;
  }

  DWORD wait_rc = WaitForSingleObject(th, 10000);
  if (wait_rc == WAIT_OBJECT_0) {
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
  }
  CloseHandle(th);
  return wait_rc == WAIT_OBJECT_0 && mod_loaded(pid, dll_path.filename().wstring().c_str());
}

int launch_and_inject(const fs::path &cs2_dir, const fs::path &dll_path, uint32_t hz,
                      const std::wstring &extra_args, bool dedicated) {
  fs::path exe = cs2_dir / "cs2.exe";
  std::wstring cmd = L"\"" + exe.wstring() + L"\" -insecure -tickrate " + std::to_wstring(hz);
  if (!extra_args.empty()) {
    cmd += L" ";
    cmd += extra_args;
  }

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_SHOW;
  BOOL inherit = FALSE;
  if (dedicated) {
    HANDLE h_in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE h_err = GetStdHandle(STD_ERROR_HANDLE);
    auto valid_h = [](HANDLE h) { return h != nullptr && h != INVALID_HANDLE_VALUE; };
    if (valid_h(h_in) || valid_h(h_out) || valid_h(h_err)) {
      si.dwFlags |= STARTF_USESTDHANDLES;
      si.hStdInput = h_in;
      si.hStdOutput = h_out;
      si.hStdError = h_err;
      inherit = TRUE;
    }
  }

  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, inherit, 0, nullptr,
                      cs2_dir.wstring().c_str(), &si, &pi)) {
    if (dedicated) {
      std::fprintf(stderr, "failed to start cs2.exe (err %lu)\n", GetLastError());
    } else {
      MessageBoxW(nullptr, L"Failed to start cs2.exe.", L"Tickchanger", MB_OK | MB_ICONERROR);
    }
    return 1;
  }

  DWORD pid = pi.dwProcessId;
  CloseHandle(pi.hThread);

  if (dedicated) {
    WaitRes r = wait_mod(pid, pi.hProcess, L"engine2.dll", std::chrono::seconds(45));
    if (r != WaitRes::loaded) {
      std::fprintf(stderr, "%s\n",
                   r == WaitRes::exited ? "cs2.exe exited before engine2.dll loaded"
                                        : "timed out waiting for engine2.dll");
      CloseHandle(pi.hProcess);
      return 1;
    }
    Sleep(1500);
  } else {
    while (true) {
      WaitRes r = wait_mod(pid, pi.hProcess, L"panorama.dll", std::chrono::seconds(30));
      if (r == WaitRes::loaded) {
        break;
      }
      if (r == WaitRes::exited) {
        CloseHandle(pi.hProcess);
        return 1;
      }
      int ans = MessageBoxW(nullptr, L"panorama.dll has not loaded yet. Keep waiting?",
                            L"Tickchanger", MB_YESNO | MB_ICONQUESTION);
      if (ans != IDYES) {
        CloseHandle(pi.hProcess);
        return 1;
      }
    }
    Sleep(3000);
  }

  bool ok = inject_dll(pid, pi.hProcess, dll_path);
  if (!ok) {
    if (dedicated) {
      std::fprintf(stderr, "failed to inject tickchanger.dll\n");
    } else {
      MessageBoxW(nullptr, L"Failed to inject tickchanger.dll into cs2.exe.", L"Tickchanger",
                  MB_OK | MB_ICONERROR);
    }
    CloseHandle(pi.hProcess);
    return 1;
  }

  if (dedicated) {
    DWORD wait_rc = WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    bool got_code = (wait_rc == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &exit_code));
    CloseHandle(pi.hProcess);
    return got_code ? static_cast<int>(exit_code) : 1;
  }
  CloseHandle(pi.hProcess);
  return 0;
}
