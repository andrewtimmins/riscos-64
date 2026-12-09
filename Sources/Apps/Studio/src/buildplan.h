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

/* buildplan.h: what !Studio is looking at, and so what Build, Run, Clean and
 * Check 64-bit port will do (buildplan.cxx).
 *
 * The plan is worked out from the tab in front (its file type, its language
 * and where it is) and the open folder, never from the folder alone: a BBC
 * BASIC program is not a C project because it sits in a folder. */

#ifndef STUDIO_BUILDPLAN_H
#define STUDIO_BUILDPLAN_H

#include <string>

namespace buildplan {

enum Kind {
	K_NONE,         /* nothing is open */
	K_BASIC,        /* a BBC BASIC program: no build, Run runs it */
	K_OBEY,         /* an Obey or Command file: no build, Run runs it */
	K_PROJECT,      /* a folder with a Makefile above (or beside) what is open */
	K_CFILE,        /* a C, C++ or assembler file with no Makefile: it can be compiled alone */
	K_OTHER,        /* any other file, with no Makefile above it */
	K_FOLDER,       /* a folder with no Makefile, nothing else open */
};

enum RunKind {
	R_NONE,
	R_APP,          /* Filer_Run an application folder */
	R_PROGRAM,      /* a command-line program, in a Terminal tab */
	R_MODULE,       /* *RMLoad it */
	R_BASIC,        /* Run <file>, in a Terminal tab */
	R_OBEY,         /* Obey <file>, in a Terminal tab */
	R_MAKE,         /* make <target>: a Makefile that is not one of the SDK's */
};

enum BuildKind {
	B_NONE,
	B_MAKE,         /* make -C root */
	B_LONE,         /* cc -o program file */
};

struct Plan {
	Kind kind = K_NONE;
	std::string label;              /* "C application", "BBC BASIC program" */
	std::string summary;            /* one sentence: what it is, what Build does */
	std::string badge;              /* a few words for the status bar's own place */
	std::string subject;            /* the file or folder it is about */
	std::string root;               /* the folder with the Makefile (make's), or the lone file's folder */
	std::string makefileKind;       /* CUtil, CApp, CModule, CLibrary, or "" */
	BuildKind buildKind = B_NONE;
	RunKind runKind = R_NONE;
	std::string runPath;            /* the program, application, module or file Run starts */
	std::string loneOut;            /* where a lone C file's program goes */
	std::string checkPath;          /* what portcheck is given: a folder or a file */
	bool build = false, run = false, clean = false, check = false;
	std::string buildWhy, runWhy, cleanWhy, checkWhy;     /* why not, in plain words */
};

/* The plan for the tab in front and the open folder; kept until either changes. */
const Plan &Current();
void Invalidate();                                      /* the Makefile or the folder may have changed */
/* A plan for a given file or folder, for the tests and the script: language "" works it out. */
Plan For(const std::string &path, int filetype, const std::string &language, const std::string &folder);

/* The command Build runs for the plan (make -C, or cc for a lone file). */
std::string BuildCommand(const Plan &p, const char *profile);
std::string CleanCommand(const Plan &p);
std::string CheckCommand(const Plan &p);

/* The SDK's variables are set (RiscOS64SDK$Dir): if not, !SDKSetup is run and this is true if it set them. */
bool SdkReady();

}

#endif
