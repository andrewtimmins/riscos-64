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

/* keys: an RDP client's scan codes (PC/AT set 1) as a seat's keys. */

#ifndef keys_h
#define keys_h

#include <stdbool.h>

/* One key going down or up: *low its low-level key number (-1 none), and
 * the bytes for the seat's keyboard buffer (0, 1 or 2: a zero then a code
 * for the keys the Window Manager reads as &1xx), which are returned. */
int keys_scancode(unsigned code, bool extended, bool down, int *low, int bytes[2]);

/* The client's Caps Lock as it is now (a Synchronize event). */
void keys_sync(bool caps);

#endif
