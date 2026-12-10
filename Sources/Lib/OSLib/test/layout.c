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

/* layout.c: the blocks the system reads or writes keep the sizes they have
 * on 32-bit RISC OS, which OSLib's headers made on 64 bits (Doc.SDK 16.6,
 * rule 2): an address in a block is a 32-bit word.  A failure is a
 * compile-time error. */

#include <stddef.h>

#include "oslib/os.h"
#include "oslib/osspriteop.h"
#include "oslib/wimp.h"
#include "oslib/font.h"
#include "oslib/draw.h"
#include "oslib/toolbox.h"
#include "oslib/window.h"

#define SIZE(t, n) _Static_assert(sizeof(t) == (n), #t " has the 32-bit size " #n)
#define OFFSET(t, f, n) _Static_assert(offsetof(t, f) == (n), #t "." #f " is at " #n)

SIZE(os_error, 256);
SIZE(os_coord, 8);
SIZE(os_box, 16);
SIZE(os_ptr32, 4);
SIZE(wimp_w, 4);
SIZE(wimp_i, 4);
SIZE(wimp_t, 4);
SIZE(wimp_icon, 32);
SIZE(wimp_menu_entry, 24);
SIZE(wimp_menu, 52);                /* the header, 28, and one entry */
SIZE(wimp_window, 120);             /* the definition, 88, and one icon */
SIZE(wimp_pointer, 20);
SIZE(wimp_draw, 44);
SIZE(wimp_open, 32);
SIZE(wimp_caret, 24);
SIZE(wimp_block, 256);
SIZE(wimp_message, 256);
SIZE(osspriteop_area, 16);
SIZE(osspriteop_header, 44);        /* the file format's */
OFFSET(wimp_window, icon_count, 84);
OFFSET(wimp_window, icons, 88);
OFFSET(wimp_icon, data, 20);
OFFSET(osspriteop_header, mode, 40);
OFFSET(wimp_menu_entry, sub_menu, 4);

int main(void)
{
  return 0;
}
