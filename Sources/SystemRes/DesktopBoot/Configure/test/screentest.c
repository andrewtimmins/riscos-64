/*
 * Copyright 2026 RISC OS Developments Ltd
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
/* screentest.c: c.screenfiles against what 5.30 ScrnSetup writes, and the
 * 21/11/2026 fault (an empty Monitor file, the screen saver lost). */

#include <stdio.h>
#include <string.h>

#include "screenfiles.h"

static int failed;

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static void same(const char *got, const char *want, int line)
{
  if (strcmp(got, want) != 0) {
    printf("FAIL line %d:\n got: [%s]\nwant: [%s]\n", line, got, want);
    failed++;
  }
}
#define SAME(g, w) same(g, w, __LINE__)

int main(void)
{
  char     out[512];
  uint32_t x, y, l2, rate;
  size_t   n;

  /* The fault: Auto (no monitor file) at 1920 x 1080, 16 million colours,
   * 60 Hz: the file must hold the WimpMode line, not be empty. */
  n = screen_monitor_text(out, sizeof out, NULL, 1920, 1080, 5, 60);
  CHECK(n > 0);
  SAME(out, "WimpMode X1920 Y1080 C16M F60\n");
  n = screen_monitor_text(out, sizeof out, "", 1920, 1080, 5, 0);
  SAME(out, "WimpMode X1920 Y1080 C16M\n");
  /* Rate unknown (-1, a mode number's): no F. */
  screen_monitor_text(out, sizeof out, NULL, 640, 480, 3, 0xFFFFFFFFu);
  SAME(out, "WimpMode X640 Y480 C256\n");
  /* A monitor file: set_monitor_choices' two lines. */
  screen_monitor_text(out, sizeof out, "BootResources:Configure.Monitors.Acorn.AKF60", 1280,
                      1024, 4, 75);
  SAME(out, "LoadModeFile BootResources:Configure.Monitors.Acorn.AKF60\n"
            "WimpMode X1280 Y1024 C64K F75\n");
  /* A mode not known: nothing to write (CantSaveMode), never an empty file. */
  CHECK(screen_monitor_text(out, sizeof out, NULL, 0, 1080, 5, 60) == 0 && out[0] == 0);
  CHECK(screen_monitor_text(out, sizeof out, NULL, 1920, 0, 5, 60) == 0);
  CHECK(screen_monitor_text(out, sizeof out, NULL, 1920, 1080, 6, 60) == 0);
  CHECK(screen_monitor_text(out, 10, NULL, 1920, 1080, 5, 60) == 0 && out[0] == 0);

  /* Reading it back: the file Andy's card had, and every colour word. */
  CHECK(screen_parse_wimpmode("WimpMode X1920 Y1080 C16M\n", &x, &y, &l2, &rate));
  CHECK(x == 1920 && y == 1080 && l2 == 5 && rate == 0);
  CHECK(screen_parse_wimpmode("  WimpMode X800 Y600 C256 F60\r\n", &x, &y, &l2, &rate));
  CHECK(x == 800 && y == 600 && l2 == 3 && rate == 60);
  CHECK(screen_parse_wimpmode("WimpMode X1024 Y768 C32K", &x, &y, &l2, &rate) && l2 == 4);
  CHECK(screen_parse_wimpmode("WimpMode X1024 Y768 G16", &x, &y, &l2, &rate) && l2 == 2);
  CHECK(!screen_parse_wimpmode("WimpMode 28\n", &x, &y, &l2, &rate));
  CHECK(!screen_parse_wimpmode("| WimpMode best from monitor\n", &x, &y, &l2, &rate));
  CHECK(!screen_parse_wimpmode("LoadModeFile X\n", &x, &y, &l2, &rate));
  CHECK(!screen_parse_wimpmode("WimpMode X1920 Y1080 C17\n", &x, &y, &l2, &rate));
  /* What is written reads back as the same mode. */
  screen_monitor_text(out, sizeof out, NULL, 1600, 900, 4, 50);
  CHECK(screen_parse_wimpmode(out, &x, &y, &l2, &rate));
  CHECK(x == 1600 && y == 900 && l2 == 4 && rate == 50);

  /* The choices file: Andy's before the fault, kept through a Set that
   * keeps the saver. */
  n = screen_choices_text(out, sizeof out,
                          "Set ScrSaver$Dir BootResources:Configure.ScrSavers.!AcornLogo\n"
                          "SetEval ScrSaver$MinMem 880\n",
                          "BootResources:Configure.ScrSavers.!AcornLogo", 880, false);
  CHECK(n > 0);
  SAME(out, "Set ScrSaver$Dir BootResources:Configure.ScrSavers.!AcornLogo\n"
            "SetEval ScrSaver$MinMem 880\n");
  /* 5.30: unblank on writes is written only with DPMS. */
  screen_choices_text(out, sizeof out, NULL, "BootResources:Configure.ScrSavers.!Rain", 0, true);
  SAME(out, "Set ScrSaver$Dir BootResources:Configure.ScrSavers.!Rain\n");
  /* DPMS, other lines kept, the old saver lines (any case) dropped. */
  screen_choices_text(out, sizeof out,
                      "set scrsaver$dir X\nBlanktime 30\n| a comment\nSetEval ScrSaver$MinMem 1\n"
                      "Echo kept",
                      NULL, 0, true);
  SAME(out, "Unset ScrSaver$Dir\nBlanktime -W\n| a comment\nEcho kept\n");
  screen_choices_text(out, sizeof out, "", "", 0, false);
  SAME(out, "Unset ScrSaver$Dir\n");
  CHECK(screen_choices_text(out, 8, NULL, "A.B.!Saver", 10, false) == 0 && out[0] == 0);

  /* get_wimpslot_min. */
  CHECK(screen_wimpslot_min("WimpSlot -min 880K -max 880K\n") == 880);
  CHECK(screen_wimpslot_min("  wimpslot -min 64k\n") == 64);
  CHECK(screen_wimpslot_min("WimpSlot -next 32K\n") == 0);
  CHECK(screen_wimpslot_min("Run <Obey$Dir>.!RunImage\n") == 0);

  /* Choices:Boot.PreDesk.Brightness, and reading it back. */
  screen_brightness_text(out, sizeof out, 60);
  SAME(out, "| The screen's brightness at the start (Configure, Screen; Portable), written by "
            "!ScrnSetup\nX Brightness 60\n");
  CHECK(screen_parse_brightness(out) == 60);
  screen_brightness_text(out, sizeof out, 2);
  CHECK(screen_parse_brightness(out) == 5);
  screen_brightness_text(out, sizeof out, 250);
  CHECK(screen_parse_brightness(out) == 100);
  CHECK(screen_brightness_text(out, 16, 60) == 0 && out[0] == 0);
  CHECK(screen_parse_brightness("brightness 40\n  X Brightness 70") == 70);
  CHECK(screen_parse_brightness("X Brightnessy 40\nBrightness\nX Brightness 3\n") == -1);
  CHECK(screen_parse_brightness("") == -1);
  CHECK(screen_parse_brightness(NULL) == -1);

  if (failed != 0) {
    printf("screentest: %d failed\n", failed);
    return 1;
  }
  printf("screentest: the Monitor file and the screen choices as 5.30 ScrnSetup writes them, "
         "and the brightness file\n");
  return 0;
}
