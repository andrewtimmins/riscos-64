# !Mail on branch tmail: where it stands (20/12/2026)

## Done and seen working in QEMU (instance 41, raspi3b, mock servers)
- Three panes: folder tree | message list (unread bold) | reading pane.
  Click a message: shown at once, marked read on the server.
- Toolbar with pictures (Bin.mktoolbar, mb_/md_/mc_ by Wimp$Theme) and words;
  Read/Unread says what it will do.
- Read/Unread and Delete (UID MOVE to Trash) driven on screen; Trash shows it.
- Two accounts at once (Home on mock port 1143 "/" delimiter, Work on 1144
  "." delimiter), folder tree nested by the server's own delimiter:
  /projects/riscos-64/MailShots/modern-11-two-accounts-tree.png
- Each account's connection has its own OS_Thread (c.imap worker) that does
  the whole conversation: connect/TLS handshake and every job, malloc and all
  (22/12, tfollow: tmerge2212 made osthread_create a musl thread, so the old
  "no malloc on an OS_Thread" workaround of stepping IMAP on null events is
  gone). One lock: c.main holds it except inside Wimp_PollIdle; the worker
  yields it between steps when c.main is waiting, and lets it go while it
  connects. Seen in QEMU 22/12: both accounts listed, Bob's long message
  fetched and shown (scratchpad j1d/j1f).

- 06:20 seen on screen with the padded-lists build (fbbb52122):
  Work's Inbox chosen, its two messages listed; Acme collapsed to "+ Acme";
  a click on Frank showed him and marked him read (Inbox (2) -> (1)):
  MailShots/modern-12-work-inbox-acme-collapsed.png
  Message context menu opens (Open/Reply/Reply all/Forward, Mark read,
  Move to >, Delete, Accounts..., Quit): MailShots/modern-13-message-menu.png
  BUT Open, Mark read, Move to, Delete were shaded although the job had
  finished: check busy()/the menu was built while the open was running.
  Icon bar menu (Info >, Accounts..., Quit) works.
- Double click on a message: the reading pane showed it but NO window of its
  own appeared (MailShots/modern-14-double-click-own-window.png). Next step:
  check want_window in choose_row/finished(W_OPEN) and msgwin_open.

## Written, built, NOT yet driven on screen
- Context menus (message / folder / account / reading pane / elsewhere),
  Adjust keeps the menu open; Move to submenu as a tree.
- New folder..., Rename..., Delete folder (Name dialogue, CREATE/RENAME/DELETE).
- Mark all read, Empty (Junk/Trash).
- Drag a message onto a folder to move it.
- Double click: the message in its own window with Reply/Reply All/Forward/Delete.
- Accounts window (Add/Edit/Remove), Compose with a From menu of accounts.
- Both lists always ROWS rows (WIP, last change): stops up_update rebuilding
  every icon when the row count changes (the whole window redraw seen in QEMU).

## Fixed 22/12 (screenshots in /projects/riscos-64/MailShots, modern-15 to 34)
- Message menu shaded: the menu and toolbar no longer shade while busy; a job
  queue per account (start/submit/next_job) takes work while the server is busy
  instead of refusing it. Mark read/unread follows the row. (18)
- Double click: the Wimp's 4, or two 0x400s on one message within 50 cs. (15)
  A drag whose button is already up is ignored: under QEMU load the Wimp misses
  releases and reports a drag after a single click as well as after the second
  press of a double, so the two cannot be told apart (it opened windows on one
  click). Under that load the Filer's double click fails too (!Scan did not
  start): a Wimp input fault (c.input getmouseposn / BA_WAITDRAG), not !Mail's.
- Status line names the account being viewed (view_acc), then the one talking. (16, 17)
- Window: resizable, back/close/title/toggle/vscroll/size, no hscroll; extent is
  the screen width; layout(w) shares the width out (folders 17%, list 48% of the
  rest, pane the rest). Icons are moved in place with Wimp_ResizeIcon: re-making
  every icon of an open window (up_make) makes our Wimp stop drawing part way and
  holds the screen (a Wimp fault worth its own look). (26-29)
- A server's NO/BAD keeps the connection (imap refuse()), reports the server's
  words; tags carry on with no new LOGIN. (20)
- Driven: account menu, folder menu, New/Rename/Delete folder (Delete asks, as a
  question), drag to move (UID MOVE), Accounts window and Edit, Compose From (now
  with its pop-up button, icon 13; choosing Work changes it). (19, 21-25, 30-33)
- Icons: own sprites redrawn (mkapp grid_mail); a Modern tile for !mail and
  sm!mail in Themes.mkpaper (Network's blue), same box as !Mirror/!Network in the
  Filer (tops 790, bottoms 830, measured) and on the icon bar. (34)

## Left
- Window height is fixed (ROWS = 30 rows): it cannot grow taller.
- Saved messages: &AF4 EMail (5.30's hdr.FileTypes FileType_EMail, not
  invented). Save in a message's own window (the Name dialogue asks for a
  full name; no drag-to-Filer save box yet); file_af4/small_af4 in !Sprites
  and in the Modern/ModernDark packs (mkpaper "mail" glyph); a double click
  (DataOpen, or Alias$@RunType_AF4 when !Mail is not running) shows it in a
  window of its own. Seen in QEMU 22/12 (scratchpad j4g/j4i/j4k).
- Toolbar glyphs unchanged (mktoolbar's; they look right beside the Filer's).
- Classic theme checked 22/12: !Mail's icon bottoms within 2 px of !Network,
  !Mirror, !Camera, !Maestro in the Filer and of the bar's neighbours; no
  change needed. Oak tools, OAuth, calendar not started.
- Reading pane has no menu of its own (Menu there gives the message menu).
- After an rd put of a theme pack: *WimpTheme -Icons <dir>.Icons (not IconsSVG).
- mockimap: a MOVE into a folder made after start-up crashed it (fixed, setdefault).

## How to test in QEMU
    export RISCOS64_HOME=/projects/riscos-64 RQ_HOME=/projects/riscos-64/qemu-tmail
    R=/projects/riscos-64/RiscOS-64/Tools/qemu/rq   # main tree's rq (FirstRun fix)
    $R start 41 -k /projects/riscos-64/RiscOS-64/Images/BCM2837/work/kernel8.img --wait
    (RQ_HOME/base.qcow2 is a link to qemu-tkbd's base, which has an rd key)
    $R rd 41 cmd 'WimpMode X1920 Y1080 C16M'        # the window is 1700 px wide
    cd Sources/Apps/Mail && gmake    # needs RISCOS64_HOME=/projects/riscos-64
    python3 test/mockimap.py 1143 &            # user test / secret
    python3 test/mockimap.py 1144 --second &   # user test2 / secret2
    $R rd 41 putdir 'work/!Mail' 'FatFS::HardDisc.$.Apps.!Mail'
    put an Accounts file in FatFS::HardDisc.$.!Boot.Choices.Mail.Accounts
      (Account / Name: / Address: / Server:10.0.2.2 / Port: / User: / Password: / TLS:no)
    $R rd 41 cmd 'WimpTask Run FatFS::HardDisc.$.Apps.!Mail', click the icon bar envelope.

## Known faults
- QEMU under host load (load 15-30) is very slow; PhoneLink/Search/Filer hold
  the Wimp lock ~2 s at a time.
- Redeploy: Tools in the scratch redeploy.sh killed only one !RunImage; kill
  every !RunImage that is not the login session's, or two Mails run.
