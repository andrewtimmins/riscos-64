# 11. Programmer notes

Practical advice for desktop programs on RiscOS-64, native and translated.
Each point refers to the chapter and source that back it.

## Threads, polling and locks

- **Native programs are pre-emptive by default.** Your Wimp_Poll loop runs
  at the same time as other tasks, on any core. Do not assume that because
  you have not polled, nothing else has happened (chapter 1).
- **Poll from one thread.** Only the thread that called Wimp_Initialise may
  call Wimp_Poll or Wimp_PollIdle. Other threads may call any other Wimp
  SWI for your task (`Sources/Desktop/Wimp/c/task`, `wimp_task_calling`,
  `wimp_task_polling`).
- **Waking your own task.** From a worker thread or a module, set your poll
  word and call `Wimp_SendMessage 13` to your task handle; the Wimp does not
  watch poll words itself. That is how Notify, PrintSpool and WaylandServer
  wake their tasks.
- **Native threads, not pthreads.** Native applications and modules use
  OS_Thread, OS_Futex and OS_Task directly; POSIX threads are for ports.
- **Never wait for another task inside a Wimp call.** In a filter, in code
  the Wimp calls back, or while a vector the Wimp has entered is running,
  do not block on another task's code. Modules that issue services or
  callbacks from inside Wimp work should do the slow part on their own
  thread.
- **Need the old model?** Set bit 31 of R0 in Wimp_Initialise. Translated
  26- and 32-bit tasks are always cooperative.

## Looking right in Modern and Classic

The person chooses the style with Configure's Theme page (`*WimpTheme`).
Your program should look native in both without a separate build.

1. **Use Wimp icons and the Wimp's borders.** In Modern the Wimp draws R5
   (action) and R6 (default) buttons, writable fields and labelled boxes in
   the Modern style on 32 bpp screens: white buttons with a hairline and
   6-pixel corners, the default button filled with the accent, fields with
   an accent focus ring, labelled boxes as rounded card edges
   (`Sources/Desktop/Wimp/c/border`, "Modern, smooth"). You get this for
   free by using validation strings as RISC OS 5.30 programs already do.
2. **Mark destructive buttons** with a red highlight colour, `R6,11` or
   `R5,11`: Modern fills them red (`danger`, `WIMP_RED`). Classic draws them
   as before.
3. **Use Wimp colours, not RGB values**, for window backgrounds and text.
   The Modern theme loads its own palette, so Wimp colours follow it,
   including the dark variant.
4. **Formatted text.** A multi-line formatted icon (validation `L`) that is
   neither centred nor right-justified is laid out from the top left in
   Modern, with the first sentence in semibold and the rest in the
   secondary text colour (`c/paint`, `formatted_modern`). Write messages as
   "Short headline. Explanation." to benefit.
5. **Sprites.** Name your sprites as RISC OS 5.30 conventions say (`!app`,
   `sm!app`, `ic_app` for the icon bar, `file_xxx`, `small_xxx`). A theme
   may provide a Modern drawing of a name in its sprite layer, which is
   searched first while Modern is on; your own sprite is used otherwise
   (chapter 2).
6. **The furniture.** Do not hard-code title bar or scroll bar sizes. Ask
   Wimp_Extend 11, which gives Modern's sizes when Modern is on. In Modern,
   top-level windows have rounded corners, a hairline edge and a shadow
   drawn outside the outline; do not draw your own frame
   (`c/frame`).
7. **Panels and popovers.** A top-level window without a title bar that
   should look like a floating panel (a search box, a picker) sets bit 5 of
   the window block's byte 39 (`WF2_POPOVER`). A window that draws its own
   complete frame (as Wine's do) can set bit 6 (`WF2_NOBORDER`) if it has no
   Wimp furniture (chapter 1).
8. **Laying out by style.** If your windows must differ (as Filer_Action's
   dialogues do), read Wimp_ReadSysInfo 64; an error means Classic. Re-read
   when your windows are redrawn after a theme change, or every few seconds.
   Wimp$Theme gives the same as text (`Classic`, `Modern`, `ModernDark`).
9. **Dark mode.** In ModernDark, Wimp colours change with the palette. A
   program that plots its own RGB colours should pick lighter text and darker
   backgrounds when bit 1 of Wimp_ReadSysInfo 64's R0 is set.
10. **Fonts.** The Modern theme sets Wimp$Font to Inter. Use the desktop font
    (Wimp_ReadSysInfo 8) for text you paint, rather than naming a font.
11. **Test both.** Check screenshots in Classic, Modern and ModernDark.

## The icon bar in Modern

- **Right-hand icons have no name label** in the Modern panel; only the
  sprite is drawn in a 44-pixel cell. Make sure your sprite alone identifies
  your program. If your icon is text only (a figure such as free memory),
  the text is shown (chapter 2).
- **Left-hand (device) icons** keep their names under the sprite.
- Do not assume the icon bar is 132 OS units high: in Modern the height
  kept clear at the bottom of the primary display is 84 pixels
  (`c/panel`, `wimp_iconbar_reserve`). The Wimp's own toggle-size icon and
  snapping already keep windows clear of it.

## Supporting the status area

A program that shows a state (a connection, a level, a battery) and lives
on the right of the icon bar can make its icon a **status item**:

```c
/* after Wimp_CreateIcon on the icon bar (window -1) gave icon_handle */
_swix(Wimp_Extend, _INR(0, 2), 67, icon_handle, place);
```

- `place` 1 to 99 orders the item among the others (lower is further left).
  The system uses 5 (quick settings), 10 (Wi-Fi), 20 (Bluetooth), 30
  (volume), 40 (battery); pick a value that sits where your item belongs.
- Places 100 to 255 belong to the clock: do not use them unless you are
  replacing the notification list.
- Only the Modern panel shows status items (half size, 34 pixels apart). In
  Classic your icon is an ordinary icon bar icon, so it must still work as
  one.
- Change the icon's sprite with Wimp_SetIconState as usual; the panel
  redraws it.
- Calling it with place 0 makes the icon ordinary again. The call fails
  with "Bad icon handle" if the icon is not yours.

Source: `Sources/Desktop/Wimp/c/window`, `wimp_iconbar_set_status`;
`c/panel`. Example callers: `Sources/Networking/WiFi/c/app`,
`Sources/HWSupport/Portable/App/c/power`.

## Sending notifications

From native or translated code (chapter 5):

```c
/* id = Notify_Send(flags, app, title, body, icon, timeout_cs, actions, replace_id) */
long id = 0;
_swix(Notify_Send, _INR(0, 7) | _OUT(0),
      1,                         /* normal urgency */
      "MyApp", "Download finished", "report.pdf is in Downloads",
      0,                         /* icon: the Wimp pool's !myapp, else a bell */
      -1,                        /* default timeout */
      "open\0Open\0show\0Show in folder\0\0",
      0, &id);
```

- Use your program's name consistently: the person can turn notifications
  off per program (Notify_App), and Notify_Send then returns 0.
- To update a notification (progress, a changed status), send again with
  flag bit 2 and R7 the previous id.
- Learn what the person chose either from Message_NotifyAction (broadcast,
  +20 id, +24 action id, +48 program name) or by calling Notify_State
  with the id.
- A program that cannot call SWIs conveniently (a BASIC program, a script)
  can broadcast Message_Notify (&82800), or use `*Notify`.
- Use critical urgency (2) only for things that need the person now:
  critical pop-ups stay until dismissed and pass Do not disturb.
- Do not use notifications for things the person did themselves a moment
  ago (a save they just made); use them for events that happen while they
  are elsewhere.

## Being a Configure page

A Configure page is a plug-in in a `BootResources:Configure` directory
(chapter 10):

1. Make an application directory whose name starts with `!` (for example
   `!MySetup`) with `!Run`, `!Sprites` and a `CoSprite` file holding the
   sprite named in `_ConfigSprite`.
2. In its `Messages` (or `Message<territory>`), give `_ConfigText` (the
   entry's name), `_ConfigSprite`, `_ConfigHelp` (one sentence), `_TaskName`,
   `_Purpose`, `_Author`, `_Version`, and **`Search`**: keywords that should
   find the page in Configure's search field and in the desktop search
   (Ctrl-Space).
3. Accept `-openat <x> <y>` on the command line: open the window with its top
   left there. Run on its own, centre it.
4. Answer Message_OpenConfigWindow (&50D83) by bringing the window to the
   front.
5. If the page can hold unsaved changes, follow the quit protocol:
   claim Message_PlugInQuit while you have changes, and send
   Message_PlugInQuitContinue when the person has decided.
6. Install it by putting the directory in a `Configure` directory on
   BootResources$Path (for example in `!Boot.Choices`'s resources), not by
   editing the system's.
7. Third-party pages are grouped under Other and are listed in both styles.
   For the Modern look, lay groups out as labelled boxes (R4 channels with a
   title): the system's own pages turn those into cards with the
   `uk_cards`/`plugin_cards` code in
   `Sources/SystemRes/DesktopBoot/Configure` (Apache 2.0), which you may
   build into your page.
8. Save settings in `<Choices$Write>` and apply them at boot from a file in
   `Choices:Boot.PreDesk` or `Choices:Boot.Tasks`, as the system pages do.
   Never leave backup copies in those directories: every file there is run.

## Printing

- Existing code that prints through PDriver to `printer:` works unchanged;
  the job arrives in the print queue as PDF (chapter 7).
- If you already have a PDF, submit it with PrintSpool_Submit, or open the
  system print dialogue with `!Printers -print <file>`.

## The Bin

- Deleting through Filer_Action uses the Bin when it is on. To delete for
  good (for example temporary files), pass option &10000 (NoBin), or delete
  with OS_File 6 yourself (chapter 6).

## Related

- [Chapter 1](01-Wimp.md), [2](02-Themes.md), [5](05-Notifications.md), [6](06-Filer.md), [7](07-Printing.md), [10](10-Configure.md)
