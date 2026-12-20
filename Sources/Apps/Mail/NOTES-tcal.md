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
3. (done: 26 host checks pass against test/mockcaldav.py, ASan/UBSan clean) c/caldav + h/caldav (portable: HTTP/1.1, XML multistatus, discovery, calendar list, calendar-query,
   sync-collection + multiget, PUT/DELETE with ETags; transport by callbacks) and c/calnet (RISC OS
   Socket_/AcornSSL_ transport, connect on osthread as c/imap does; threads may not malloc).
4. (done) test/mockcaldav.py + test/caldavtest.c. Run:
   B=/tmp/b; cp h/ical $B/ical.h; cp h/caldav $B/caldav.h
   gcc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined -I$B -x c c/ical -x c c/caldav -x c test/caldavtest.c -o $B/caldavtest
   python3 test/mockcaldav.py 18443 test/ics &   # then: $B/caldavtest 18443 ; kill the mock by its PID
5. c/calnet + h/calnet written; c/ical, c/caldav, c/calnet compile clean with the aarch64 SDK (-O2 -Werror, -B main tree's CLib/work/sdk) 20/12 06:24.
   test/calfetch.c written and linked with the SDK (06:25); never run. NEXT: run it in QEMU rq 43 (rq stop 43 done; it was booted and stopped unused): test/calfetch (command-line: discover + query a month + print), built with the SDK, run in QEMU rq instance 43 only
   against mockcaldav on the host (10.0.2.2). Not started. TLS path (AcornSSL) untested: the mock is plain HTTP.
6. caltest target in GNUmakefile (tmail's agent owns GNUmakefile: add at merge).
7. Doc/Plans/Mail 9.1 "type &F7F? see decision 7" wording to tidy.
