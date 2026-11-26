/* Copyright 2026 RISC OS Developments Ltd. Licensed under the Apache License, Version 2.0.
 * A Windows ARM64 test program for WindowsSubsystem (Doc.Plans.WindowsSubsystem). */
#include <windows.h>
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  if (m == WM_PAINT) {
    PAINTSTRUCT ps; RECT r; HDC dc = BeginPaint(h, &ps);
    GetClientRect(h, &r);
    FillRect(dc, &r, (HBRUSH)(COLOR_WINDOW + 1));
    DrawTextW(dc, L"Hello from Windows ARM64 on RiscOS-64", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    EndPaint(h, &ps);
    return 0;
  }
  if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
  return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE i, HINSTANCE p, LPWSTR c, int show)
{
  WNDCLASSW wc = {0}; MSG msg;
  wc.lpfnWndProc = proc; wc.hInstance = i; wc.lpszClassName = L"WinHello";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);
  HWND h = CreateWindowW(L"WinHello", L"WinHello", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 480, 200, NULL, NULL, i, NULL);
  ShowWindow(h, show);
  while (GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
  return 0;
}
