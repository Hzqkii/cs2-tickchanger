#include "ui.hpp"
#include "paths.hpp"
#include <windows.h>
#include <commctrl.h>
#include <cerrno>
#include <cstdlib>
#include <cwchar>
#include <string>

enum CtrlId : int {
  id_cs2_edit = 101,
  id_browse_btn = 102,
  id_hz_combo = 103,
  id_args_edit = 104,
  id_status = 105,
  id_launch_btn = IDOK,
  id_cancel_btn = IDCANCEL,
};

struct UiState {
  LaunchOpts *opts = nullptr;
  HFONT font = nullptr;
  bool owns_font = false;
  int dpi = 96;
  HWND cs2_edit = nullptr;
  HWND hz_combo = nullptr;
  HWND args_edit = nullptr;
  HWND status_lbl = nullptr;
  HWND launch_btn = nullptr;
  bool accepted = false;
};

static int query_dpi() {
  HDC dc = GetDC(nullptr);
  int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
  if (dc) {
    ReleaseDC(nullptr, dc);
  }
  return dpi > 0 ? dpi : 96;
}

static int sx(int px, int dpi) {
  return MulDiv(px, dpi, 96);
}

static HFONT make_ui_font(bool &owns) {
  NONCLIENTMETRICSW ncm{};
  ncm.cbSize = sizeof(ncm);
  if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
    if (HFONT f = CreateFontIndirectW(&ncm.lfMessageFont)) {
      owns = true;
      return f;
    }
  }
  owns = false;
  return static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}

static void set_font(HWND w, HFONT f) {
  SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
}

static void refresh_status(UiState &st) {
  std::error_code ec;
  bool has_cs2 = !st.opts->cs2_dir.empty() && fs::is_regular_file(st.opts->cs2_dir / "cs2.exe", ec);
  bool has_dll = !st.opts->dll_path.empty() && fs::is_regular_file(st.opts->dll_path, ec);
  fs::path off_json =
      has_dll ? (st.opts->dll_path.parent_path() / "offsets.json") : (self_dir() / "offsets.json");
  bool has_off = fs::is_regular_file(off_json, ec);

  std::wstring msg;
  if (!has_cs2) {
    msg = L"Status: cs2.exe not found";
  } else if (!has_dll) {
    msg = L"Status: tickchanger.dll not found";
  } else if (!has_off) {
    msg = L"Status: offsets.json missing next to tickchanger.dll";
  } else {
    msg = L"Status: Ready (tickchanger.dll + offsets.json)";
  }

  SetWindowTextW(st.status_lbl, msg.c_str());
  EnableWindow(st.launch_btn, has_cs2 && has_dll && has_off);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  auto *st = reinterpret_cast<UiState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

  switch (msg) {
  case WM_CREATE: {
    auto *cs = reinterpret_cast<CREATESTRUCTW *>(lp);
    st = static_cast<UiState *>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
    st->font = make_ui_font(st->owns_font);
    const int d = st->dpi;

    auto add_lbl = [&](const wchar_t *txt, int x, int y, int w, int h, int id = 0) {
      HWND c = CreateWindowExW(
          0, L"STATIC", txt, WS_CHILD | WS_VISIBLE, sx(x, d), sx(y, d), sx(w, d), sx(h, d), hwnd,
          reinterpret_cast<HMENU>(static_cast<intptr_t>(id)), cs->hInstance, nullptr);
      set_font(c, st->font);
      return c;
    };

    add_lbl(L"CS2 Directory:", 14, 14, 120, 18);
    st->cs2_edit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", st->opts->cs2_dir.wstring().c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_READONLY, sx(14, d), sx(34, d),
        sx(336, d), sx(23, d), hwnd, reinterpret_cast<HMENU>(id_cs2_edit), cs->hInstance, nullptr);
    set_font(st->cs2_edit, st->font);

    HWND browse = CreateWindowExW(0, L"BUTTON", L"Browse...",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, sx(358, d),
                                  sx(33, d), sx(82, d), sx(25, d), hwnd,
                                  reinterpret_cast<HMENU>(id_browse_btn), cs->hInstance, nullptr);
    set_font(browse, st->font);

    add_lbl(L"Tickrate (Hz):", 14, 70, 100, 18);
    st->hz_combo = CreateWindowExW(
        0, L"COMBOBOX", nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL, sx(14, d), sx(90, d),
        sx(120, d), sx(120, d), hwnd, reinterpret_cast<HMENU>(id_hz_combo), cs->hInstance, nullptr);
    set_font(st->hz_combo, st->font);
    SendMessageW(st->hz_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"64"));
    SendMessageW(st->hz_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"128"));
    SendMessageW(st->hz_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"256"));
    std::wstring hz_str = std::to_wstring(st->opts->hz);
    SetWindowTextW(st->hz_combo, hz_str.c_str());

    add_lbl(L"Launch Options:", 150, 70, 140, 18);
    st->args_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", st->opts->extra_args.c_str(),
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, sx(150, d),
                                    sx(90, d), sx(290, d), sx(23, d), hwnd,
                                    reinterpret_cast<HMENU>(id_args_edit), cs->hInstance, nullptr);
    set_font(st->args_edit, st->font);

    st->status_lbl = add_lbl(L"", 14, 128, 426, 20, id_status);

    st->launch_btn = CreateWindowExW(
        0, L"BUTTON", L"Launch", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, sx(266, d),
        sx(160, d), sx(84, d), sx(26, d), hwnd, reinterpret_cast<HMENU>(id_launch_btn),
        cs->hInstance, nullptr);
    set_font(st->launch_btn, st->font);

    HWND cancel =
        CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                        sx(356, d), sx(160, d), sx(84, d), sx(26, d), hwnd,
                        reinterpret_cast<HMENU>(id_cancel_btn), cs->hInstance, nullptr);
    set_font(cancel, st->font);

    refresh_status(*st);
    return 0;
  }

  case WM_COMMAND: {
    if (!st) {
      break;
    }
    int id = LOWORD(wp);
    int code = HIWORD(wp);
    if (id == id_browse_btn && code == BN_CLICKED) {
      if (auto p = browse_cs2_exe(hwnd); !p.empty()) {
        st->opts->cs2_dir = p;
        SetWindowTextW(st->cs2_edit, p.wstring().c_str());
        refresh_status(*st);
      }
      return 0;
    }
    if (id == id_launch_btn && code == BN_CLICKED) {
      wchar_t hz_buf[32] = {};
      GetWindowTextW(st->hz_combo, hz_buf, 32);
      const wchar_t *p = hz_buf;
      while (*p == L' ' || *p == L'\t') {
        ++p;
      }
      errno = 0;
      wchar_t *end = nullptr;
      unsigned long hz = (*p >= L'0' && *p <= L'9') ? std::wcstoul(p, &end, 10) : 0;
      while (end && (*end == L' ' || *end == L'\t')) {
        ++end;
      }
      if (*p < L'0' || *p > L'9' || errno == ERANGE || !end || *end != L'\0' || hz < 30 ||
          hz > 512) {
        MessageBoxW(hwnd, L"Tickrate must be between 30 and 512 Hz.", L"Tickchanger",
                    MB_OK | MB_ICONWARNING);
        return 0;
      }
      st->opts->hz = static_cast<uint32_t>(hz);
      write_tickrate(st->opts->hz);

      int len = GetWindowTextLengthW(st->args_edit);
      std::wstring args(static_cast<size_t>(len), L'\0');
      if (len > 0) {
        GetWindowTextW(st->args_edit, args.data(), len + 1);
      }
      st->opts->extra_args = std::move(args);

      st->accepted = true;
      DestroyWindow(hwnd);
      return 0;
    }
    if (id == id_cancel_btn && code == BN_CLICKED) {
      DestroyWindow(hwnd);
      return 0;
    }
    break;
  }

  case WM_CLOSE:
    DestroyWindow(hwnd);
    return 0;

  case WM_DESTROY:
    if (st && st->font && st->owns_font) {
      DeleteObject(st->font);
      st->font = nullptr;
    }
    PostQuitMessage(0);
    return 0;

  case WM_NCDESTROY:
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    return 0;
  }

  return DefWindowProcW(hwnd, msg, wp, lp);
}

bool show_launcher_ui(LaunchOpts &opts) {
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);

  HINSTANCE inst = GetModuleHandleW(nullptr);
  const wchar_t *cls = L"TickchangerLauncherWnd";

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = wnd_proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = cls;
  RegisterClassExW(&wc);

  int dpi = query_dpi();
  RECT rc{0, 0, sx(456, dpi), sx(200, dpi)};
  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  AdjustWindowRect(&rc, style, FALSE);
  int w = rc.right - rc.left;
  int h = rc.bottom - rc.top;
  int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
  int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

  UiState st{};
  st.opts = &opts;
  st.dpi = dpi;

  HWND hwnd =
      CreateWindowExW(0, cls, L"CS2 Tickchanger", style, x, y, w, h, nullptr, nullptr, inst, &st);
  if (!hwnd) {
    return false;
  }

  ShowWindow(hwnd, SW_SHOW);
  UpdateWindow(hwnd);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (!IsDialogMessageW(hwnd, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }

  UnregisterClassW(cls, inst);
  return st.accepted;
}
