/* Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* sdlgltest: SDL2's renderers and GL contexts on the WaylandServer, to
 * check SDL's OpenGL/OpenGL ES support through Mesa (recipes/sdl2,
 * release 3).
 *
 *   sdlgltest [-renderer NAME] [-context] [-seconds N]
 *
 *   -renderer NAME  SDL_HINT_RENDER_DRIVER (opengles2, opengl, software);
 *                   default SDL's own choice
 *   -context        no renderer: an OpenGL ES 2 context of SDL's
 *                   (SDL_GL_CreateContext), cleared in changing colours
 *   -seconds N      stop after N seconds (default 20)
 *
 * The renderer test draws 200 moving 32 by 32 textured squares on a
 * 640 by 400 window each frame; both print the renderer or GL strings
 * and the frame rate every 5 seconds.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

#define W 640
#define H 400
#define N 200

typedef const unsigned char *(*getstring_fn)(unsigned int);
typedef void (*clearcolor_fn)(float, float, float, float);
typedef void (*clear_fn)(unsigned int);

int main(int argc, char **argv)
{
  const char *renderer = NULL;
  int context = 0;
  double seconds = 20;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-renderer") == 0 && i + 1 < argc) renderer = argv[++i];
    else if (strcmp(argv[i], "-context") == 0) context = 1;
    else if (strcmp(argv[i], "-seconds") == 0 && i + 1 < argc) seconds = atof(argv[++i]);
    else { fprintf(stderr, "usage: sdlgltest [-renderer NAME] [-context] [-seconds N]\n"); return 2; }
  }
  if (renderer) SDL_SetHint(SDL_HINT_RENDER_DRIVER, renderer);
  if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
  printf("video driver %s\n", SDL_GetCurrentVideoDriver());
  SDL_Window *win;
  SDL_Renderer *r = NULL;
  SDL_Texture *tex = NULL;
  SDL_GLContext gl = NULL;
  clearcolor_fn clearcolor = NULL;
  clear_fn clear = NULL;
  if (context) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    win = SDL_CreateWindow("SDL GL context", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H,
                           SDL_WINDOW_OPENGL);
    if (!win) { printf("SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    gl = SDL_GL_CreateContext(win);
    if (!gl) { printf("SDL_GL_CreateContext: %s\n", SDL_GetError()); return 1; }
    getstring_fn getstring = (getstring_fn)SDL_GL_GetProcAddress("glGetString");
    clearcolor = (clearcolor_fn)SDL_GL_GetProcAddress("glClearColor");
    clear = (clear_fn)SDL_GL_GetProcAddress("glClear");
    if (!getstring || !clearcolor || !clear) { printf("SDL_GL_GetProcAddress failed\n"); return 1; }
    printf("GL_RENDERER %s\nGL_VERSION %s\n", getstring(0x1F01), getstring(0x1F02));
    SDL_GL_SetSwapInterval(0);
  } else {
    win = SDL_CreateWindow("SDL renderer", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H, 0);
    if (!win) { printf("SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    r = SDL_CreateRenderer(win, -1, 0);
    if (!r) { printf("SDL_CreateRenderer: %s\n", SDL_GetError()); return 1; }
    SDL_RendererInfo info;
    SDL_GetRendererInfo(r, &info);
    printf("renderer %s (flags 0x%x)\n", info.name, info.flags);
    Uint32 pix[32 * 32];
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        pix[y * 32 + x] = ((x / 8 + y / 8) & 1) ? 0xFFFFC000u : 0xFF2040FFu;
    tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 32, 32);
    SDL_UpdateTexture(tex, NULL, pix, 32 * 4);
  }
  fflush(stdout);
  Uint64 f = SDL_GetPerformanceFrequency(), start = SDL_GetPerformanceCounter(), t0 = start;
  int frames = 0, running = 1;
  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
      if (e.type == SDL_QUIT) running = 0;
    Uint64 now = SDL_GetPerformanceCounter();
    double t = (double)(now - start) / f;
    if (t >= seconds) break;
    if (context) {
      clearcolor(0.5f + 0.5f * (float)sin(t), 0.5f + 0.5f * (float)sin(t + 2), 0.5f + 0.5f * (float)sin(t + 4), 1);
      clear(0x4000);
      SDL_GL_SwapWindow(win);
    } else {
      SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
      SDL_RenderClear(r);
      for (int i = 0; i < N; i++) {
        SDL_Rect d = { (int)(W / 2 - 16 + (W / 2 - 20) * sin(t * 0.7 + i * 0.37)),
                       (int)(H / 2 - 16 + (H / 2 - 20) * sin(t * 1.1 + i * 0.53)), 32, 32 };
        SDL_RenderCopy(r, tex, NULL, &d);
      }
      SDL_RenderPresent(r);
    }
    frames++;
    if ((double)(now - t0) / f >= 5.0) {
      printf("%d frames in %.1f seconds = %.1f FPS\n", frames, (double)(now - t0) / f, frames * (double)f / (now - t0));
      fflush(stdout);
      t0 = now; frames = 0;
    }
  }
  if (gl) SDL_GL_DeleteContext(gl);
  if (r) SDL_DestroyRenderer(r);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
