/* Copyright 2026 RISC OS Developments Ltd. Licensed under the Apache License, Version 2.0.
 * wingpu.exe: which GPU a Windows program draws on here (Doc.Plans.
 * WindowsSubsystem 4.1).  "wingpu gl" makes a WGL context in a window and
 * prints GL_VENDOR, GL_RENDERER and GL_VERSION; "wingpu d3d9" makes a
 * Direct3D 9 device (wined3d, on that GL) and prints the adapter's
 * description and the device's creation result.  Each then clears its
 * window to a changing colour for SECONDS (default 8, the second
 * argument), counting frames, so a screenshot shows it drew, and prints
 * the frames per second.  Exit 0 only if everything asked for worked. */
#include <windows.h>
#include <d3d9.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
  return DefWindowProcW(h, m, w, l);
}

static HWND make_window(HINSTANCE i, const wchar_t *title)
{
  WNDCLASSW wc;
  memset(&wc, 0, sizeof wc);
  wc.style = CS_OWNDC; wc.lpfnWndProc = proc; wc.hInstance = i; wc.lpszClassName = L"WinGPU";
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);
  HWND h = CreateWindowW(L"WinGPU", title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                         400, 300, NULL, NULL, i, NULL);
  ShowWindow(h, SW_SHOW);
  UpdateWindow(h);
  return h;
}

static int pump(void)
{
  MSG msg;
  while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT) return 0;
    TranslateMessage(&msg); DispatchMessageW(&msg);
  }
  return 1;
}

static int run_gl(HINSTANCE i, int secs)
{
  HWND h = make_window(i, L"WinGPU OpenGL");
  HDC dc = GetDC(h);
  PIXELFORMATDESCRIPTOR pfd;
  memset(&pfd, 0, sizeof pfd);
  pfd.nSize = sizeof pfd; pfd.nVersion = 1;
  pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 24;
  int pf = ChoosePixelFormat(dc, &pfd);
  if (!pf || !SetPixelFormat(dc, pf, &pfd)) { printf("gl: no pixel format (%lu)\n", GetLastError()); return 1; }
  HGLRC rc = wglCreateContext(dc);
  if (!rc || !wglMakeCurrent(dc, rc)) { printf("gl: no context (%lu)\n", GetLastError()); return 1; }
  printf("gl: vendor %s\ngl: renderer %s\ngl: version %s\n", (const char *)glGetString(GL_VENDOR),
         (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
  fflush(stdout);
  DWORD t0 = GetTickCount(); unsigned frames = 0;
  while (pump() && GetTickCount() - t0 < (DWORD)secs * 1000) {
    float t = (GetTickCount() - t0) / 1000.0f;
    glClearColor(0.5f + 0.5f * (t - (int)t), 0.2f, 0.6f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    SwapBuffers(dc);
    frames++;
  }
  printf("gl: %u frames in %d s\n", frames, secs);
  wglMakeCurrent(NULL, NULL); wglDeleteContext(rc);
  return 0;
}

static int run_d3d9(HINSTANCE i, int secs)
{
  HWND h = make_window(i, L"WinGPU Direct3D 9");
  IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
  if (!d3d) { printf("d3d9: Direct3DCreate9 failed\n"); return 1; }
  D3DADAPTER_IDENTIFIER9 id;
  if (SUCCEEDED(IDirect3D9_GetAdapterIdentifier(d3d, D3DADAPTER_DEFAULT, 0, &id)))
    printf("d3d9: adapter %s (driver %s, vendor %04lx device %04lx)\n", id.Description, id.Driver,
           id.VendorId, id.DeviceId);
  D3DPRESENT_PARAMETERS pp;
  memset(&pp, 0, sizeof pp);
  pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = h;
  pp.BackBufferFormat = D3DFMT_UNKNOWN; pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
  IDirect3DDevice9 *dev = NULL;
  HRESULT hr = IDirect3D9_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, h,
                                       D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
  printf("d3d9: CreateDevice %s (%08lx)\n", SUCCEEDED(hr) ? "ok" : "failed", (unsigned long)hr);
  fflush(stdout);
  if (FAILED(hr)) return 1;
  DWORD t0 = GetTickCount(); unsigned frames = 0;
  while (pump() && GetTickCount() - t0 < (DWORD)secs * 1000) {
    DWORD ms = GetTickCount() - t0;
    IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(40, (ms / 4) & 255, 200), 1.0f, 0);
    IDirect3DDevice9_BeginScene(dev); IDirect3DDevice9_EndScene(dev);
    IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL);
    frames++;
  }
  printf("d3d9: %u frames in %d s\n", frames, secs);
  IDirect3DDevice9_Release(dev); IDirect3D9_Release(d3d);
  return 0;
}

int main(int argc, char **argv)
{
  HINSTANCE i = GetModuleHandleW(NULL);
  const char *what = argc > 1 ? argv[1] : "gl";
  int secs = argc > 2 ? atoi(argv[2]) : 8;
  if (secs <= 0) secs = 8;
  if (!strcmp(what, "d3d9")) return run_d3d9(i, secs);
  return run_gl(i, secs);
}
