# Licences of OSLib, DeskLib and RISC_OSLib: what each allows

Settled 09/12/2026 from the licence texts themselves, which are in RISC OS
Open's source tree (a copy of it is at /projects/riscos-64/RiscOS, the
repositories at https://gitlab.riscosopen.org/RiscOS/Sources/Lib/). This is a
reading for engineering, not legal advice; have a solicitor confirm before a
release. It replaces the provisional note of the same date, which was read
from search results.

Revised 10/12/2026 for OSLib: Andy decided to port the real OSLib
("do whatever to get oslib ported"), so its licence was read again, this
time in the official release (OSLib 7.00 from SourceForge), not in RISC OS
Open's copy. See "OSLib: GPL with a linking exception, ported".

| Library | Licence (read in the source) | In the SDK | Ported | Decision |
|---|---|---|---|---|
| RISC_OSLib | Apache-2.0, every file's header and the repository's LICENSE | yes | yes | ported (Sources.Lib.RISC_OSLib) |
| OSLib | GPL 1 or later with a linking exception: in the 7.00 release (SourceForge), in the header DefMod writes into every generated header, in the readme and on the project site; RISC OS Open's older copy has no exception | yes: headers, veneers, DefMod and the source, in a directory of its own | yes (AArch64 back end for DefMod) | the real OSLib 7.00, built from its own SWI definitions (Sources.Lib.OSLib-upstream) |
| DeskLib | the "Desk licence": unaltered copies only, no profit | no | no | not ported; needs the moderator's permission, or a reimplementation |

## RISC_OSLib: Apache 2.0, ported

Source: https://gitlab.riscosopen.org/RiscOS/Sources/Lib/RISC_OSLib (the
clone read: commit fff4d05c549a4751e19c90a420f39ffff310d614, 04/04/2026).

- LICENSE at the top is the Apache License 2.0, unmodified (the full text).
- Every C, header and assembler file under rlib (the desktop library: wimp,
  wimpt, win, event, menu, dbox, saveas, xfersend, xferrecv, template,
  baricon, res, flex, heap, msgs and the rest) begins with the Apache
  header: "Copyright 1996 Acorn Computers Ltd ... Licensed under the Apache
  License, Version 2.0". The one file without it is h/README, a text file.
- Many files also keep Acorn's 1992 paragraph ("an unsupported source release
  ... may be freely used to create executable images for saleable products
  but cannot be sold in source form or as an object library without the prior
  written consent of Acorn Computers Ltd") beneath the Apache header. That is
  the history of the file; RISC OS Open published the whole tree under the
  Apache header, which is the licence in force, and we keep both texts.

What it allows: copy, change, port and redistribute, in source or as a
library, in any program under any licence, with the copyright and licence
notices kept, changes stated, and Apache's patent grant. That covers this
port. Its notices are in Doc.Licences.NOTICES; each ported file keeps its
header and says what was changed.

## OSLib: GPL with a linking exception, ported

Source: the official release, OSLib 7.00 (09/12/2012), the file
OSLib-src-7.00.zip from https://sourceforge.net/projects/ro-oslib/files/OSLib/7.00/
(sha256 2e54dc272a641459a105e8291b59ed39c34744eb1d1bba7704939ca529335dd6),
fetched 10/12/2026 into an empty directory, opened as data and read before
anything was built. The project is https://ro-oslib.sourceforge.io; the
copyright holders are Jonathan Coxhead and the OSLib maintainers.

What was checked, and where the exact text is:

1. The exception is present in the release. DefMod2 builds the licence text
   into the tool: `Tools/DefMod2/oslib_licence.c` holds it as a C string, and
   every header DefMod generates (`-h`) opens with it. It is, in full (OSLib's
   own words; the same text is in Sources.Lib.OSLib-upstream.NOTICE):

   > OSLib is free software; you can redistribute it and/or modify it under
   > the terms of the GNU General Public License as published by the Free
   > Software Foundation; either version 1, or (at your option) any later
   > version - and this with the following clarification and special
   > exception:
   >
   > Linking this library statically or dynamically with other modules is
   > making a combined work based on this library. Thus, the terms and
   > conditions of the GNU General Public License cover the whole
   > combination.
   >
   > As a special exception, the copyright holders of this library give you
   > permission to link this library with independent modules to produce an
   > executable, regardless of the license terms of these independent
   > modules, and to copy and distribute the resulting executable under terms
   > of your choice, provided that you also meet, for each linked independent
   > module, the terms and conditions of the license of that module. An
   > independent module is a module which is not derived from or based on
   > this library. If you modify this library, you may extend this exception
   > to your version of the library, but you are not obliged to do so. If you
   > do not wish to do so, delete this exception statement from your version.

   (followed by the usual no-warranty paragraphs; copyright "(c) 1994-2012
   Jonathan Coxhead and OSLib maintainers").
2. The same exception is in the headers of OSLibSupport (Source/OSLibSupport:
   Event.h, Err.h, Task.h and eight more), in docs/OSLib_readme ("The
   copyright holders have granted a relaxation of the conditions of this
   licence to allow its use in constructing proprietary software ... any
   changes to OSLib itself (the contents of the directories Tools, Source, and
   OSLibSupport) fall under the terms of the GNU Public Licence; but programmes
   written using OSLib do not"), in !Readme, and in the FAQ and History pages
   of the project's site ("any code linked with OSLib may be distributed in
   whichever way the developer sees fit"). DefMod's CHANGES file records
   "Add GPL license and special exception in all output".
3. The licence text of the GPL is docs/COPYING: the GNU General Public
   Licence version 1 (February 1989), sha256
   5588e91c72f89f347cb84ad0f7701a038e8ed7fbe6e225a90368f724132aef8d.
4. What does not carry the exception in its own comment: the source files of
   DefMod2 (assembler.c, cheader.c and the rest) and the eleven hand-written
   headers (Types.h, Macros.h and the nine "...32.h" synonym headers) have the
   short plain header "GNU General Public License ... version 1, or (at your
   option) any later version". DefMod is a build tool: no program links it, and
   nothing it writes carries its code. The hand-written headers are part of
   OSLib, which the readme and the project's pages say the exception covers,
   and their content (typedefs, constants and macros that every OSLib header
   includes) is the part of OSLib that a program includes. The licence of
   every generated header and of the library built from the definitions is
   the text above.

This is the opposite of what the note of 09/12/2026 found in RISC OS Open's
copy (older: GPL "version 1, or (at your option) any later version", Copying
and no exception in the headers). The two are not in conflict: the exception
was added by the OSLib maintainers after that copy was taken (RISC OS Open's
is 2007 DefMod output; DefMod's CHANGES file lists "Add GPL license and special
exception in all output" among the changes of mid 2007 to end 2012), and the
official 7.00 release has it. The FAQ on the project's site
and the SourceForge page (which names "GPLv2") disagree on the version; the
release's own text, GPL 1 or later, is the one to follow.

What it allows:

- A program linked with OSLib's library or built with its headers may be under
  any licence and be distributed in any form (source or binary, open or
  closed), as long as the licence of each independent module the program links
  is also met. So the SDK can ship OSLib's headers and liboslib.a, and a
  developer's program is not made GPL by using them.
- The SDK ships OSLib (headers, library, notice) as OSLib's own files under
  OSLib's own licence. The Apache-2.0 code of the SDK and OSLib are separate
  works: Apache-2.0 and GPL 1 do not mix in one file, so no file is both. The
  OSLib directory (Sources.Lib.OSLib-upstream) is marked, carries OSLib's
  notice and its GPL text (Tools.licence.texts.GPL-1.0), and builds into its own
  work directory.
- Our changes to OSLib files are GPL 1 or later with the same exception (the
  patch files under riscos64/patches say so), and the new DefMod back end
  (riscos64/DefMod2/aarch64.c) is likewise part of DefMod, under DefMod's GPL;
  they can be offered back to the OSLib project.
- Anyone who copies OSLib itself (or changes DefMod) and distributes it must do
  so under the GPL and keep the notices; the exception does not let them remove
  the GPL from OSLib's own files. The SDK's source offer (Licences.Sources)
  includes OSLib's.

RiscOS-64's own SWIs (OS_Thread, OS_Clock, SoundStream, AcornSSL, Notify and
more) are described to DefMod in definitions of our own (Sources.Lib.OSLib-
upstream.riscos64: mkswi.py's output and riscos64/swi/*.swi), which are
Apache-2.0 and are not part of OSLib's release. The headers and veneers DefMod
makes from them carry OSLib's notice (DefMod writes it into everything it
makes) and are shipped with OSLib under its licence; the definitions stay ours.

OSLibSupport (the separate library in Source/OSLibSupport) is not shipped: its
headers carry the exception, but its C files (event.c, x.c and the rest) have
only the plain GPL 1 or later header, so what is linked into a program would
rest on the project's statement alone. It is also mostly for the Toolbox. Its
sources compile for AArch64 (13 files, warnings only); it can be added when a
solicitor or the OSLib maintainers have confirmed the exception covers it.

What stays open for a solicitor: the plain-header files in point 4 (the
hand-written headers) rely on the readme's statement and the project's pages
rather than on a sentence in the file; the SourceForge page naming GPLv2 where
the release says "version 1 or later". Neither changes the engineering
decision, and the headers' own text is unambiguous for everything DefMod
generates, which is nearly all of OSLib.

Decision (Andy, 10/12/2026: "do whatever to get oslib ported"): OSLib 7.00 is
ported, in Sources.Lib.OSLib-upstream. It replaces the interface-only headers
that Tools.swigen generated on 09/12/2026 (Andy: "flesh out what we have"),
which had been the decision because RISC OS Open's copy had no exception.

## DeskLib: the Desk licence, not ported

Source: https://gitlab.riscosopen.org/RiscOS/Sources/Lib/Desk (LICENCE and
README, commit 8fbf37a048a99f11d8ceb313bf86add032a3b439, 05/02/2019, a copy
of Jason Williams's DeskLib as moderated by Philip Ludlam,
http://www.philipnet.com/project/desk).

The LICENCE, in full:

> Desk licence
>
> Note that although this software, Desk, is supplied free of charge,
> copyright applies to it. All rights are reserved, except for the following:
>
> This software library may be copied and distributed without restriction so
> long as the following conditions are met:
>
> * The copyright messages and these conditions are distributed intact in all
>   such copies.
> * Only original, unaltered copies of this software are to be distributed so
>   that this library retains consistent over time - please don't alter the
>   library and pass it on; alter it and send alterations back to the
>   moderator (see below) so that your code becomes an official update rather
>   than a hack.
> * No profit is made through such distribution.
>
> This software may be used in the production of any piece of software so long
> as the authors acknowledge in the final product distribution that Desk (or
> parts thereof) was used.
>
> This program is distributed in the hope that it will be useful, but without
> any warranty; ... Bug reports, fixes, or any extra code may be sent to the
> moderator, who may or may not act on them as he/she deems fit.

RISC OS Open's README confirms it distributes "an unmodified version of the
public Desk library" "in accordance with the terms of the Desk licence".

What it allows:

- Using it in a program: yes, with the acknowledgement that Desk was used in
  the program's distribution.
- Shipping it in the SDK: only as the original, unaltered copy, with the
  licence intact, and only if no profit is made through the distribution
  (the SDK is free, but anyone who bundles it commercially is outside the
  licence). An unaltered copy is 32-bit ARM code with assembler, so it would
  not run on AArch64.
- Porting it: no. A port is an altered copy, and "only original, unaltered
  copies ... are to be distributed". The route the licence gives is to send
  changes to the moderator for an official update.
- A clean reimplementation of its API (names and behaviour written from the
  documentation, no code copied) is not affected by the licence.

Recommendation: do not port or ship DeskLib. If DeskLib applications matter,
ask the moderator whether an official AArch64 version could be made, or write
a compatible library from DeskLib's documentation.

## Where this is used

- RISC_OSLib: Sources.Lib.RISC_OSLib, in the SDK as Include.RISC_OSLib and
  Lib.libriscoslib.a, with its LICENSE in Licences.
- OSLib: Sources.Lib.OSLib-upstream (the release as it was published in
  upstream/, RiscOS-64's changes in riscos64/), in the SDK as Include.OSLib and
  Lib.liboslib.a, with its notice in Licences.Notices.OSLib-NOTICE and the GPL
  text in Licences.Texts.GPL-1.0.
- How to use them: Doc.SDK, chapter 16.
