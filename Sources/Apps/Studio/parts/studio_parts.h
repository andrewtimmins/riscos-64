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

/* studio_parts.h: what !Studio gives the parts that are built on it (the
 * terminal, build and throwback panels; git and the diff view; the
 * Designer; the BASIC, Obey and ObjAsm lexers; the API index), in C so
 * that a part may be C or C++ (Doc.Plans.DevTools 10.7).
 *
 * A part is a directory under parts/ with a function
 *     void studio_part_<name>_init(void);
 * which the list in parts/parts.def names; !Studio calls each once, after
 * Wimp_Initialise and before its window opens, and the part registers
 * what it has: panels (panel.h), tab kinds, languages and completion
 * sources (tabkind.h).  A part never includes src/; these three headers
 * are the whole interface.  Everything here is called on the window's
 * thread (the one that calls Wimp_Poll); a part's worker threads
 * (OS_Thread, h.osthread; never pthreads) hand their results over with
 * studio_wake.
 */

#ifndef STUDIO_PARTS_H
#define STUDIO_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The frame's Wimp window (parts nest theirs in it only through the
 * panel and tab-kind interfaces) and the task's handle. */
int32_t studio_frame_window(void);
int32_t studio_task(void);

/* The folder that is open in the sidebar, "" for none; <Studio$Dir>. */
const char *studio_folder(void);
const char *studio_dir(void);

/* Open a file in an editor tab (or bring its tab forward) with the caret
 * at a line and column, both from 1; 0 for "where it was".  Throwback and
 * go to definition use it. */
void studio_open_at(const char *path, int line, int column);

/* The path of the file in the active editor tab ("" for none), and its
 * text as it is now (not as saved): NULL if there is none; valid until
 * the next call or event. */
const char *studio_active_path(void);
const char *studio_active_text(size_t *length);

/* A line in the status bar. */
void studio_status(const char *text);

/* An item of the part's at the left of the status bar (git's branch): its
 * text, "" for none, and the command a click on it runs (NULL for none). */
void studio_status_item(const char *owner, const char *text, const char *command);

/* Marks on a file's lines, shown in its margin and underlined in the
 * text when it is open (kept for when it is opened): errors and warnings
 * (throwback), changed lines (git).  owner names who set them, so that
 * each part clears its own. */
enum { STUDIO_MARK_ERROR = 1, STUDIO_MARK_WARNING, STUDIO_MARK_INFO, STUDIO_MARK_ADDED,
       STUDIO_MARK_CHANGED, STUDIO_MARK_REMOVED,
       /* the Debug panel's: a breakpoint (on, off), the line it stopped
        * at (the arrow, and the line's background) */
       STUDIO_MARK_BREAKPOINT, STUDIO_MARK_BREAKPOINT_OFF, STUDIO_MARK_CURRENT,
       STUDIO_MARK_CURRENT_LINE };
/* A click in the margin beside a line (from 1) of a file: fn returns true
 * if it took it (the Debug panel sets a breakpoint); else it is a
 * bookmark, as before.  NULL for none. */
void studio_margin_click(bool (*fn)(const char *path, int line));
void studio_mark(const char *owner, const char *path, int line, int kind, const char *text);
void studio_marks_clear(const char *owner, const char *path);    /* path NULL: every file */

/* The theme's colours by the names theme files use ("background",
 * "panel", "paneltext", "accent", ...; "token comment" and so on for the
 * token kinds), as &RRGGBB; -1 for a name there is not.  A part's
 * windows are drawn in these, and again after theme_changed. */
long studio_theme_colour(const char *name);
/* The editor's font and size (points), for a part that shows code. */
const char *studio_font(int *size);

/* A command of the part's, listed in the palette under its name and run
 * by its key (a Wimp key code; 0 for none). */
void studio_command_register(const char *id, const char *name, void (*run)(void), int key);

bool studio_command(const char *id);            /* run one by its id */

/* From a worker thread: have the window's thread call fn(data) soon.
 * It calls no malloc (osthread.h); at most 64 wait at once. */
void studio_wake(void (*fn)(void *data), void *data);
/* A bit of the Wimp's poll word for a part's worker: when the worker
 * sets it in *word (atomically), fn is called on the window's thread.
 * 0 if there are none left. */
uint32_t studio_poll_bit(void (*fn)(void), volatile uint32_t **word);

/* A file's state beside its name in the sidebar (git's "M", "A", "U"),
 * in the colour of a STUDIO_MARK_ kind; and what a file shows ("" for
 * nothing), and how many marks of a kind an owner has on a file. */
void studio_file_state(const char *owner, const char *path, const char *letter, int kind);
void studio_file_states_clear(const char *owner);
const char *studio_file_state_of(const char *path);
int studio_marks_on(const char *owner, const char *path, int kind);

/* Told when the folder is opened or changed, a file is opened in a tab
 * or saved, and when !Studio is quitting. */
enum { STUDIO_FOLDER = 1, STUDIO_OPENED, STUDIO_SAVED, STUDIO_QUIT };
void studio_watch(void (*changed)(int what, const char *path));

/* A menu at the pointer (items as wimp.h's Menu: '>' ticks, '-' shades,
 * '|' at the end rules off); chosen is called with the item's number. */
void studio_menu(const char *title, const char *const *items, int count, int x, int y,
		 void (*chosen)(void *data, int item), void *data);

/* Null events for something that is neither a panel nor a tab's own
 * window (the Designer's drags): null is called with the poll block
 * while wants says so. */
void studio_null_register(bool (*wants)(void), void (*null)(int32_t *block));

#ifdef __cplusplus
}
#endif

#endif
