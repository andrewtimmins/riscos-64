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

/* tabkind.h: a kind of tab that is not a text editor (the Designer's
 * design tab for a Templates file, the diff view of two files), and the
 * other things a part adds to the editor itself: a language whose lexer
 * is not Lexilla's (BBC BASIC, Obey, ObjAsm) and a source of completions
 * (the API index: level 2; Ctags: level 3).  See studio_parts.h.
 *
 * A tab of a kind owns one Wimp window, made in open and deleted in
 * close, which !Studio nests in the frame where an editor pane would be.
 */

#ifndef STUDIO_TABKIND_H
#define STUDIO_TABKIND_H

#include "studio_parts.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct studio_tabkind {
	const char *name;                               /* "Design", "Diff" */
	/* Whether a file opened (double-clicked in the sidebar, dropped on
	 * the window) is this kind's rather than text; NULL if tabs of this
	 * kind are only opened by the part (studio_tab_open). */
	bool (*claims)(const char *path, int filetype);
	/* A new tab on path (what the part gave studio_tab_open, or the
	 * file): the instance, with its window's handle in *window; NULL if
	 * it cannot. */
	void *(*open)(const char *path, int32_t *window);
	void (*close)(void *instance);
	bool (*owns)(void *instance, int32_t window);
	bool (*event)(void *instance, int reason, int32_t *block);       /* as a panel's */
	bool (*message)(void *instance, int reason, int32_t *block);
	void (*shown)(void *instance, bool visible, int width, int height);
	void (*theme_changed)(void *instance);
	const char *(*title)(void *instance);           /* on the tab; NULL for the leaf name */
	bool (*modified)(void *instance);               /* NULL: never */
	bool (*save)(void *instance);                   /* NULL: nothing to save */
	/* One of !Studio's commands while this tab is in front ("edit.undo",
	 * "edit.redo", "edit.selectall"...): true if the tab did it.  And two
	 * questions the toolbar asks: "can.undo" and "can.redo".  NULL: none. */
	bool (*command)(void *instance, const char *id);
	/* What interactive help and the tip say at a place on the screen
	 * over one of the tab's windows; NULL or "" for nothing. */
	const char *(*help)(void *instance, int32_t window, int x, int y);
	/* Save to a new name (the save box): NULL if it cannot. */
	bool (*save_as)(void *instance, const char *path);
} studio_tabkind;

void studio_tabkind_register(const studio_tabkind *kind);
/* Open a tab of a kind (or bring forward the one already open on path). */
void studio_tab_open(const studio_tabkind *kind, const char *path);
/* The tab's title or modified state has changed: draw the tab again. */
void studio_tab_changed(void *instance);

/* --- a language ---
 * lexer makes a new Scintilla ILexer5 (a C++ object: the part's lexer is
 * C++, or wraps its C in one) for each document; NULL to use the Lexilla
 * lexer called lexilla.  exts and leaves are words between spaces:
 * extensions and RISC OS directory names ("bas"), whole leaf names
 * ("Makefile").  styles says which of the theme's token kinds each of
 * the lexer's styles is: "1=comment 2=keyword 3=string 4=number
 * 5=swi 6=label" (default, comment, keyword, type, string, number,
 * preprocessor, operator, identifier, swi, label, error). */
typedef struct studio_language {
	const char *name;                               /* "BBC BASIC" */
	const char *lexilla;
	void *(*lexer)(void);
	const char *exts;
	const char *leaves;
	int filetype;                                   /* &FFB; -1 for none */
	const char *keywords[3];
	const char *styles;
	const char *line_comment;                       /* "REM "; "" for none */
	/* A file of this type is not text as it is on the disc (tokenised
	 * BASIC): to_text makes the text to edit and from_text the file to
	 * save, each into a malloc block the caller frees; NULL for text. */
	char *(*to_text)(const char *file, size_t length, size_t *text_length);
	char *(*from_text)(const char *text, size_t length, size_t *file_length);
} studio_language;

void studio_language_register(const studio_language *language);

/* --- completions ---
 * complete is asked for the words that start with prefix (at least two
 * characters) in a file of a language; it writes them into out, each
 * ended by a newline, and returns how many.  It is called on each key,
 * so it answers from an index it already has.  calltip gives the text to
 * show when '(' is typed after word (a SWI's registers, a function's
 * parameters); NULL for none.  definition gives where word is defined
 * for go to definition. */
typedef struct studio_completion {
	void *data;
	int (*complete)(void *data, const char *language, const char *path, const char *prefix, char *out,
			size_t size);
	const char *(*calltip)(void *data, const char *language, const char *word);
	bool (*definition)(void *data, const char *language, const char *word, char *path, size_t size,
			   int *line);
} studio_completion;

void studio_completion_register(const studio_completion *source);

#ifdef __cplusplus
}
#endif

#endif
