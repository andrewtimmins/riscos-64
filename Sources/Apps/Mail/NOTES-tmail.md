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
- Connection made on an OS_Thread per account (connect/TLS handshake); the
  IMAP conversation after that is stepped on null events (each receive waits
  at most 1 cs), not on its own thread (c.imap uses malloc; CLib's malloc is
  not safe on an OS_Thread).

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

## Not started (asked by Andy, in his order)
- App icon too high in the Filer window (compare !mail sprites with !CrashRep's).
- Classic theme screenshots (classic-*.png).
- Oak tools (Tools/Mail manifests + MailCmd), OAuth/online-accounts module,
  calendar: not started.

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
- QEMU under host load redraws the window slowly; the Notifications task holds
  the Wimp lock ~2 s at a time (serial log), not !Mail.
- The window is 3400 OS units wide: too wide for 1024x768.
- A failed command (server says NO) closes that account's connection; the next
  job reconnects.
