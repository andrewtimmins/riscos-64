#!/usr/bin/env python3
"""Mock-ups for Doc.Plans.RDPServer (tfus1, 11/12/2026).

  python3 rdp_mockup.py [outdir]     default: this script's directory

Drawn with Theme-design-0412/mockup.py's Paper pieces (light, the focused
title back to the original grey #F6F6F8, Andy 10/12/2026) and the Classic
(RISC OS 5.30 look) drawer of FastUserSwitchingMockups/fus_mockup.py.  The
RDP server page follows the VNC server page's layout exactly (Configure
mkres "VNC": stacked groups, a label column, On / Start at boot, Port with
adjusters, Status lines, Default / Cancel / Set), as Andy asked on
11/12/2026.  People, addresses, times and sizes are invented for the
pictures.

  paper-1-rdp-server-page.png     Configure: RDP server (Server, Access, Certificate, Sessions)
  paper-2-lock-remote.png         lock screen listing a remote and a disconnected session
  paper-3-take-over.png           password prompt for a session in use from another computer
  paper-4-switch-menu.png         Task Manager menu: Switch user with remote and disconnected people
  classic-1-rdp-server-page.png   the same page in the 5.30 look
  classic-2-lock.png              Classic log-in window as lock screen: accounts menu with remote states
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
OUTDIR = sys.argv[1] if len(sys.argv) > 1 else HERE
sys.argv = sys.argv[:1]
sys.path.insert(0, os.path.join(HERE, '..', 'FastUserSwitchingMockups'))
import fus_mockup as F                      # noqa: E402  (also puts Theme-design-0412 on the path)
from PIL import Image                       # noqa: E402
from mockup import (W, H, STYLES, hexc, A, font, text, tw, rr, ring, wallpaper, pointer,  # noqa: E402
                    checkbox, radio, button, field, popup, group, row_sep, window_frame, menu,
                    iconbar, filer, sym, dark_of)

PEOPLE = F.PEOPLE


def paper(dark=False):
    st = dict(STYLES['A'])                  # title_bg #F6F6F8: Andy 10/12/2026
    return dark_of(st) if dark else st


def save(img, name):
    os.makedirs(OUTDIR, exist_ok=True)
    img = img.resize((W, H), Image.LANCZOS).convert('RGB')
    p = os.path.join(OUTDIR, name)
    img.save(p)
    print('wrote', p)


def number(img, st, x, y, w, value):
    """The VNC page's port: a field with the up and down adjusters beside it."""
    field(img, st, x, y, w, value)
    for i, k in enumerate(('chev_up', 'chev_dn')):
        bx = x + w + 6 + i * 32
        rr(img, (bx, y, bx + 28, y + st['ctl_h']), st['ctl_r'], fill=st['ctl_bg'])
        ring(img, (bx, y, bx + 28, y + st['ctl_h']), st['ctl_r'], st['ctl_edge'], 1)
        cy = y + st['ctl_h'] / 2.0
        if i == 0:
            text(img, bx + 14, cy + 1, '▲', font(st['ui'], 10), st['text2'], 'mm')
        else:
            text(img, bx + 14, cy + 1, '▼', font(st['ui'], 10), st['text2'], 'mm')


# ---------------------------------------------------------------- Paper ---

def p1_page():
    st = paper()
    img = wallpaper(st['wall'])
    iconbar(img, st)
    w, h = 820, 1000
    x, y = W / 2.0 - w / 2 + 90, 24
    wx0, wy0, wx1, wy1 = window_frame(img, st, x, y, w, h, 'RDP server', True, dialog=True)
    gx, gw = wx0 + 24, (wx1 - wx0) - 48
    LX, FX = gx + 16, gx + 170          # label column, field column (the VNC page's FX)
    lab = font(st['ui'], 13.5)
    small = font(st['ui'], 12)
    # Server
    gy = wy0 + 36
    group(img, st, gx, gy, gw, 170, 'Server')
    checkbox(img, st, FX, gy + 14, True, 'On')
    checkbox(img, st, FX + 150, gy + 14, True, 'Start at boot')
    text(img, LX, gy + 66, 'Port', lab, st['text'], 'lm')
    number(img, st, FX, gy + 66 - st['ctl_h'] / 2, 120, '3389')
    text(img, LX, gy + 108, 'Status', lab, st['text'], 'lm')
    text(img, FX, gy + 108, 'Listening on port 3389.  TLS and Network Level Authentication required.',
         lab, st['text'], 'lm')
    text(img, FX, gy + 140, '2 remote sessions: 1 connected, 1 disconnected (most on this machine: 4)',
         small, st['text2'], 'lm')
    # Access
    gy = gy + 170 + 40
    group(img, st, gx, gy, gw, 210, 'Access')
    text(img, LX, gy + 30, 'Who', lab, st['text'], 'lm')
    radio(img, st, FX, gy + 22, True, 'Administrators and members of "remote"')
    radio(img, st, FX, gy + 50, False, 'Administrators only')
    text(img, FX, gy + 86, 'Members of "remote": sam, jo.  Add people on the Users page.', small,
         st['text2'], 'lm')
    row_sep(img, st, LX, gy + 104, gw - 16)
    text(img, LX, gy + 128, 'From', lab, st['text'], 'lm')
    radio(img, st, FX, gy + 120, False, 'Any address')
    radio(img, st, FX + 160, gy + 120, True, 'Only these')
    text(img, LX, gy + 166, 'Addresses', lab, st['text'], 'lm')
    field(img, st, FX, gy + 166 - st['ctl_h'] / 2, gw - (FX - gx) - 16, '172.16.10.0/24')
    text(img, FX, gy + 194, 'a.b.c.d or a.b.c.d/bits, up to eight', small, st['text2'], 'lm')
    # Certificate
    gy = gy + 210 + 40
    group(img, st, gx, gy, gw, 132, 'Certificate')
    text(img, LX, gy + 26, 'In use', lab, st['text'], 'lm')
    text(img, FX, gy + 26, 'Made by this machine on 11/12/2026, RSA 3072, until 11/12/2028', lab,
         st['text'], 'lm')
    text(img, LX, gy + 56, 'SHA-256', lab, st['text'], 'lm')
    text(img, FX, gy + 56, '4F:A2:91:0C:7E:33:B8:D5:60:1A:  …  :9B:22:E7:4D', font(('mono', 400), 12.5)
         if False else small, st['text'], 'lm')
    text(img, FX, gy + 76, 'Compare this with what the remote desktop program shows the first time.',
         small, st['text2'], 'lm')
    button(img, st, FX, gy + 92, 150, 'New certificate…')
    button(img, st, FX + 162, gy + 92, 110, 'Import…')
    # Sessions
    gy = gy + 132 + 40
    group(img, st, gx, gy, gw, 190, 'Sessions')
    f2 = font(st['ui_med'], 12)
    cols = (LX, LX + 150, LX + 330, LX + 460, LX + 560)
    for cx_, t in zip(cols, ('Person', 'From', 'State', 'Screen', 'Since')):
        text(img, cx_, gy + 18, t, f2, st['text2'], 'lm')
    rows = (('Sam Taylor', '172.16.10.20', 'Connected', '1920 × 1080', '21:05'),
            ('Jo Reed', '172.16.10.31', 'Disconnected', '1280 × 800', '18:40'))
    for i, r in enumerate(rows):
        yy = gy + 46 + i * 28
        if i == 0:
            rr(img, (gx + 8, yy - 13, gx + gw - 8, yy + 13), 5, fill=A(st['accent'], 0.14))
        for cx_, t in zip(cols, r):
            text(img, cx_, yy, t, lab, st['text'], 'lm')
    text(img, LX, gy + 112, 'End disconnected sessions after', lab, st['text'], 'lm')
    popup(img, st, FX + 110, gy + 112 - st['ctl_h'] / 2, 140, 'Never')
    by_ = gy + 190 - 16 - st['ctl_h']
    button(img, st, gx + gw - 16 - 130, by_, 130, 'Sign out…')
    button(img, st, gx + gw - 16 - 130 - 12 - 120, by_, 120, 'Disconnect')
    # buttons, as every page
    by = wy1 - 24 - st['ctl_h']
    button(img, st, wx0 + 24, by, 96, 'Default')
    button(img, st, wx1 - 24 - 96, by, 96, 'Set', 'default')
    button(img, st, wx1 - 24 - 96 - 12 - 96, by, 96, 'Cancel')
    F.tag(img, st, 'Mock-up 1: Configure, RDP server (the VNC server page\'s layout, two groups added)')
    save(img, 'paper-1-rdp-server-page.png')


def p2_lock():
    st = paper()
    img = F.blurred(st, 0.10)
    F.clock(img, st)
    rows = [(PEOPLE[0], 'Signed in at this screen  ·  locked', 'lock'),
            (PEOPLE[1], 'In use from 172.16.10.20', ''),
            (PEOPLE[2], 'Remote, disconnected at 18:40', '')]
    F.lock_card(img, st, W / 2.0 - 390, 400, 780, 420, 'Screen locked', rows, 2, PEOPLE[2],
                'Disconnected: carries on here, as it was left', pw_dots=7, default='Sign in')
    text(img, W / 2.0, 862, 'Remote sessions keep running; only the one you choose comes to this screen.',
         font(st['ui'], 14), hexc('#FFFFFF'), 'mm')
    pointer(img, W / 2.0 + 300, 690)
    F.tag(img, st, 'Mock-up 2: lock screen with a remote session in use and a disconnected one')
    save(img, 'paper-2-lock-remote.png')


def p3_take_over():
    st = paper()
    img = F.blurred(st, 0.14)
    F.clock(img, st)
    w, h = 500, 420
    x, y = W / 2.0 - w / 2, 400
    wx0, wy0, wx1, wy1 = window_frame(img, st, x, y, w, h, 'Switch user', True, dialog=True)
    cx = (wx0 + wx1) / 2.0
    F.avatar(img, cx, wy0 + 52, 36, PEOPLE[1])
    text(img, cx, wy0 + 112, 'Sam Taylor', font(st['ui_bold'], 19), st['text'], 'mm')
    text(img, cx, wy0 + 136, 'This desktop is in use from 172.16.10.20 (remote desktop).',
         font(st['ui'], 12.5), st['text2'], 'mm')
    text(img, cx, wy0 + 156, 'Signing in here moves it to this screen and disconnects that computer.',
         font(st['ui'], 12.5), st['text2'], 'mm')
    fy = wy0 + 186
    field(img, st, wx0 + 40, fy, w - 80, '', focus=True)
    for i in range(6):
        rr(img, (wx0 + 52 + i * 14, fy + 11, wx0 + 60 + i * 14, fy + 19), 4, fill=st['text'])
    text(img, cx, fy + 52, 'Programs stay open.  The window sizes follow this screen.',
         font(st['ui'], 12), st['text2'], 'mm')
    by = wy1 - 24 - st['ctl_h']
    button(img, st, wx0 + 40, by, 110, 'Cancel', 'normal')
    button(img, st, wx1 - 40 - 170, by, 170, 'Move it here', 'default')
    F.tag(img, st, 'Mock-up 3: taking a remote session over at the screen (the remote one is told why)')
    save(img, 'paper-3-take-over.png')


def p4_menu():
    st = paper()
    img = wallpaper(st['wall'])
    filer(img, st, 150, 120, 760, 420, True)
    iconbar(img, st)
    items = [('Info', '', '>'), ('Usage', '', ''), ('Hardware', '', '>-'), ('Lock screen', '', ''),
             ('Switch user', '', '>'), ('Log off andy', '', '-'), ('Shutdown', '', '')]
    mw = 230
    mh = F.menu_height(st, items)
    mx = W - 10 - mw - 14
    my = H - 10 - st['bar_h'] - 12 - mh
    menu(img, st, mx, my, 'Task Manager', items, mw, hi=4)
    sub = [('Sam Taylor', 'remote', ''), ('Jo Reed', 'disconnected', '-'), ('Other user…', '', '')]
    sw = 290
    sy = my + st['menu_pad'] + 26 + 4 * st['row_h'] + 9 - st['menu_pad'] - 26
    menu(img, st, mx - sw + 6, sy - 4, 'Switch user', sub, sw, hi=1)
    pointer(img, mx - sw + 80, sy + 70)
    F.tag(img, st, 'Mock-up 4: Switch user lists remote and disconnected sessions; choosing one moves it here')
    save(img, 'paper-4-switch-menu.png')


# -------------------------------------------------------------- Classic ---

def c1_page():
    img = F.c_desktop()
    F.c_iconbar(img)
    x, y, w, h = W / 2.0 - 380 + 90, 60, 760, 920
    F.c_win(img, x, y, w, h, 'RDP server')
    G7 = hexc(F.G7)
    LX, FX = x + 40, x + 190
    t14 = F.cfont(14)
    t12 = F.cfont(12)

    def grp(gy, gh, t):
        F.c_box(img, (x + 24, gy, x + w - 24, gy + gh), F.G1, edge=F.G3)
        rr(img, (x + 34, gy - 9, x + 38 + tw(t, F.cfont(13)) + 6, gy + 9), 0, fill=hexc(F.G1))
        text(img, x + 38, gy, t, F.cfont(13), G7, 'lm')

    def adj(ax, ay):
        for i, s in enumerate(('▲', '▼')):
            F.c_box(img, (ax + i * 30, ay, ax + i * 30 + 26, ay + 28), F.G1)
            text(img, ax + i * 30 + 13, ay + 15, s, font(('inter', 400), 10), G7, 'mm')

    gy = y + 60
    grp(gy, 160, 'Server')
    F.c_check(img, FX, gy + 18, True, 'On')
    F.c_check(img, FX + 120, gy + 18, True, 'Start at boot')
    text(img, LX, gy + 66, 'Port', t14, G7, 'lm')
    F.c_field(img, FX, gy + 52, 100, '3389')
    adj(FX + 106, gy + 52)
    text(img, LX, gy + 106, 'Status', t14, G7, 'lm')
    text(img, FX, gy + 106, 'Listening on port 3389.  TLS and NLA required.', t14, G7, 'lm')
    text(img, FX, gy + 132, '2 remote sessions: 1 connected, 1 disconnected', t12, hexc('#444444'), 'lm')
    gy += 160 + 36
    grp(gy, 200, 'Access')
    text(img, LX, gy + 28, 'Who', t14, G7, 'lm')
    F.c_radio(img, FX, gy + 18, True, 'Administrators and members of "remote"')
    F.c_radio(img, FX, gy + 46, False, 'Administrators only')
    text(img, FX, gy + 82, 'Members of "remote": sam, jo', t12, hexc('#444444'), 'lm')
    text(img, LX, gy + 116, 'From', t14, G7, 'lm')
    F.c_radio(img, FX, gy + 106, False, 'Any address')
    F.c_radio(img, FX + 150, gy + 106, True, 'Only these')
    text(img, LX, gy + 156, 'Addresses', t14, G7, 'lm')
    F.c_field(img, FX, gy + 142, w - 24 - 24 - (FX - x) - 16 + 24, '172.16.10.0/24')
    text(img, FX, gy + 184, 'a.b.c.d or a.b.c.d/bits, up to eight', t12, hexc('#444444'), 'lm')
    gy += 200 + 36
    grp(gy, 130, 'Certificate')
    text(img, LX, gy + 26, 'In use', t14, G7, 'lm')
    text(img, FX, gy + 26, 'Made by this machine 11/12/2026, RSA 3072', t14, G7, 'lm')
    text(img, LX, gy + 54, 'SHA-256', t14, G7, 'lm')
    text(img, FX, gy + 54, '4F:A2:91:0C:7E:33:B8:D5:60:1A: … :9B:22:E7:4D', t12, G7, 'lm')
    F.c_button(img, FX, gy + 82, 150, 'New certificate…')
    F.c_button(img, FX + 162, gy + 82, 100, 'Import…')
    gy += 130 + 36
    grp(gy, 190, 'Sessions')
    cols = (LX, LX + 140, LX + 300, LX + 430, LX + 540)
    for cx_, t in zip(cols, ('Person', 'From', 'State', 'Screen', 'Since')):
        text(img, cx_, gy + 22, t, F.cfont(13, True), G7, 'lm')
    for i, r in enumerate((('sam', '172.16.10.20', 'Connected', '1920×1080', '21:05'),
                           ('jo', '172.16.10.31', 'Disconnected', '1280×800', '18:40'))):
        yy = gy + 48 + i * 26
        if i == 0:
            rr(img, (x + 32, yy - 12, x + w - 32, yy + 12), 0, fill=G7)
        for cx_, t in zip(cols, r):
            text(img, cx_, yy, t, t14, hexc(F.G0 if i == 0 else F.G7), 'lm')
    text(img, LX, gy + 116, 'End disconnected sessions after', t14, G7, 'lm')
    F.c_field(img, LX + 250, gy + 102, 110, 'Never')
    F.c_box(img, (LX + 364, gy + 102, LX + 392, gy + 130), F.G1)
    sym(img, 'chev', LX + 378, gy + 116, 12, G7, 1.6)
    F.c_button(img, x + w - 40 - 120, gy + 146, 120, 'Sign out…')
    F.c_button(img, x + w - 40 - 120 - 12 - 120, gy + 146, 120, 'Disconnect')
    by = y + h - 52
    F.c_button(img, x + 24, by, 90, 'Default')
    F.c_button(img, x + w - 24 - 90, by, 90, 'Set', default=True)
    F.c_button(img, x + w - 24 - 90 - 14 - 90, by, 90, 'Cancel')
    F.tag(img, paper(), 'Classic 1: Configure, RDP server, in the 5.30 look (same layout)')
    save(img, 'classic-1-rdp-server-page.png')


def c2_lock():
    img = F.classic_bg()
    x, y, w, h = W / 2.0 - 250, 330, 500, 250
    F.c_win(img, x, y, w, h, 'Screen locked')
    G7 = hexc(F.G7)
    F.c_box(img, (x + 14, y + 44, x + 134, y + 164), F.G0)
    rr(img, (x + 40, y + 70, x + 108, y + 138), 34, fill=hexc('#2E9B2E'))
    text(img, x + 160, y + 62, 'riscos', F.cfont(22), G7, 'lm')
    text(img, x + 160, y + 86, 'sam is in use from 172.16.10.20: signing in here moves it.', F.cfont(12),
         hexc('#555555'), 'lm')
    text(img, x + 160, y + 124, 'User name', F.cfont(14), G7, 'lm')
    F.c_field(img, x + 240, y + 110, 150, 'sam')
    F.c_box(img, (x + 396, y + 110, x + 424, y + 138), F.G1)
    sym(img, 'chev', x + 410, y + 124, 12, G7, 1.6)
    text(img, x + 160, y + 158, 'Password', F.cfont(14), G7, 'lm')
    F.c_field(img, x + 240, y + 144, 184, dots=6, caret=True)
    F.c_button(img, x + 270, y + 196, 70, 'Shut down')
    F.c_button(img, x + 352, y + 196, 72, 'Switch', default=True)
    F.c_menu(img, x + 432, y + 100, 'Accounts',
             [('andy', '(this screen)', 's'), ('sam', '(remote)', ''), ('jo', '(disconnected)', '')], 220, hi=1)
    F.tag(img, paper(), 'Classic 2: the log-in window as lock screen; the accounts menu says who is remote')
    save(img, 'classic-2-lock.png')


if __name__ == '__main__':
    p1_page()
    p2_lock()
    p3_take_over()
    p4_menu()
    c1_page()
    c2_lock()
