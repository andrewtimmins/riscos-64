# tcal: calendar for !Mail (work notes)

20/12/2026. Branch `tcal` (from tmail), worktree /projects/riscos-64/RiscOS-64-tcal.
Andy approved the mock-ups ("the mockups look good"), 20/12/2026.

## Done
- Mock-ups: Doc/Plans/MailCalendarMockups (mkmockups.py + 5 PNGs; copies in /projects/riscos-64/MailShots/calendar).
- Design: Doc/Plans/Mail section 9 (screens, CalDAV, !Alarm reminders, decisions with defaults).
- h/ical, c/ical: RFC 5545 parse/write/fold/escape, zones (VTIMEZONE + built-in IANA/Windows names),
  RRULE expansion (all FREQs, BYxxx, BYSETPOS, WKST, COUNT/UNTIL), EXDATE/RDATE/RECURRENCE-ID,
  ical_expand over a range, VALARM times, iTIP REQUEST/REPLY/CANCEL make + apply. Compiles clean on host (-Wall -Werror).
- test/icaltest.c + test/ics/*.ics (Google/Outlook/Apple-style + RFC examples): 208 checks pass on host under ASan/UBSan (20/12 06:4x).

## In progress / next
1. (done, passes) Build and run icaltest on host:
   mkdir -p /tmp/b && cp h/ical /tmp/b/ical.h &&
   gcc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined -I/tmp/b -x c c/ical -x c test/icaltest.c -o /tmp/b/icaltest && /tmp/b/icaltest test/ics
   Not yet built with the aarch64 SDK (Tools/mk/sdk.mk): do that when it joins GNUmakefile.
2. Add `caltest` target to GNUmakefile (coordinator owns GNUmakefile in tmail: add on merge).
3. (written, compiles clean on host, NOT yet tested) c/caldav + h/caldav (portable: HTTP/1.1, XML multistatus, discovery, calendar list, calendar-query,
   sync-collection + multiget, PUT/DELETE with ETags; transport by callbacks) and c/calnet (RISC OS
   Socket_/AcornSSL_ transport, connect on osthread as c/imap does; threads may not malloc).
4. test/mockcaldav.py, host test, then test/calfetch in QEMU (rq instance 43 only).
5. Doc/Plans/Mail 9.1 "type &F7F? see decision 7" wording to tidy.
