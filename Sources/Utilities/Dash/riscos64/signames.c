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

/* signames.c: the names "kill -l" and "trap" give the signals, by number
 * (Linux's AArch64 numbers, which ours are: Doc.Interface.Signals), 0 for
 * the EXIT trap.  Ours, in place of the file dash's src/mksignames.c
 * writes on the build machine (07/12/2026, licence audit: mksignames.c is
 * GNU Bash's, GPL-2.0-or-later, and only it is not under dash's BSD
 * licence; Tools.licence ReadMe).  The table is the one it wrote on the
 * build machine, entry for entry. */

#include <signal.h>

const char *const signal_names[NSIG + 1] = {
    "EXIT",
    "HUP",
    "INT",
    "QUIT",
    "ILL",
    "TRAP",
    "ABRT",
    "BUS",
    "FPE",
    "KILL",
    "USR1",
    "SEGV",
    "USR2",
    "PIPE",
    "ALRM",
    "TERM",
    "16",
    "CHLD",
    "CONT",
    "STOP",
    "TSTP",
    "TTIN",
    "TTOU",
    "URG",
    "XCPU",
    "XFSZ",
    "VTALRM",
    "PROF",
    "WINCH",
    "IO",
    "PWR",
    "SYS",
    "32",
    "33",
    "RTMIN",
    "RTMIN+1",
    "RTMIN+2",
    "RTMIN+3",
    "RTMIN+4",
    "RTMIN+5",
    "RTMIN+6",
    "RTMIN+7",
    "RTMIN+8",
    "RTMIN+9",
    "RTMIN+10",
    "RTMIN+11",
    "RTMIN+12",
    "RTMIN+13",
    "RTMIN+14",
    "RTMIN+15",
    "RTMAX-14",
    "RTMAX-13",
    "RTMAX-12",
    "RTMAX-11",
    "RTMAX-10",
    "RTMAX-9",
    "RTMAX-8",
    "RTMAX-7",
    "RTMAX-6",
    "RTMAX-5",
    "RTMAX-4",
    "RTMAX-3",
    "RTMAX-2",
    "RTMAX-1",
    "RTMAX",
    (char *)0x0
};
