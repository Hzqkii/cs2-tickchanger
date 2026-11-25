#include "inject.hpp"
#include "paths.hpp"
#include "ui.hpp"
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <string>

static std::wstring quote_arg(const std::wstring &arg) {
  if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
    return arg;
  }
  std::wstring out = L"\"";
  size_t bs = 0;
  for (wchar_t ch : arg) {
    if (ch == L'\\') {
      ++bs;
    } else if (ch == L'"') {
      out.append(bs * 2 + 1, L'\\');
      out.push_back(L'"');
      bs = 0;
    } else {
      out.append(bs, L'\\');
      out.push_back(ch);
      bs = 0;
    }
  }
  out.append(bs * 2, L'\\');
  out.push_back(L'"');
  return out;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

  bool gui = true;
  bool dedicated = false;
  std::wstring extra;

  for (int i = 1; i < argc; ++i) {
    std::wstring a = argv[i] ? argv[i] : L"";
    if (a == L"-nogui") {
      gui = false;
      continue;
    }
    if (a == L"-dedicated") {
      gui = false;
      dedicated = true;
    }
    if (!extra.empty()) {
      extra += L" ";
    }
    extra += quote_arg(a);
  }
  if (argv) {
    LocalFree(argv);
  }

  if (dedicated && AttachConsole(ATTACH_PARENT_PROCESS)) {
    FILE *fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stderr);
  }

  LaunchOpts opts{};
  opts.cs2_dir = find_cs2_auto();
  opts.dll_path = find_mod_dll();
  opts.hz = read_tickrate();
  opts.extra_args = extra;

  if (gui) {
    if (!show_launcher_ui(opts)) {
      return 0;
    }
  } else if (opts.cs2_dir.empty() || opts.dll_path.empty()) {
    if (dedicated) {
      std::fprintf(stderr, "missing cs2.exe or tickchanger.dll\n");
    } else {
      MessageBoxW(nullptr, L"Missing cs2.exe or tickchanger.dll.", L"Tickchanger",
                  MB_OK | MB_ICONERROR);
    }
    return 1;
  }

  return launch_and_inject(opts.cs2_dir, opts.dll_path, opts.hz, opts.extra_args, dedicated);
}
