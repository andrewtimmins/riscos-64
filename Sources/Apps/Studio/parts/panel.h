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

/* panel.h: a panel, one of the views that share the area under the
 * editor (terminal, build output, problems from throwback, find in
 * folder, git).  See studio_parts.h for how a part is started.
 *
 * The panel owns one Wimp window, which it makes in create (not open; any
 * furniture but a title bar: a vertical scroll bar is usual) and paints
 * itself.  !Studio opens it nested in the frame at the panel area when
 * its name is chosen in the panel strip, closes it when another is, and
 * hands it every Wimp event whose window owns() says is the panel's.
 */

#ifndef STUDIO_PANEL_H
#define STUDIO_PANEL_H

#include "studio_parts.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct studio_panel {
	const char *name;                               /* in the strip: "Terminal" */
	void *data;                                     /* given back in every call */
	int32_t (*create)(void *data);                  /* the window's handle; 0 if it cannot */
	bool (*owns)(void *data, int32_t window);       /* its window, or one inside it */
	/* A Wimp_Poll event for a window it owns (reason codes 1 to 12 with
	 * the block as Wimp_Poll gave it); true if dealt with.  For
	 * Redraw_Window_Request it must call Wimp_RedrawWindow itself. */
	bool (*event)(void *data, int reason, int32_t *block);
	/* A user message (17, 18) or its return (19) not meant for !Studio
	 * itself; true if it was the panel's. */
	bool (*message)(void *data, int reason, int32_t *block);
	/* Opened or closed by the strip, and its size in OS units when open
	 * or when the frame is resized. */
	void (*shown)(void *data, bool visible, int width, int height);
	/* The theme or the font has changed: paint again in the new one. */
	void (*theme_changed)(void *data);
	/* Called each time round the poll loop when idle() is not NULL and
	 * the panel is open: true to be called again without waiting. */
	bool (*idle)(void *data);
	/* !Studio is about to quit: false to object (a build is running). */
	bool (*may_quit)(void *data);
} studio_panel;

/* The structure must stay where it is (static). */
void studio_panel_register(const studio_panel *panel);
/* Open the panel area with this panel in front (a build has started, an
 * error has arrived), or close the area. */
void studio_panel_show(const studio_panel *panel);
void studio_panel_hide(void);
/* A count beside its name in the strip ("Problems 3"); -1 for none. */
void studio_panel_badge(const studio_panel *panel, int count);

#ifdef __cplusplus
}
#endif

#endif
