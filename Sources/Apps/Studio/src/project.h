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

/* project.h: the open folder as a project of the RiscOS-64 SDK's
 * (project.cxx; Doc.Plans.DevTools 14.10). */

#ifndef STUDIO_PROJECT_H
#define STUDIO_PROJECT_H

#include <map>
#include <set>
#include <string>
#include <vector>

namespace project {

/* What a Makefile says, as far as its include of one of the SDK's
 * makefiles: the variables set before it, each once. */
struct Info {
	bool found = false;
	std::string kind;                       /* CUtil, CApp, CModule, CLibrary; "" if it is none of the SDK's */
	std::map<std::string, std::string> vars;
	std::set<std::string> complex;          /* set twice or over several lines: left as they are */
	std::string Value(const char *name) const;
	bool Has(const char *name) const;
};
Info Parse(const std::string &makefile);
/* The Makefile with OBJS, LIBS, CFLAGS, LDFLAGS and LINK_TYPE as i has
 * them: each on the line it was on, or on a new line before the include;
 * every other line as it was. */
std::string Apply(const std::string &makefile, const Info &i);
const char *KindWords(const std::string &kind);

/* A new project's name: letters and digits, a letter first. */
bool ValidName(const std::string &name, bool application, std::string *why);
/* A skeleton's text, or a file's name, with "Skeleton" as the name. */
std::string Renamed(const std::string &text, const std::string &name);
/* A sprite file with "skeleton" in its sprites' names as the name. */
std::string RenamedSprites(const std::string &data, const std::string &name);

std::string SdkDir();                           /* <RiscOS64SDK$Dir>, "" if the SDK has not been seen */
extern std::string sdkDirForTest;
/* The SDK's commands can be run (its !SDKSetup has been seen, or is
 * beside !Studio and has now been run). */
bool SdkReady();
void Forget();                                  /* the Makefile may have changed: look again */
bool IsProject();                               /* the open folder's Makefile is one of the SDK's kinds */
/* What Build runs: make in the folder, with the profile if it is a
 * project, and the target if there is one. */
std::string Command(const std::string &folder, const char *target);
std::string PosixName(const std::string &riscos);   /* /ADFS/HardDisc/Work for ADFS::HardDisc.$.Work */
void SetProfile(const std::string &profile);    /* "debug" or "release" */
std::vector<std::string> GuideChapters();       /* the leaf names in the SDK's Docs */

void Start();
void Options();                                 /* the Project box */
void New();                                     /* the New project box */
bool Event(int reason, int32_t *block);
bool Message(int reason, int32_t *block);

}

#endif
