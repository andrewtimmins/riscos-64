#!/usr/bin/env python3
"""Mock-ups for Doc.Plans.FastUserSwitching (tfus, 10/12/2026).

  python3 fus_mockup.py [outdir]     default RISCOS64_HOME/Backups/fus-mockups
                                     (MOCKUP_DIR: the design library, default
                                     RISCOS64_HOME/Theme-design-0412)

Drawn with Theme-design-0412/mockup.py's own pieces (Paper, light; the
focused title bar is the subtle warm tint Andy asked for on 10/12/2026:
#F8F5E6 light, #3A382F dark) and a small Classic (RISC OS 5.30 look)
drawer of this file's own.  The people, programs and counts shown are
invented for the picture; no account pictures exist yet (Users2 3.3b), so
the circles with initials are a proposal.

  1 paper-1-switch-menu.png      Task Manager (cog) menu: Switch user and its list
  1 paper-1b-quick-settings.png  the quick settings popover with the person row
  2 paper-2-lock-two-users.png   lock screen, two people signed in
  3 paper-3-password.png         password prompt (wrong password, delay)
  4 paper-4-shutdown.png         shutdown with other people signed in (admin)
  5 paper-5-configure-users.png  Configure: Users, fast switching section
  classic-1..4                   the same in the Classic look
"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "..", "..", "Tools", "build"))
import r64home  # noqa: E402  RISCOS64_HOME, where the design library is kept
DESIGN = os.environ.get('MOCKUP_DIR') or os.path.join(r64home.home(), 'Theme-design-0412')
sys.path.insert(0, DESIGN)
from PIL import Image, ImageFilter, ImageDraw
import mockup as M
from mockup import (L, SS, W, H, STYLES, dark_of, font, text, tw, rr, ring, shadow, frosted, sym,
                    wallpaper, hexc, A, pointer, checkbox, radio, button, field, popup, group,
                    row_sep, window_frame, menu, filer, iconbar, warning_badge, draw_icon, put_icon)

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(r64home.home(), 'Backups', 'fus-mockups')

PEOPLE = [  # name, full name, colour, status
    ('andy', 'Alex Morgan', '#2F6FEB'),
    ('sam', 'Sam Taylor', '#D98A12'),
    ('jo', 'Jo Reed', '#2F9E58'),
]


def paper(dark=False):
    st = dict(STYLES['A'])
    st['title_bg'] = hexc('#F8F5E6')          # the subtle warm focus title
    if dark:
        st = dark_of(st)
        st['title_bg'] = hexc('#3A382F')
    return st


def save(img, name):
    os.makedirs(OUT, exist_ok=True)
    img = img.resize((W, H), Image.LANCZOS).convert('RGB')
    p = os.path.join(OUT, name)
    img.save(p)
    print('wrote', p)


def tag(img, st, s):
    f = font(st['ui_med'], 13)
    w = tw(s, f) + 26
    rr(img, (24, 22, 24 + w, 52), 15, fill=A(hexc('#000000'), 0.55))
    text(img, 37, 37.5, s, f, hexc('#FFFFFF'), 'lm')


def avatar(img, cx, cy, r, who, st=None):
    name, full, col = who
    rr(img, (cx - r, cy - r, cx + r, cy + r), r, fill=hexc(col))
    ring(img, (cx - r, cy - r, cx + r, cy + r), r, A(hexc('#FFFFFF'), 0.35), 1.5)
    text(img, cx, cy + 1, full[0], font(('inter', 600), r * 0.95), hexc('#FFFFFF'), 'mm')


def menu_height(st, items):
    h = st['menu_pad'] * 2 + 26
    for it in items:
        h += st['row_h'] + (9 if '-' in it[2] else 0)
    return h


def blurred(st, extra=0.12):
    img = wallpaper(st['wall'])
    img = img.filter(ImageFilter.GaussianBlur(14 * SS))
    img.alpha_composite(Image.new('RGBA', img.size, A(hexc('#000000'), extra)))
    return img


def clock(img, st, big=True):
    text(img, W / 2.0, 250, '22:12', font(('inter', 500), 150), hexc('#FFFFFF'), 'mm')
    text(img, W / 2.0, 355, 'Thursday 10 December', font(('inter', 500), 26), hexc('#FFFFFF'), 'mm')


# ---------------------------------------------------------------- Paper ---

def p1_menu():
    st = paper()
    img = wallpaper(st['wall'])
    filer(img, st, 150, 120, 760, 420, True)
    iconbar(img, st)
    items = [('Info', '', '>'), ('Usage', '', ''), ('Hardware', '', '>-'), ('Lock screen', '', ''),
             ('Switch user', '', '>'), ('Log off andy', '', '-'), ('Shutdown', '', '')]
    mw = 230
    mh = menu_height(st, items)
    mx = W - 10 - mw - 14
    my = H - 10 - st['bar_h'] - 12 - mh
    mb = menu(img, st, mx, my, 'Task Manager', items, mw, hi=4)
    sub = [('Sam Taylor', 'signed in', ''), ('Jo Reed', '', '-'), ('Other user…', '', '')]
    sw = 262
    sy = my + st['menu_pad'] + 26 + 4 * st['row_h'] + 9 - st['menu_pad'] - 26 - 0
    menu(img, st, mx - sw + 6, sy - 4, 'Switch user', sub, sw, hi=0)
    pointer(img, mx - sw + 80, sy + 40)
    tag(img, st, 'Mock-up 1: Switch user in the Task Manager menu (cog, icon bar corner)')
    save(img, 'paper-1-switch-menu.png')


def p1b_quick():
    st = paper()
    img = wallpaper(st['wall'])
    filer(img, st, 150, 120, 760, 420, True)
    iconbar(img, st)
    pw, ph = 392, 392
    x, y = W - 38 - pw, H - 10 - st['bar_h'] - 14 - ph
    shadow(img, (x, y, x + pw, y + ph), 16, 10, 36, 0.22)
    frosted(img, (x, y, x + pw, y + ph), 16, A(hexc('#FBFBFC'), 0.9), blur=30)
    ring(img, (x, y, x + pw, y + ph), 16, st['menu_edge'], 1)
    avatar(img, x + 40, y + 42, 20, PEOPLE[0])
    text(img, x + 72, y + 34, 'Alex Morgan', font(st['ui_bold'], 15), st['text'], 'lm')
    text(img, x + 72, y + 54, 'Administrator  ·  2 other people signed in', font(st['ui'], 12), st['text2'], 'lm')
    bx, by = x + 16, y + 86
    for i, (lab, kind) in enumerate((('Lock', 'lock'), ('Switch user', 'switch'), ('Log off', 'out'))):
        w = (pw - 32 - 16) / 3.0
        button(img, st, bx + i * (w + 8), by, w, lab, 'normal')
    row_sep(img, st, x + 16, y + 134, pw - 32)
    # tiles
    for i, (t, s2, on) in enumerate((('Wi-Fi', 'HomeNet', True), ('Bluetooth', 'Keyboard', True),
                                      ('Dark mode', '', False), ('Do not disturb', '', False))):
        tx = x + 16 + (i % 2) * ((pw - 40) / 2.0 + 8)
        ty = y + 150 + (i // 2) * 62
        tw_ = (pw - 40) / 2.0
        if on:
            rr(img, (tx, ty, tx + tw_, ty + 54), 10, fill=st['accent'])
        else:
            rr(img, (tx, ty, tx + tw_, ty + 54), 10, fill=hexc('#FFFFFF'))
            ring(img, (tx, ty, tx + tw_, ty + 54), 10, A(hexc('#000000'), 0.08), 1)
        c = hexc('#FFFFFF') if on else st['text']
        text(img, tx + 14, ty + (20 if s2 else 27), t, font(st['ui_med'], 13.5), c, 'lm')
        if s2:
            text(img, tx + 14, ty + 38, s2, font(st['ui'], 12), A(c, 0.85), 'lm')
    sym(img, 'vol', x + 30, y + 300, 18, st['text2'], 1.6)
    rr(img, (x + 52, y + 297, x + pw - 60, y + 303), 3, fill=A(hexc('#000000'), 0.12))
    rr(img, (x + 52, y + 297, x + 52 + 190, y + 303), 3, fill=st['accent'])
    rr(img, (x + 232, y + 291, x + 250, y + 309), 9, fill=hexc('#FFFFFF'))
    ring(img, (x + 232, y + 291, x + 250, y + 309), 9, A(hexc('#000000'), 0.2), 1)
    row_sep(img, st, x + 16, y + 336, pw - 32)
    text(img, x + 20, y + 366, 'Sound of other people is muted while you are here', font(st['ui'], 12), st['text2'], 'lm')
    pointer(img, x + 190, y + 100)
    tag(img, st, 'Mock-up 1b: the person row in the quick settings popover (status area)')
    save(img, 'paper-1b-quick-settings.png')


def lock_card(img, st, x, y, w, h, title, rows, sel, who_sel, status2, show_err=None, pw_dots=0, default='Switch'):
    work = window_frame(img, st, x, y, w, h, title, True, dialog=False)
    wx0, wy0, wx1, wy1 = work
    lw = 276
    # left list
    rr(img, (wx0 + 14, wy0 + 14, wx0 + 14 + lw, wy1 - 14), 10, fill=hexc('#F6F6F8'))
    ry = wy0 + 22
    for i, (who, st1, icon) in enumerate(rows):
        if i == sel:
            rr(img, (wx0 + 20, ry, wx0 + 8 + lw, ry + 62), 8, fill=A(st['accent'], 0.14))
            rr(img, (wx0 + 20, ry + 14, wx0 + 23, ry + 48), 1.5, fill=st['accent'])
        avatar(img, wx0 + 54, ry + 31, 20, who)
        text(img, wx0 + 86, ry + 23, who[1], font(st['ui_med'], 14), st['text'], 'lm')
        text(img, wx0 + 86, ry + 43, st1, font(st['ui'], 12), st['text2'], 'lm')
        if icon == 'lock':
            sym(img, 'dot', wx0 + lw - 6, ry + 31, 12, st['text3'], 1.6)
        ry += 66
    # right pane
    rx = wx0 + 14 + lw + 26
    rw = wx1 - 20 - rx
    avatar(img, rx + rw / 2.0, wy0 + 78, 46, who_sel)
    text(img, rx + rw / 2.0, wy0 + 146, who_sel[1], font(st['ui_bold'], 20), st['text'], 'mm')
    text(img, rx + rw / 2.0, wy0 + 172, status2, font(st['ui'], 13), st['text2'], 'mm')
    fy = wy0 + 198
    text(img, rx, fy + 14, 'Password', font(st['ui'], 13), st['text2'], 'lm')
    field(img, st, rx + 80, fy, rw - 80, '', focus=True)
    for i in range(pw_dots):
        rr(img, (rx + 92 + i * 14, fy + 11, rx + 100 + i * 14, fy + 19), 4, fill=st['text'])
    if show_err:
        text(img, rx + 80, fy + 48, show_err, font(st['ui'], 12.5), st['danger'], 'lm')
    by = wy1 - 14 - st['ctl_h'] - 6
    button(img, st, rx, by, 116, 'Shut down…', 'normal')
    button(img, st, rx + rw - 116, by, 116, default, 'default')


def p2_lock(dark=False):
    st = paper(dark)
    img = blurred(st, 0.10 if not dark else 0.30)
    clock(img, st)
    rows = [(PEOPLE[0], 'Signed in  ·  locked at 22:12', 'lock'), (PEOPLE[1], 'Signed in  ·  4 programs', ''),
            (PEOPLE[2], 'Not signed in', '')]
    lock_card(img, st, W / 2.0 - 390, 400, 780, 420, 'Screen locked', rows, 1, PEOPLE[1],
              'Signed in', pw_dots=7)
    text(img, W / 2.0, 862, "Andy's programs go on running while you are here.", font(st['ui'], 14),
         hexc('#FFFFFF'), 'mm')
    pointer(img, W / 2.0 + 300, 690)
    tag(img, st, 'Mock-up 2: lock screen, two people signed in' + ('  (dark)' if dark else ''))
    save(img, 'paper-2-lock-two-users%s.png' % ('-dark' if dark else ''))


def p3_password():
    st = paper()
    img = blurred(st, 0.14)
    clock(img, st)
    w, h = 470, 400
    x, y = W / 2.0 - w / 2, 410
    work = window_frame(img, st, x, y, w, h, 'Switch user', True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    cx = (wx0 + wx1) / 2.0
    avatar(img, cx, wy0 + 52, 36, PEOPLE[2])
    text(img, cx, wy0 + 112, 'Jo Reed', font(st['ui_bold'], 19), st['text'], 'mm')
    text(img, cx, wy0 + 136, 'Not signed in yet: Jo gets a new desktop of their own', font(st['ui'], 12.5), st['text2'], 'mm')
    fy = wy0 + 166
    field(img, st, wx0 + 40, fy, w - 80, '', focus=True)
    for i in range(6):
        rr(img, (wx0 + 52 + i * 14, fy + 11, wx0 + 60 + i * 14, fy + 19), 4, fill=st['text'])
    # wrong password state: red edge, message with the delay
    ring(img, (wx0 + 40, fy, wx0 + w - 40, fy + st['ctl_h']), st['ctl_r'], A(st['danger'], 0.9), 1.6)
    text(img, cx, fy + 52, 'Password not recognised. You can try again in 4 seconds.', font(st['ui'], 12.5), st['danger'], 'mm')
    text(img, cx, fy + 84, "Andy's desktop stays as it is, locked, with its programs running.", font(st['ui'], 12), st['text2'], 'mm')
    by = wy1 - 24 - st['ctl_h']
    button(img, st, wx0 + 40, by, 110, 'Cancel', 'normal')
    button(img, st, wx1 - 40 - 130, by, 130, 'Sign in', 'normal')
    tag(img, st, 'Mock-up 3: password prompt after choosing someone (wrong password, delay running)')
    save(img, 'paper-3-password.png')


def p4_shutdown():
    st = paper()
    img = wallpaper(st['wall'])
    filer(img, st, 150, 120, 760, 420, True)
    iconbar(img, st)
    img.alpha_composite(Image.new('RGBA', img.size, A(hexc('#000000'), 0.28)))
    w, h = 600, 400
    x, y = W / 2.0 - w / 2, 300
    work = window_frame(img, st, x, y, w, h, 'Shut down', True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    warning_badge(img, st, wx0 + 32, wy0 + 26, 44)
    text(img, wx0 + 96, wy0 + 40, 'Other people are signed in', font(st['ui_bold'], 17), st['text'], 'lm')
    text(img, wx0 + 96, wy0 + 66, 'Shutting down closes their programs. Anything they have not', font(st['ui'], 13), st['text2'], 'lm')
    text(img, wx0 + 96, wy0 + 86, 'saved will be lost. You can shut down because you are an administrator.', font(st['ui'], 13), st['text2'], 'lm')
    gy = wy0 + 118
    rr(img, (wx0 + 32, gy, wx1 - 32, gy + 116), 10, fill=hexc('#FFFFFF'))
    ring(img, (wx0 + 32, gy, wx1 - 32, gy + 116), 10, A(hexc('#000000'), 0.08), 1)
    for i, (who, info) in enumerate(((PEOPLE[1], '4 programs, 1 may have unsaved work'), (PEOPLE[2], '2 programs'))):
        yy = gy + 8 + i * 52
        avatar(img, wx0 + 66, yy + 26, 18, who)
        text(img, wx0 + 96, yy + 17, who[1], font(st['ui_med'], 14), st['text'], 'lm')
        text(img, wx0 + 96, yy + 37, info, font(st['ui'], 12), st['text2'], 'lm')
        if i == 0:
            row_sep(img, st, wx0 + 52, yy + 52, (wx1 - wx0) - 104)
    checkbox(img, st, wx0 + 32, gy + 134, True, 'Ask their programs to quit first (they can cancel)')
    by = wy1 - 24 - st['ctl_h']
    button(img, st, wx0 + 32, by, 100, 'Cancel', 'default')
    button(img, st, wx0 + 146, by, 138, 'Switch user…', 'normal')
    button(img, st, wx1 - 32 - 160, by, 160, 'Shut down anyway', 'danger')
    pointer(img, wx1 - 120, by + 8)
    tag(img, st, 'Mock-up 4: shutdown with other people signed in (administrator; others see no red button)')
    save(img, 'paper-4-shutdown.png')


def p5_configure():
    st = paper()
    img = wallpaper(st['wall'])
    iconbar(img, st)
    w, h = 820, 860
    x, y = W / 2.0 - w / 2, 70
    work = window_frame(img, st, x, y, w, h, 'Users', True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    fx, fw = wx0 + 24, (wx1 - wx0) - 48
    lab = font(st['ui'], 13.5)
    # accounts (existing section, shortened)
    gy = wy0 + 36
    group(img, st, fx, gy, fw, 118, 'Accounts')
    f2 = font(st['ui_med'], 12)
    for cx_, t in ((fx + 16, 'User name'), (fx + 170, 'Full name'), (fx + 380, 'Type'), (fx + 520, 'Signed in')):
        text(img, cx_, gy + 18, t, f2, st['text2'], 'lm')
    for i, (n, fn, ty, si) in enumerate((('andy', 'Alex Morgan', 'Administrator', 'Yes, at the screen'), ('sam', 'Sam Taylor', 'Standard', 'Yes'), ('jo', 'Jo Reed', 'Standard', 'No'))):
        yy = gy + 42 + i * 24
        if i == 0:
            rr(img, (fx + 8, yy - 11, fx + fw - 8, yy + 11), 5, fill=A(st['accent'], 0.14))
        for cx_, t in ((fx + 16, n), (fx + 170, fn), (fx + 380, ty), (fx + 520, si)):
            text(img, cx_, yy, t, lab, st['text'], 'lm')
    # the new section
    gy2 = gy + 118 + 44
    gh = 262
    group(img, st, fx, gy2, fw, gh, 'Fast user switching')
    checkbox(img, st, fx + 16, gy2 + 18, True, 'Let several people be signed in at once')
    text(img, fx + 16, gy2 + 62, 'Most people signed in at once', lab, st['text'], 'lm')
    popup(img, st, fx + fw - 16 - 110, gy2 + 62 - st['ctl_h'] / 2, 110, '2')
    text(img, fx + 16, gy2 + 88, 'This machine has 1 GB of memory: 2 is the most it can hold (Pinebook Pro: 4)', font(st['ui'], 12), st['text2'], 'lm')
    row_sep(img, st, fx + 16, gy2 + 104, fw - 16)
    text(img, fx + 16, gy2 + 126, 'Programs of people who are not at the screen', lab, st['text'], 'lm')
    radio(img, st, fx + 32, gy2 + 144, True, 'Keep them running, at low priority')
    radio(img, st, fx + 32, gy2 + 168, False, 'Keep them running as normal')
    radio(img, st, fx + 32, gy2 + 192, False, 'Pause them until the person comes back')
    row_sep(img, st, fx + 16, gy2 + 220, fw - 16)
    checkbox(img, st, fx + 16, gy2 + 232 - 2, True, 'Lock the screen of the person who is leaving')
    # signed in now
    gy3 = gy2 + gh + 44
    group(img, st, fx, gy3, fw, 138, 'Signed in now')
    for cx_, t in ((fx + 16, 'Person'), (fx + 280, 'Since'), (fx + 380, 'Programs'), (fx + 490, 'Memory')):
        text(img, cx_, gy3 + 18, t, f2, st['text2'], 'lm')
    for i, (n, since, progs, mem) in enumerate((('Alex Morgan (at the screen)', '19:40', '11', '312 MB'), ('Sam Taylor', '21:05', '4', '148 MB'))):
        yy = gy3 + 44 + i * 24
        for cx_, t in ((fx + 16, n), (fx + 280, since), (fx + 380, progs), (fx + 490, mem)):
            text(img, cx_, yy, t, lab, st['text'], 'lm')
    button(img, st, fx + fw - 16 - 130, gy3 + 138 - 16 - st['ctl_h'], 130, 'Sign out…', 'normal')
    by = wy1 - 24 - st['ctl_h']
    button(img, st, wx1 - 24 - 96, by, 96, 'Set', 'default')
    button(img, st, wx1 - 24 - 96 - 12 - 96, by, 96, 'Close', 'normal')
    tag(img, st, 'Mock-up 5: Configure, Users: the fast user switching section (new) and who is signed in')
    save(img, 'paper-5-configure-users.png')


# -------------------------------------------------------------- Classic ---
# RISC OS 5.30 look, drawn to the Wimp's greys: work area #DDDDDD, focused
# title #EEEEBB (Wimp colour 12, left as 5.30 has it: Classic defaults stay
# pixel identical), 1 pixel black frames, bevelled buttons.  An approximation
# to check against a board screenshot before anything is built.

G0, G1, G2, G3, G7, CREAM = '#FFFFFF', '#DDDDDD', '#BBBBBB', '#999999', '#000000', '#EEEEBB'


def cfont(s=14, bold=False):
    return font(('noto', 600 if bold else 400), s)


def classic_bg():
    img = wallpaper('slate').filter(ImageFilter.GaussianBlur(2 * SS))
    return img


def c_box(img, b, fill, edge=G7):
    rr(img, b, 0, fill=hexc(edge))
    rr(img, (b[0] + 1, b[1] + 1, b[2] - 1, b[3] - 1), 0, fill=hexc(fill))


def c_button(img, x, y, w, label, default=False, shaded=False, h=30):
    if default:
        rr(img, (x - 3, y - 3, x + w + 3, y + h + 3), 0, fill=hexc('#4C7FDF'))
    c_box(img, (x, y, x + w, y + h), G1)
    rr(img, (x + 1, y + 1, x + w - 1, y + 2), 0, fill=hexc(G0))
    rr(img, (x + 1, y + 1, x + 2, y + h - 1), 0, fill=hexc(G0))
    rr(img, (x + 1, y + h - 2, x + w - 1, y + h - 1), 0, fill=hexc(G3))
    rr(img, (x + w - 2, y + 1, x + w - 1, y + h - 1), 0, fill=hexc(G3))
    text(img, x + w / 2.0, y + h / 2.0 + 1, label, cfont(14), hexc(G3 if shaded else G7), 'mm')


def c_field(img, x, y, w, value='', h=28, dots=0, caret=False):
    c_box(img, (x, y, x + w, y + h), G0)
    text(img, x + 8, y + h / 2.0 + 1, value, cfont(14), hexc(G7), 'lm')
    for i in range(dots):
        rr(img, (x + 8 + i * 12, y + h / 2.0 - 3, x + 14 + i * 12, y + h / 2.0 + 3), 3, fill=hexc(G7))
    if caret:
        cx = x + 8 + dots * 12
        rr(img, (cx, y + 5, cx + 2, y + h - 5), 0, fill=hexc('#FF0000'))


def c_check(img, x, y, on, label):
    c_box(img, (x, y, x + 18, y + 18), G0)
    if on:
        sym(img, 'check', x + 9, y + 9, 15, hexc(G7), 1.8)
    text(img, x + 28, y + 10, label, cfont(14), hexc(G7), 'lm')


def c_radio(img, x, y, on, label):
    rr(img, (x, y, x + 18, y + 18), 9, fill=hexc(G7))
    rr(img, (x + 1, y + 1, x + 17, y + 17), 9, fill=hexc(G0))
    if on:
        rr(img, (x + 5, y + 5, x + 13, y + 13), 4, fill=hexc(G7))
    text(img, x + 28, y + 10, label, cfont(14), hexc(G7), 'lm')


def c_win(img, x, y, w, h, title, focused=True):
    c_box(img, (x, y, x + w, y + h), G1)
    th = 28
    rr(img, (x + 1, y + 1, x + w - 1, y + th), 0, fill=hexc(CREAM if focused else G2))
    rr(img, (x, y + th, x + w, y + th + 1), 0, fill=hexc(G7))
    for bx in (x + 2, x + 30):
        c_box(img, (bx, y + 2, bx + 24, y + th - 1), G1)
    sym(img, 'close', x + 42, y + 14, 14, hexc(G7), 1.2)
    c_box(img, (x + w - 28, y + 2, x + w - 3, y + th - 1), G1)
    text(img, x + w / 2.0, y + 15, title, cfont(14), hexc(G7), 'mm')
    return (x, y + th + 1, x + w, y + h)


def c_menu(img, x, y, title, items, w, hi=None):
    rh = 26
    h = 30 + rh * len(items) + 6
    c_box(img, (x, y, x + w, y + h), G1)
    text(img, x + 12, y + 15, title, cfont(13, True), hexc(G7), 'lm')
    rr(img, (x, y + 28, x + w, y + 29), 0, fill=hexc(G7))
    yy = y + 30
    for i, (lab, sc, fl) in enumerate(items):
        if hi == i:
            rr(img, (x + 1, yy, x + w - 1, yy + rh), 0, fill=hexc(G7))
        col = hexc(G0) if hi == i else hexc(G3 if 's' in fl else G7)
        if 'v' in fl:
            sym(img, 'check', x + 14, yy + rh / 2.0, 14, col, 1.6)
        text(img, x + 26, yy + rh / 2.0 + 1, lab, cfont(14), col, 'lm')
        if sc:
            text(img, x + w - 12, yy + rh / 2.0 + 1, sc, cfont(12), col, 'rm')
        if '>' in fl:
            sym(img, 'chev', x + w - 14, yy + rh / 2.0, 12, col, 1.6)
        yy += rh
    return (x, y, x + w, y + h)


def c_iconbar(img):
    c_box(img, (0, H - 72, W, H), G1)
    rr(img, (0, H - 72, W, H - 71), 0, fill=hexc(G0))
    for i, n in enumerate(('SD card', 'HardDisc4', 'RAM', 'Network', 'Apps')):
        x = 20 + i * 100
        rr(img, (x + 22, H - 62, x + 62, H - 28), 4, fill=hexc(G3))
        text(img, x + 42, H - 12, n, cfont(12), hexc(G7), 'mm')
    rr(img, (W - 90, H - 62, W - 40, H - 14), 24, fill=hexc('#2E9B2E'))   # the cog stands in
    text(img, W - 130, H - 38, '22:12', cfont(14), hexc(G7), 'rm')


def c_desktop():
    img = classic_bg()
    img_ = img
    cw = c_win(img_, 150, 120, 640, 380, 'ADFS::HardDisc4.$', False)
    return img_


def c1_menu():
    img = c_desktop()
    c_iconbar(img)
    items = [('Info', '', '>'), ('Usage', '', ''), ('Hardware', '', '>'), ('Lock screen', '', ''),
             ('Switch user', '', '>'), ('Log off andy', '', ''), ('Shutdown', '', '')]
    mx, my, mw = W - 216, H - 72 - 30 - (30 + 26 * 7 + 6), 200
    c_menu(img, mx, my, 'Task Manager', items, mw, hi=4)
    c_menu(img, mx - 210, my + 30 + 26 * 4 - 30, 'Switch user', [('sam', '(signed in)', ''), ('jo', '', ''), ('Other user…', '', '')], 214, hi=0)
    pointer(img, mx - 120, my + 30 + 26 * 4 + 6)
    tag(img, paper(), 'Classic 1: Switch user in the Task Manager menu (Lock screen and Log off as 5.30-style neighbours)')
    save(img, 'classic-1-switch-menu.png')


def c2_lock():
    img = classic_bg()
    img.alpha_composite(Image.new('RGBA', img.size, A(hexc('#FFFFFF'), 0.0)))
    x, y, w, h = W / 2.0 - 250, 330, 500, 250
    c_win(img, x, y, w, h, 'Screen locked')
    c_box(img, (x + 14, y + 44, x + 134, y + 164), G0)
    rr(img, (x + 40, y + 70, x + 108, y + 138), 34, fill=hexc('#2E9B2E'))
    text(img, x + 160, y + 62, 'riscos', cfont(22), hexc(G7), 'lm')
    text(img, x + 160, y + 86, 'Locked by andy at 22:12.  sam is also signed in.', cfont(12), hexc('#555555'), 'lm')
    text(img, x + 160, y + 124, 'User name', cfont(14), hexc(G7), 'lm')
    c_field(img, x + 240, y + 110, 150, 'sam')
    c_box(img, (x + 396, y + 110, x + 424, y + 138), G1)
    sym(img, 'chev', x + 410, y + 124, 12, hexc(G7), 1.6)
    text(img, x + 160, y + 158, 'Password', cfont(14), hexc(G7), 'lm')
    c_field(img, x + 240, y + 144, 184, dots=6, caret=True)
    c_button(img, x + 270, y + 196, 70, 'Shut down', shaded=False)
    c_button(img, x + 352, y + 196, 72, 'Switch', default=True)
    # the accounts menu, open from the arrow
    c_menu(img, x + 432, y + 100, 'Accounts', [('andy', '(this screen)', 's'), ('sam', '(signed in)', ''), ('jo', '', '')], 190, hi=1)
    tag(img, paper(), 'Classic 2: the log-in window as lock screen, with the accounts menu marking who is signed in')
    save(img, 'classic-2-lock.png')


def c3_shutdown():
    img = c_desktop()
    c_iconbar(img)
    img.alpha_composite(Image.new('RGBA', img.size, A(hexc('#000000'), 0.18)))
    x, y, w, h = W / 2.0 - 280, 340, 560, 300
    c_win(img, x, y, w, h, 'Shutdown')
    rr(img, (x + 24, y + 48, x + 76, y + 100), 26, fill=hexc('#E0A000'))
    text(img, x + 50, y + 75, '!', cfont(30, True), hexc(G7), 'mm')
    text(img, x + 96, y + 62, 'Other people are signed in: sam, jo.', cfont(15, True), hexc(G7), 'lm')
    text(img, x + 96, y + 88, 'Shutting down closes their programs; work they have not saved is lost.', cfont(13), hexc(G7), 'lm')
    text(img, x + 96, y + 112, 'Only an administrator can shut down now, and you are not one.', cfont(13), hexc(G7), 'lm')
    text(img, x + 96, y + 136, 'Ask andy (administrator) to do it, or sign out of your own session.', cfont(13), hexc(G7), 'lm')
    c_button(img, x + 24, y + h - 56, 110, 'Cancel', default=True)
    c_button(img, x + 148, y + h - 56, 130, 'Switch user…')
    c_button(img, x + w - 154, y + h - 56, 130, 'Shut down', shaded=True)
    tag(img, paper(), 'Classic 3: shutdown with other people signed in, for someone who is not an administrator (button shaded)')
    save(img, 'classic-3-shutdown.png')


def c4_configure():
    img = c_desktop()
    c_iconbar(img)
    x, y, w, h = W / 2.0 - 380, 90, 760, 760
    c_win(img, x, y, w, h, 'Users')
    fx = x + 24
    def grp(gx, gy, gw, gh, t):
        c_box(img, (gx, gy, gx + gw, gy + gh), G1, edge=G3)
        rr(img, (gx + 10, gy - 9, gx + 14 + tw(t, cfont(13)) + 6, gy + 9), 0, fill=hexc(G1))
        text(img, gx + 14, gy, t, cfont(13), hexc(G7), 'lm')
    grp(fx, y + 60, w - 48, 110, 'Accounts')
    for i, (a, b, c, d) in enumerate((('andy', 'Alex Morgan', 'Administrator', 'Yes'), ('sam', 'Sam Taylor', 'Standard', 'Yes'), ('jo', 'Jo Reed', 'Standard', 'No'))):
        yy = y + 90 + i * 24
        if i == 0:
            rr(img, (fx + 8, yy - 11, fx + w - 56, yy + 11), 0, fill=hexc(G7))
        col = hexc(G0 if i == 0 else G7)
        for cx_, t in ((fx + 14, a), (fx + 140, b), (fx + 350, c), (fx + 520, d)):
            text(img, cx_, yy, t, cfont(14), col, 'lm')
    gy = y + 210
    grp(fx, gy, w - 48, 262, 'Fast user switching')
    c_check(img, fx + 16, gy + 20, True, 'Let several people be signed in at once')
    text(img, fx + 16, gy + 66, 'Most people signed in at once', cfont(14), hexc(G7), 'lm')
    c_field(img, fx + w - 48 - 110, gy + 52, 70, '2')
    c_box(img, (fx + w - 48 - 36, gy + 52, fx + w - 48 - 8, gy + 80), G1)
    sym(img, 'chev', fx + w - 48 - 22, gy + 66, 12, hexc(G7), 1.6)
    text(img, fx + 16, gy + 96, 'This machine has 1 GB of memory: 2 is the most it can hold', cfont(12), hexc('#444444'), 'lm')
    text(img, fx + 16, gy + 128, 'Programs of people who are not at the screen', cfont(14), hexc(G7), 'lm')
    c_radio(img, fx + 32, gy + 144, True, 'Keep them running, at low priority')
    c_radio(img, fx + 32, gy + 170, False, 'Keep them running as normal')
    c_radio(img, fx + 32, gy + 196, False, 'Pause them until the person comes back')
    c_check(img, fx + 16, gy + 230, True, 'Lock the screen of the person who is leaving')
    gy2 = gy + 262 + 40
    grp(fx, gy2, w - 48, 130, 'Signed in now')
    for i, (a, b, c, d) in enumerate((('andy (at the screen)', '19:40', '11', '312 MB'), ('sam', '21:05', '4', '148 MB'))):
        yy = gy2 + 32 + i * 24
        for cx_, t in ((fx + 14, a), (fx + 240, b), (fx + 340, c), (fx + 440, d)):
            text(img, cx_, yy, t, cfont(14), hexc(G7), 'lm')
    c_button(img, fx + w - 48 - 130, gy2 + 130 - 44, 112, 'Sign out…')
    c_button(img, x + w - 24 - 90, y + h - 52, 90, 'Set', default=True)
    c_button(img, x + w - 24 - 90 - 14 - 90, y + h - 52, 90, 'Close')
    tag(img, paper(), 'Classic 4: Configure, Users, the same section in the 5.30 look')
    save(img, 'classic-4-configure-users.png')


if __name__ == '__main__':
    p1_menu()
    p1b_quick()
    p2_lock()
    p2_lock(dark=True)
    p3_password()
    p4_shutdown()
    p5_configure()
    c1_menu()
    c2_lock()
    c3_shutdown()
    c4_configure()
