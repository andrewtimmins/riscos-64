#!/usr/bin/env python3
"""Mock-ups for Doc/Plans/FilerToolbar.md (tfiler, 10/12/2026).

  python3 mkmockups.py OUTDIR

Drawn with the Paper theme's own pieces (Theme-design-0412/mockup.py, the
library the other Modern mock-ups use), with the focused title bar the
subtle warm tint Andy asked for on 10/12/2026 (light #F8F5E6), plus a
Classic (5.30-style) drawing of the opt-in toolbar.  Nothing here is
built; it is for Andy's approval.
"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "..", "..", "Tools", "build"))
import r64home  # noqa: E402  RISCOS64_HOME, where the design library is kept
LIB = os.environ.get('MOCKLIB') or os.path.join(r64home.home(), 'Theme-design-0412')
sys.path.insert(0, LIB)
from mockup import *            # noqa: F401,F403
from mockup import (L, SS, W, H, STYLES, font, text, tw, rr, ring, shadow, frosted, sym, stroke,
                    draw_icon, put_icon, wallpaper, iconbar, window_frame, hexc, A, pointer,
                    ellipsis, checkbox, radio, button, field, popup, group, menu, FILES)
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)

st = dict(STYLES['A'])
st['title_bg'] = hexc('#F8F5E6')          # subtle warm focused title (Andy, 10/12/2026)
st['title_bg_off'] = hexc('#FAFAFB')
BAR = hexc('#F6F6F8')
OKGREEN = hexc('#2F9E58')


def finish(img, name):
    img = img.resize((W, H), Image.LANCZOS).convert('RGB')
    img.save(os.path.join(OUT, name))
    print('wrote', name)


# ------------------------------------------------------------------ glyphs
def glyph(img, kind, cx, cy, col, s=20, w=1.6):
    l = L(img, cx - s, cy - s, cx + s, cy + s)
    h = s / 2.0
    d = l.d
    wd = max(1, int(round(w * SS)))
    box = lambda a, b, c, e: l.b(cx + a * h, cy + b * h, cx + c * h, cy + e * h)
    if kind == 'up':
        stroke(l, [(cx, cy + h * .8), (cx, cy - h * .75)], w, col)
        stroke(l, [(cx - h * .6, cy - h * .15), (cx, cy - h * .8), (cx + h * .6, cy - h * .15)], w, col)
    elif kind == 'newfolder':
        d.rounded_rectangle(box(-.95, -.6, .95, .75), radius=2 * SS, outline=col, width=wd)
        stroke(l, [(cx - h * .95, cy - h * .35), (cx - h * .3, cy - h * .35), (cx, cy - h * .75)], w, col)
        stroke(l, [(cx, cy - h * .05), (cx, cy + h * .55)], w, col)
        stroke(l, [(cx - h * .3, cy + h * .25), (cx + h * .3, cy + h * .25)], w, col)
    elif kind == 'grid':
        for a in (-.9, .1):
            for b in (-.9, .1):
                d.rounded_rectangle(box(a, b, a + .8, b + .8), radius=1.5 * SS, outline=col, width=wd)
    elif kind == 'small':
        for a in (-.9, .1):
            for b in (-.9, -.1, .7):
                d.rounded_rectangle(box(a, b, a + .8, b + .5), radius=1 * SS, outline=col, width=wd)
    elif kind == 'list':
        for b in (-.7, 0, .7):
            d.ellipse(box(-.95, b - .08, -.75, b + .12), fill=col)
            stroke(l, [(cx - h * .4, cy + h * b), (cx + h * .95, cy + h * b)], w, col)
    elif kind == 'sort':
        stroke(l, [(cx - h * .45, cy - h * .8), (cx - h * .45, cy + h * .8)], w, col)
        stroke(l, [(cx - h * .85, cy + h * .35), (cx - h * .45, cy + h * .8), (cx - h * .05, cy + h * .35)], w, col)
        for i, ln in enumerate((.35, .65, .95)):
            stroke(l, [(cx + h * .15, cy - h * .6 + i * h * .55), (cx + h * (.15 + ln), cy - h * .6 + i * h * .55)], w, col)
    elif kind == 'selectall':
        d.rounded_rectangle(box(-.95, -.95, .95, .95), radius=2.5 * SS, outline=col, width=wd)
        stroke(l, [(cx - h * .5, cy + h * .02), (cx - h * .12, cy + h * .42), (cx + h * .55, cy - h * .4)], w, col)
    elif kind == 'share':
        pts = [(cx - h * .6, cy), (cx + h * .6, cy - h * .6), (cx + h * .6, cy + h * .6)]
        stroke(l, [pts[0], pts[1]], w, col)
        stroke(l, [pts[0], pts[2]], w, col)
        for p in pts:
            d.ellipse(l.b(p[0] - h * .24, p[1] - h * .24, p[0] + h * .24, p[1] + h * .24), fill=col)
    elif kind == 'search':
        r = h * .62
        d.ellipse(l.b(cx - h * .85, cy - h * .85, cx - h * .85 + 2 * r, cy - h * .85 + 2 * r), outline=col, width=wd)
        stroke(l, [(cx + h * .15, cy + h * .15), (cx + h * .9, cy + h * .9)], w, col)
    elif kind == 'terminal':
        d.rounded_rectangle(box(-.98, -.8, .98, .8), radius=2.5 * SS, outline=col, width=wd)
        stroke(l, [(cx - h * .55, cy - h * .3), (cx - h * .15, cy), (cx - h * .55, cy + h * .3)], w, col)
        stroke(l, [(cx + h * .05, cy + h * .35), (cx + h * .5, cy + h * .35)], w, col)
    elif kind == 'props':
        d.ellipse(box(-.95, -.95, .95, .95), outline=col, width=wd)
        d.ellipse(box(-.1, -.55, .12, -.33), fill=col)
        stroke(l, [(cx, cy - h * .1), (cx, cy + h * .5)], w, col)
    elif kind == 'trash':
        stroke(l, [(cx - h * .85, cy - h * .6), (cx + h * .85, cy - h * .6)], w, col)
        stroke(l, [(cx - h * .3, cy - h * .6), (cx - h * .3, cy - h * .9), (cx + h * .3, cy - h * .9), (cx + h * .3, cy - h * .6)], w, col)
        d.rounded_rectangle(box(-.65, -.6, .65, .95), radius=2 * SS, outline=col, width=wd)
        stroke(l, [(cx - h * .2, cy - h * .25), (cx - h * .2, cy + h * .6)], w, col)
        stroke(l, [(cx + h * .2, cy - h * .25), (cx + h * .2, cy + h * .6)], w, col)
    elif kind == 'lock':
        d.rounded_rectangle(box(-.7, -.1, .7, .85), radius=2 * SS, outline=col, width=wd)
        d.arc(box(-.45, -.95, .45, .15), 180, 360, fill=col, width=wd)
    elif kind == 'info':
        glyph_info(l, cx, cy, h, col, w)
    l.done()


def glyph_info(l, cx, cy, h, col, w):
    stroke(l, [(cx, cy - h * .1), (cx, cy + h * .5)], w, col)


def tb_button(img, x, y, kind, state='normal', size=36, dark=False):
    """state: normal, hover, on, off, pressed"""
    col = st['btn_col']
    if state == 'off':
        col = st['text3']
    if state in ('hover', 'pressed'):
        rr(img, (x, y, x + size, y + size), 7, fill=A(hexc('#000000'), 0.07 if state == 'hover' else 0.13))
    if state == 'on':
        rr(img, (x, y, x + size, y + size), 7, fill=A(st['accent'], 0.14))
        col = st['accent']
    glyph(img, kind, x + size / 2.0, y + size / 2.0, col)
    return x + size


def tb_drop(img, x, y, kind, label, w, state='normal', size=36):
    col = st['btn_col']
    if state == 'on':
        rr(img, (x, y, x + w, y + size), 7, fill=A(st['accent'], 0.14))
        col = st['accent']
    elif state == 'hover':
        rr(img, (x, y, x + w, y + size), 7, fill=A(hexc('#000000'), 0.07))
    glyph(img, kind, x + 19, y + size / 2.0, col)
    f = font(st['ui_med'], 13)
    text(img, x + 34, y + size / 2.0 + .5, label, f, st['accent'] if state == 'on' else st['text'], 'lm')
    sym(img, 'chevdown', x + w - 13, y + size / 2.0, 11, st['text2'] if state != 'on' else st['accent'], 1.5)
    return x + w


def tb_sep(img, x, y, size=36):
    rr(img, (x + 5, y + 7, x + 6, y + size - 7), 0, fill=A(hexc('#000000'), 0.11))
    return x + 11


def share_badge(img, cx, cy, r=4.5):
    rr(img, (cx - r - 1.5, cy - r - 1.5, cx + r + 1.5, cy + r + 1.5), r + 2, fill=hexc('#FFFFFF'))
    rr(img, (cx - r, cy - r, cx + r, cy + r), r, fill=OKGREEN)


def tooltip(img, x, y, lines):
    f = font(st['ui'], 12.5)
    fb = font(st['ui_med'], 12.5)
    wmax = max(tw(s, fb if i == 0 else f) for i, s in enumerate(lines)) + 24
    h = 14 + 18 * len(lines)
    box = (x, y, x + wmax, y + h)
    shadow(img, box, 8, 4, 12, 0.18)
    rr(img, box, 8, fill=hexc('#2A2A30'))
    for i, s in enumerate(lines):
        text(img, x + 12, y + 17 + i * 18, s, fb if i == 0 else f, hexc('#FFFFFF') if i == 0 else hexc('#D8D8DE'), 'lm')


def toolbar(img, x, y, w, view='Large icons', sort='Name', share_on=True, open_menu=None, hover=None,
            sel=True):
    """The row: x,y its top-left, w its width.  Returns its bottom."""
    h = 52
    rr(img, (x, y, x + w, y + h), 0, fill=BAR)
    rr(img, (x, y + h - 1, x + w, y + h), 0, fill=st['sep'])
    by = y + 8
    cx = x + 12
    pos = {}

    def b(kind, name, state=None):
        nonlocal cx
        s = state or ('hover' if hover == name else ('off' if (name in ('share', 'props', 'trash') and not sel and name != 'share') else 'normal'))
        pos[name] = (cx, by)
        cx = tb_button(img, cx, by, kind, s) + 2

    b('up', 'up')
    b('newfolder', 'new')
    cx = tb_sep(img, cx, by)
    pos['view'] = (cx, by)
    cx = tb_drop(img, cx, by, 'grid' if view == 'Large icons' else ('small' if view == 'Small icons' else 'list'),
                 view, 138, 'on' if open_menu == 'view' else 'normal') + 4
    pos['sort'] = (cx, by)
    cx = tb_drop(img, cx, by, 'sort', sort, 92, 'on' if open_menu == 'sort' else 'normal') + 2
    cx = tb_sep(img, cx, by)
    b('selectall', 'selall')
    cx = tb_sep(img, cx, by)
    b('share', 'share', 'hover' if hover == 'share' else 'normal')
    if share_on:
        share_badge(img, pos['share'][0] + 28, pos['share'][1] + 9)
    b('search', 'find')
    b('terminal', 'tw')
    cx = tb_sep(img, cx, by)
    b('props', 'props')
    # the right: delete to the Bin
    rx = x + w - 12 - 36
    pos['trash'] = (rx, by)
    tb_button(img, rx, by, 'trash', 'normal')
    return y + h, pos


def filer_window(img, x, y, w, h, mode='Large icons', sel=(3,), toolbar_on=True, open_menu=None,
                 hover=None, sort='Name', sorted_col=None):
    title = 'ADFS::HardDisc4.$.Home'
    work = window_frame(img, st, x, y, w, h, title, True, has_scroll=True, scroll=(0.0, 0.62))
    wx0, wy0, wx1, wy1 = work
    pos = {}
    if toolbar_on:
        wy0, pos = toolbar(img, wx0, wy0, wx1 - wx0, view=mode, sort=sort, hover=hover, open_menu=open_menu)
    f = font(st['ui'], 13)
    names = [('!Boot', 'app:boot'), ('Apps', 'dir'), ('Documents', 'dir'), ('Photos', 'dir'), ('Projects', 'dir'),
             ('Scratch', 'dir'), ('Shared', 'dir'), ('Utilities', 'dir'), ('Notes', 'doc:text'),
             ('Holiday', 'doc:image'), ('Accounts', 'doc:table'), ('Report', 'doc:pdf'), ('Theme', 'doc:music'),
             ('Backup', 'doc:archive'), ('Startup', 'doc:term'), ('Module', 'doc:gear')]
    shared = {'Photos', 'Shared'}
    if mode == 'Large icons':
        cw, ch = 118, 100
        cols = int((wx1 - wx0 - 16) // cw)
        ox = wx0 + (wx1 - wx0 - cols * cw) / 2.0
        for i, (name, kind) in enumerate(names):
            cx = ox + (i % cols) * cw
            cy = wy0 + 14 + (i // cols) * ch
            if cy + ch > wy1:
                break
            isz = 48
            ixy = (cx + (cw - isz) / 2.0, cy + 6)
            s = i in sel
            if s:
                rr(img, (ixy[0] - 6, ixy[1] - 4, ixy[0] + isz + 6, ixy[1] + isz + 4), 8, fill=A(hexc('#000000'), 0.07))
            put_icon(img, draw_icon(st, kind, isz), *ixy)
            if name in shared:
                share_badge(img, ixy[0] + isz - 4, ixy[1] + isz - 6, 6)
                sym(img, 'dot', ixy[0] + isz - 4, ixy[1] + isz - 6, 7, hexc('#FFFFFF'), 1)
            ly = cy + isz + 24
            if s:
                lw = tw(name, f)
                rr(img, (cx + cw / 2.0 - lw / 2 - 7, ly - 10, cx + cw / 2.0 + lw / 2 + 7, ly + 10), 5, fill=st['accent'])
                text(img, cx + cw / 2.0, ly + .5, name, f, hexc('#FFFFFF'), 'mm')
            else:
                text(img, cx + cw / 2.0, ly + .5, name, f, st['text'], 'mm')
    else:
        # full info: name, size, type, access, date
        cols = [('Name', wx0 + 56, 'l'), ('Size', wx0 + 360, 'r'), ('Type', wx0 + 392, 'l'),
                ('Access', wx0 + 560, 'l'), ('Date', wx0 + 700, 'l')]
        fh = font(st['ui_med'], 12)
        yy = wy0 + 6
        text(img, wx0 + 18, yy + 15, '', fh, st['text2'], 'lm')
        for nm, cxp, al in cols:
            lab = nm
            c = st['accent'] if nm == sorted_col else st['text2']
            text(img, cxp if al == 'l' else cxp, yy + 15, lab, fh, c, 'lm' if al == 'l' else 'rm')
            if nm == sorted_col:
                sym(img, 'chevdown', cxp + tw(nm, fh) + 12, yy + 15, 10, st['accent'], 1.4)
        rr(img, (wx0, yy + 30, wx1, yy + 31), 0, fill=st['sep'])
        yy += 36
        rows = [('Apps', 'dir', '', 'Directory', 'WR/r', '02/03/2026 14:08'),
                ('Documents', 'dir', '', 'Directory', 'WR/r', '04/12/2026 09:51'),
                ('Photos', 'dir', '', 'Directory', 'WR/r', '14/08/2026 11:02'),
                ('Projects', 'dir', '', 'Directory', 'WR/', '01/12/2026 17:30'),
                ('Scratch', 'dir', '', 'Directory', 'WR/', '10/12/2026 08:14'),
                ('Shared', 'dir', '', 'Directory', 'WR/wr', '22/11/2026 19:40'),
                ('Utilities', 'dir', '', 'Directory', 'WR/r', '02/03/2026 14:08'),
                ('Accounts', 'doc:table', '48 KB', 'Spreadsheet', 'WR/r', '06/12/2026 12:21'),
                ('Holiday', 'doc:image', '2.9 MB', 'JPEG', 'WR/r', '14/08/2026 10:47'),
                ('Notes', 'doc:text', '3 KB', 'Text', 'WR/', '09/12/2026 21:03'),
                ('Report', 'doc:pdf', '1.1 MB', 'PDF', 'WR/r', '30/11/2026 16:44'),
                ('Theme', 'doc:music', '4.2 MB', 'MP3', 'WR/r', '12/10/2026 18:05')]
        fn = font(st['ui'], 13)
        for i, (nm, kind, sz, ty, ac, dt) in enumerate(rows):
            if yy + 30 > wy1:
                break
            if i == 2:
                rr(img, (wx0 + 8, yy, wx1 - 12, yy + 30), 6, fill=A(hexc('#000000'), 0.07))
            put_icon(img, draw_icon(st, kind, 24), wx0 + 20, yy + 3)
            text(img, wx0 + 56, yy + 15.5, nm, fn, st['text'], 'lm')
            text(img, wx0 + 360, yy + 15.5, sz, fn, st['text2'], 'rm')
            text(img, wx0 + 392, yy + 15.5, ty, fn, st['text2'], 'lm')
            text(img, wx0 + 560, yy + 15.5, ac, fn, st['text2'], 'lm')
            text(img, wx0 + 700, yy + 15.5, dt, fn, st['text2'], 'lm')
            if nm in shared:
                share_badge(img, wx0 + 38, yy + 22, 5)
            yy += 31
    return pos


def desktop(name='paper'):
    img = wallpaper(name)
    return img


def status_hint(img, x, y, w, h, s):
    text(img, x + 18, y + h - 16, s, font(st['ui'], 12), st['text3'], 'lm')


# ----------------------------------------------------------- the mock-ups
FX, FY, FW, FH = 300, 120, 1180, 720


def m1():
    img = desktop()
    pos = filer_window(img, FX, FY, FW, FH, 'Large icons', sel=(3,), hover='share')
    iconbar(img, st)
    sx, sy = pos['share']
    tooltip(img, sx - 10, sy + 44, ['Share', 'Photos is shared by SMB and NFS.', 'Click to change who can use it.'])
    pointer(img, sx + 22, sy + 24)
    finish(img, '1-filer-toolbar-large-icons.png')


def m2():
    img = desktop()
    pos = filer_window(img, FX, FY, FW, FH, 'Full info', sel=(2,), open_menu='sort', sort='Date', sorted_col='Date')
    iconbar(img, st)
    x, y = pos['sort']
    items = [('Name', '', 'o'), ('Type', '', 'o'), ('Size', '', 'o'), ('Date', '', 'o-'),
             ('Reverse order', '', ''), ('Numerical (file2 before file10)', '', '')]
    items[3] = ('Date', '', 'o-')
    # radio dot only on the chosen one: draw with 'o' on Date, none on the rest
    items = [('Name', 'Ctrl+S', ''), ('Type', '', ''), ('Size', '', ''), ('Date', '', 'o-'),
             ('Reverse order', '', 'v'), ('Numerical order', '', '')]
    mb = menu(img, st, x, y + 40, 'Sort by', items, 230, hi=1)
    pointer(img, x + 60, y + 40 + 26 + st['row_h'] * 1.5 + 14)
    finish(img, '2-filer-toolbar-full-info-sort-open.png')


def m3():
    img = desktop()
    pos = filer_window(img, FX, FY, FW, FH, 'Large icons', sel=(3,), open_menu='view')
    iconbar(img, st)
    x, y = pos['view']
    items = [('Large icons', 'Ctrl+F', 'o'), ('Small icons', '', ''), ('Full info', '', '-'),
             ('Show thumbnails', '', 'v'), ('Show toolbar', '', 'v')]
    mb = menu(img, st, x, y + 40, 'View', items, 230, hi=1)
    pointer(img, x + 70, y + 40 + 26 + st['row_h'] * 1.5 + 14)
    finish(img, '3-view-dropdown.png')


def m4():
    img = desktop()
    filer_window(img, FX, FY, FW, FH, 'Large icons', sel=(3,))
    iconbar(img, st)
    mx, my = 650, 330
    main = [('Display', '', '>'), ("File 'Photos'", '', '>'), ('Select all', 'Ctrl+A', ''),
            ('Clear selection', '', ''), ('Undo move', 'Ctrl+Z', 's-'), ('Options', '', '>'),
            ('New directory', '', '>'), ('Set directory', 'Ctrl+W', ''), ('Open parent', 'Backspace', '-'),
            ('Search...', 'F3', ''), ('Open TaskWindow here...', '', '')]
    # the original's order is kept; Undo shows only with the Bin in use
    mb = menu(img, st, mx, my, 'Filer', main, 252, hi=1)
    fx = mb[2] - 4
    sub = [('Copy', '', '>'), ('Rename', 'Ctrl+R', ''), ('Delete', 'Ctrl+K', '-'),
           ('Properties...', 'Alt+Return', ''), ('Sharing', '', '>-'), ('Locked', '', 'v-'),
           ('Count', '', ''), ('Set type', '', '>'), ('Find', '', '>'), ('Stamp', '', ''),
           ('Compress', '', '-'), ('Run as...', '', ''), ('Help', '', '')]
    fy = my + 26 + st['menu_pad'] + st['row_h'] * 1 - 4
    sb = menu(img, st, fx, fy, "File 'Photos'", sub, 232, hi=3)
    # the Sharing submenu, one row down from its parent's row
    ry = fy + st['menu_pad'] + 26 + st['row_h'] * 4 + 9 * 1
    menu(img, st, sb[2] - 4, ry - st['row_h'] - 9 + 6, 'Sharing', [('Share...', '', ''), ('Unshare', '', ''),
                                                              ('File sharing settings...', '', '')], 232, hi=0)
    pointer(img, fx + 70, fy + st['menu_pad'] + 26 + st['row_h'] * 3 + 18)
    finish(img, '4-filer-menu-new.png')


# ---- Properties window -------------------------------------------------

PW, PH = 560, 800


def props_frame(img, x, y, title, tab, mult=False, name='Photos', kind='dir', sub=None):
    work = window_frame(img, st, x, y, PW, PH, title, True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    put_icon(img, draw_icon(st, kind, 56), wx0 + 24, wy0 + 12)
    if tab == 'Sharing':
        pass
    fld_y = wy0 + 18
    field(img, st, wx0 + 96, fld_y, PW - 96 - 28, name, focus=False)
    text(img, wx0 + 98, fld_y + 46, sub or 'Folder  ·  ADFS G on HardDisc4', font(st['ui'], 12.5), st['text2'], 'lm')
    # the tabs: a segmented control
    ty = wy0 + 92
    tabs = ['General', 'Permissions', 'Sharing', 'Details']
    seg_w = PW - 48
    rr(img, (wx0 + 24, ty, wx0 + 24 + seg_w, ty + 34), 9, fill=A(hexc('#000000'), 0.06))
    tw_each = seg_w / 4.0
    for i, t in enumerate(tabs):
        bx = wx0 + 24 + i * tw_each
        if t == tab:
            shadow(img, (bx + 3, ty + 3, bx + tw_each - 3, ty + 31), 7, 1, 2, 0.12)
            rr(img, (bx + 3, ty + 3, bx + tw_each - 3, ty + 31), 7, fill=hexc('#FFFFFF'))
        text(img, bx + tw_each / 2.0, ty + 17.5, t, font(st['ui_med'], 13), st['text'] if t == tab else st['text2'], 'mm')
        if t == 'Sharing' and kind == 'dir' and tab != 'Sharing':
            pass
    # the footer
    fy = wy1 - 64
    rr(img, (wx0, fy, wx1, fy + 1), 0, fill=st['sep'])
    text(img, wx0 + 24, fy + 33, 'Adjust on Set keeps this window open.', font(st['ui'], 12), st['text3'], 'lm')
    button(img, st, wx1 - 24 - 80 - 12 - 84, fy + 18, 84, 'Cancel')
    button(img, st, wx1 - 24 - 80, fy + 18, 80, 'Set', 'default')
    return wx0, ty + 34 + 20, wx1, fy


def row(img, x, y, label, value, vcol=None, w=None, bold=False):
    text(img, x, y, label, font(st['ui'], 13), st['text2'], 'lm')
    text(img, x + 130, y, value, font(st['ui_med'] if bold else st['ui'], 13), vcol or st['text'], 'lm')


def scene_props(name):
    img = desktop()
    filer_window(img, 80, 140, 760, 560, 'Large icons', sel=(3,))
    iconbar(img, st)
    return img


def mp_general():
    img = scene_props('x')
    px, py = 860, 60
    x0, y0, x1, y1 = props_frame(img, px, py, 'Properties: Photos', 'General')
    g = group(img, st, x0 + 24, y0 + 10, PW - 48, 244, None) if False else None
    cx = x0 + 24
    rr(img, (cx - 1, y0 - 1, cx + PW - 47, y0 + 253), 11, fill=st['card_edge'])
    rr(img, (cx, y0, cx + PW - 48, y0 + 252), 10, fill=st['card_bg'])
    yy = y0 + 28
    rows = [('Type', None), ('Size', '1.8 GB  (842 files, 31 folders)'), ('Location', 'ADFS::HardDisc4.$.Home'),
            ('Created', '02/03/2026 14:08'), ('Modified', '14/08/2026 11:02'), ('Accessed', '09/12/2026 18:21')]
    for lab, val in rows:
        text(img, cx + 20, yy, lab, font(st['ui'], 13), st['text2'], 'lm')
        if lab == 'Type':
            popup(img, st, cx + 150, yy - 14, 170, 'Directory (&1000)')
        elif lab == 'Size':
            text(img, cx + 150, yy, val, font(st['ui'], 13), st['text'], 'lm')
            text(img, cx + PW - 48 - 20, yy, 'Recount', font(st['ui_med'], 12.5), st['accent'], 'rm')
        elif lab == 'Location':
            text(img, cx + 150, yy, val, font(st['ui'], 13), st['accent'], 'lm')
        else:
            text(img, cx + 150, yy, val, font(st['ui'], 13), st['text'], 'lm')
        yy += 40
    yy = y0 + 252 + 22
    text(img, cx + 4, yy, 'On this disc', font(st['ui_bold'], 12.5), st['text2'], 'lm')
    rr(img, (cx - 1, yy + 12, cx + PW - 47, yy + 100), 11, fill=st['card_edge'])
    rr(img, (cx, yy + 13, cx + PW - 48, yy + 99), 10, fill=st['card_bg'])
    text(img, cx + 20, yy + 38, 'Disc', font(st['ui'], 13), st['text2'], 'lm')
    text(img, cx + 150, yy + 38, 'HardDisc4  ·  ADFS G  ·  58% free', font(st['ui'], 13), st['text'], 'lm')
    text(img, cx + 20, yy + 76, 'Kept here', font(st['ui'], 13), st['text2'], 'lm')
    text(img, cx + 150, yy + 76, 'Owner, group, mode, three times, extra attributes', font(st['ui'], 13), st['text'], 'lm')
    pointer(img, px + 300, py + 300)
    finish(img, '5-properties-general.png')


def perm_grid(img, cx, y, enabled=True, vals=None, coarse=False):
    """Read / Write / Run for Owner, Group, Others."""
    vals = vals or {'Owner': (1, 1, 0), 'Group': (1, 0, 0), 'Others': (1, 0, 0)}
    fh = font(st['ui_med'], 12.5)
    for i, hd in enumerate(['Read', 'Write', 'Run / open']):
        text(img, cx + 190 + i * 100, y, hd, fh, st['text2'], 'lm')
    yy = y + 30
    for who in ('Owner', 'Group', 'Others'):
        text(img, cx + 20, yy + 9, who, font(st['ui'], 13.5), st['text'], 'lm')
        for i, v in enumerate(vals[who]):
            checkbox(img, st, cx + 190 + i * 100, yy + 1, bool(v), '')
        yy += 36
    return yy


def mp_perm(admin=False):
    img = scene_props('x')
    px, py = 860, 60
    x0, y0, x1, y1 = props_frame(img, px, py, 'Properties: Photos', 'Permissions', sub='Folder  ·  ADFS G on HardDisc4')
    cx = x0 + 24
    cw = PW - 48
    yy = y0
    if admin:
        rr(img, (cx, yy, cx + cw, yy + 40), 8, fill=A(hexc('#D98A12'), 0.12))
        text(img, cx + 14, yy + 20.5, 'You are an administrator: changes here are made with administrator rights.',
             font(st['ui'], 12.5), hexc('#8A5A0A'), 'lm')
        yy += 52
    # owner and group
    ch = 108
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ch + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ch), 10, fill=st['card_bg'])
    text(img, cx + 20, yy + 28, 'Owner', font(st['ui'], 13), st['text2'], 'lm')
    text(img, cx + 20, yy + 76, 'Group', font(st['ui'], 13), st['text2'], 'lm')
    if admin:
        popup(img, st, cx + 150, yy + 14, 190, 'sam')
        popup(img, st, cx + 150, yy + 62, 190, 'users')
        text(img, cx + 352, yy + 28, 'Anyone on the Users page', font(st['ui'], 12), st['text3'], 'lm')
    else:
        # greyed, with the reason
        rr(img, (cx + 150, yy + 14, cx + 340, yy + 42), 6, fill=A(hexc('#000000'), 0.04))
        text(img, cx + 162, yy + 28.5, 'andy  (you)', font(st['ui'], 13.5), st['text3'], 'lm')
        glyph(img, cx + 322, yy + 28, st['text3'], 14, 1.3) if False else None
        text(img, cx + 352, yy + 28, 'Only an administrator can', font(st['ui'], 12), st['text3'], 'lm')
        text(img, cx + 352, yy + 44, 'give it to someone else.', font(st['ui'], 12), st['text3'], 'lm')
        popup(img, st, cx + 150, yy + 62, 190, 'users')
        text(img, cx + 352, yy + 76, 'One of your groups.', font(st['ui'], 12), st['text3'], 'lm')
    yy += ch + 18
    # who may do what
    ch = 236 if admin else 196
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ch + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ch), 10, fill=st['card_bg'])
    perm_grid(img, cx, yy + 24)
    ly = yy + 24 + 30 + 3 * 36 + 4
    rr(img, (cx + 16, ly - 8, cx + cw - 16, ly - 7), 0, fill=st['sep'])
    checkbox(img, st, cx + 20, ly + 6, False, 'Locked: cannot be deleted or overwritten (RISC OS)')
    if admin:
        text(img, cx + 20, ly + 44, 'Special:  Run as owner      Run as group      Sticky (only owners remove)',
             font(st['ui'], 12), st['text3'], 'lm')
    yy += ch + 14
    checkbox(img, st, cx + 4, yy, False, 'Apply to enclosed items')
    text(img, cx + 190, yy + 8, 'Folders and everything in them', font(st['ui'], 12), st['text3'], 'lm')
    yy += 36
    # administrator actions
    ah = 84
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ah + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ah), 10, fill=st['card_bg'])
    text(img, cx + 20, yy + 20, 'Administrator', font(st['ui_bold'], 12.5), st['text2'], 'lm')
    if admin:
        button(img, st, cx + 20, yy + 38, 156, 'Take ownership...')
        button(img, st, cx + 188, yy + 38, 164, 'Reset permissions...')
        text(img, cx + 364, yy + 52, 'Asks first,', font(st['ui'], 12), st['text3'], 'lm')
        text(img, cx + 364, yy + 68, 'shows progress.', font(st['ui'], 12), st['text3'], 'lm')
    else:
        for i, (lab, bw) in enumerate((('Take ownership...', 156), ('Reset permissions...', 164))):
            bx = cx + 20 + i * 168
            rr(img, (bx, yy + 38, bx + bw, yy + 38 + st['ctl_h']), st['ctl_r'], fill=A(hexc('#000000'), 0.04))
            text(img, bx + bw / 2.0, yy + 38 + st['ctl_h'] / 2.0 + .5, lab, font(st['ui_med'], st['body']), st['text3'], 'mm')
        text(img, cx + 364, yy + 52, 'Administrators only.', font(st['ui'], 12), st['text3'], 'lm')
    pointer(img, px + 395, py + 420)
    finish(img, '7-properties-permissions-admin.png' if admin else '6-properties-permissions-user.png')


def toggle(img, x, y, on):
    rr(img, (x, y, x + 40, y + 24), 12, fill=OKGREEN if on else A(hexc('#000000'), 0.18))
    rr(img, (x + (18 if on else 2), y + 2, x + (38 if on else 22), y + 22), 10, fill=hexc('#FFFFFF'))


def mp_sharing():
    img = scene_props('x')
    px, py = 860, 60
    x0, y0, x1, y1 = props_frame(img, px, py, 'Properties: Photos', 'Sharing')
    cx = x0 + 24
    cw = PW - 48
    yy = y0
    ch = 76
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ch + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ch), 10, fill=st['card_bg'])
    toggle(img, cx + 20, yy + 14, True)
    text(img, cx + 72, yy + 26, 'Share this folder', font(st['ui_med'], 13.5), st['text'], 'lm')
    text(img, cx + 20, yy + 54, 'Name', font(st['ui'], 13), st['text2'], 'lm')
    field(img, st, cx + 150, yy + 40, 200, 'Photos')
    yy += ch + 16
    text(img, cx + 4, yy, 'Shared with', font(st['ui_bold'], 12.5), st['text2'], 'lm')
    yy += 12
    ch = 128
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ch + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ch), 10, fill=st['card_bg'])
    for i, (lab, note, on) in enumerate((('RISC OS computers (Access)', 'server on', True),
                                        ('Linux and macOS (NFS)', 'server on', True),
                                        ('Windows, macOS and Linux (SMB)', 'server on', True))):
        checkbox(img, st, cx + 20, yy + 18 + i * 36, on, lab)
        text(img, cx + cw - 20, yy + 27 + i * 36, note, font(st['ui'], 12), OKGREEN, 'rm')
    yy += ch + 16
    text(img, cx + 4, yy, 'Who may use it', font(st['ui_bold'], 12.5), st['text2'], 'lm')
    yy += 12
    ch = 152
    rr(img, (cx - 1, yy - 1, cx + cw + 1, yy + ch + 1), 11, fill=st['card_edge'])
    rr(img, (cx, yy, cx + cw, yy + ch), 10, fill=st['card_bg'])
    radio(img, st, cx + 20, yy + 16, False, 'Everyone on the network')
    radio(img, st, cx + 20, yy + 46, True, 'Only these accounts')
    field(img, st, cx + 150, yy + 72, cw - 170, 'andy, sam')
    radio(img, st, cx + 20, yy + 112, False, 'Only administrators')
    yy += ch + 14
    checkbox(img, st, cx + 4, yy, True, 'Read only: others can look but not change')
    checkbox(img, st, cx + 4, yy + 30, True, 'Listed when computers browse this one')
    yy += 66
    text(img, cx + 4, yy, 'Others reach it as   smb://riscos-pi/Photos    nfs: riscos-pi:/Photos', font(st['ui'], 12), st['text2'], 'lm')
    text(img, cx + 4, yy + 22, 'File sharing settings...', font(st['ui_med'], 12.5), st['accent'], 'lm')
    pointer(img, px + 430, py + 230)
    finish(img, '8-properties-sharing.png')


# ---------------------------------------------------------------- Classic
CW = ["#FFFFFF", "#DDDDDD", "#BBBBBB", "#999999", "#777777", "#555555", "#333333", "#000000",
      "#004499", "#EEEE00", "#00CC00", "#DD0000", "#EEEEBB", "#558800", "#FFBB00", "#00BBFF"]


def classic():
    S = 2
    cw, ch = 1920, 1080
    im = Image.new('RGB', (cw, ch), '#777799')
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf', 22)
    fb = ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf', 22)
    fs = ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf', 19)

    def bevel(x0, y0, x1, y1, fill, out=True):
        d.rectangle([x0, y0, x1, y1], fill=fill)
        hi, lo = (CW[0], CW[4]) if out else (CW[4], CW[0])
        d.line([x0, y0, x1, y0], fill=hi, width=2)
        d.line([x0, y0, x0, y1], fill=hi, width=2)
        d.line([x0, y1, x1, y1], fill=lo, width=2)
        d.line([x1, y0, x1, y1], fill=lo, width=2)

    # backdrop icon bar
    d.rectangle([0, ch - 90, cw, ch], fill=CW[1])
    d.line([0, ch - 90, cw, ch - 90], fill=CW[0], width=2)
    for i, nm in enumerate(['SDCard', 'HardDisc4', 'RAM', 'Network']):
        x = 20 + i * 120
        bevel(x + 26, ch - 80, x + 82, ch - 36, CW[2])
        d.text((x + 54, ch - 20), nm, fill='black', font=fs, anchor='mm')
    x0, y0, x1, y1 = 330, 130, 1450, 790
    tbar = 44
    # title bar
    d.rectangle([x0, y0, x1, y0 + tbar], fill=CW[12], outline=CW[7], width=2)
    for bx in (x0, x0 + tbar):
        bevel(bx, y0, bx + tbar - 2, y0 + tbar, CW[1])
    d.rectangle([x0 + 18, y0 + 14, x0 + 28, y0 + 24], outline='black', width=2)
    d.line([x0 + tbar + 14, y0 + 12, x0 + tbar + 30, y0 + 28], fill='black', width=2)
    d.line([x0 + tbar + 14, y0 + 28, x0 + tbar + 30, y0 + 12], fill='black', width=2)
    d.text(((x0 + x1) // 2, y0 + 22), 'ADFS::HardDisc4.$.Home', fill='black', font=f, anchor='mm')
    bevel(x1 - tbar, y0, x1, y0 + tbar, CW[1])
    bevel(x1 - 2 * tbar, y0, x1 - tbar - 2, y0 + tbar, CW[1])
    # toolbar: grey, bevelled buttons, sprite-like glyphs in 5.30 colours
    ty0 = y0 + tbar
    th = 76
    d.rectangle([x0, ty0, x1 - 40, ty0 + th], fill=CW[1], outline=CW[7], width=2)

    def glyph_c(kind, x, y):
        # 5.30 style: black outline, yellow folders, flat colours, no antialiasing
        if kind == 'up':
            d.polygon([(x + 28, y + 10), (x + 12, y + 28), (x + 22, y + 28), (x + 22, y + 44), (x + 34, y + 44), (x + 34, y + 28), (x + 44, y + 28)], fill=CW[8], outline='black')
        elif kind in ('newfolder', 'dir'):
            d.rectangle([x + 10, y + 18, x + 46, y + 42], fill=CW[9], outline='black', width=2)
            d.rectangle([x + 10, y + 12, x + 24, y + 18], fill=CW[9], outline='black', width=2)
            if kind == 'newfolder':
                d.rectangle([x + 34, y + 8, x + 40, y + 20], fill=CW[10], outline='black')
                d.rectangle([x + 30, y + 12, x + 44, y + 16], fill=CW[10], outline='black')
        elif kind == 'large':
            for a in (10, 30):
                for b in (10, 30):
                    d.rectangle([x + a, y + b, x + a + 14, y + b + 14], fill=CW[9], outline='black')
        elif kind == 'small':
            for a in (10, 30):
                for b in (10, 22, 34):
                    d.rectangle([x + a, y + b, x + a + 14, y + b + 8], fill=CW[9], outline='black')
        elif kind == 'full':
            for b in (12, 24, 36):
                d.rectangle([x + 10, y + b, x + 16, y + b + 6], fill=CW[9], outline='black')
                d.line([x + 22, y + b + 3, x + 46, y + b + 3], fill='black', width=2)
        elif kind == 'sort':
            d.polygon([(x + 16, y + 10), (x + 8, y + 24), (x + 24, y + 24)], fill=CW[8])
            for i, w_ in enumerate((14, 22, 30)):
                d.line([x + 28, y + 14 + i * 9, x + 28 + w_, y + 14 + i * 9], fill='black', width=3)
        elif kind == 'selall':
            d.rectangle([x + 10, y + 10, x + 46, y + 44], outline='black', width=2)
            d.line([x + 18, y + 28, x + 26, y + 36, x + 40, y + 16], fill=CW[10], width=4)
        elif kind == 'share':
            for p in ((14, 28), (40, 14), (40, 42)):
                d.ellipse([x + p[0] - 5, y + p[1] - 5, x + p[0] + 5, y + p[1] + 5], fill=CW[8], outline='black')
            d.line([x + 14, y + 28, x + 40, y + 14], fill='black', width=2)
            d.line([x + 14, y + 28, x + 40, y + 42], fill='black', width=2)
        elif kind == 'find':
            d.ellipse([x + 10, y + 10, x + 32, y + 32], outline='black', width=3, fill=CW[15])
            d.line([x + 30, y + 30, x + 46, y + 46], fill='black', width=4)
        elif kind == 'tw':
            d.rectangle([x + 8, y + 12, x + 48, y + 44], fill='black')
            d.text((x + 28, y + 28), '>_', fill=CW[10], font=fs, anchor='mm')
        elif kind == 'props':
            d.ellipse([x + 9, y + 9, x + 47, y + 47], fill=CW[0], outline='black', width=2)
            d.text((x + 28, y + 28), 'i', fill=CW[8], font=fb, anchor='mm')
        elif kind == 'bin':
            d.rectangle([x + 14, y + 18, x + 42, y + 46], fill=CW[2], outline='black', width=2)
            d.rectangle([x + 10, y + 12, x + 46, y + 18], fill=CW[3], outline='black', width=2)

    x = x0 + 12
    y = ty0 + 10
    cells = [('up', 56), ('newfolder', 56), ('|', 14), ('large', 56), ('small', 56), ('full', 56), ('|', 14),
             ('sort', 56), ('selall', 56), ('|', 14), ('share', 56), ('find', 56), ('tw', 56), ('|', 14), ('props', 56)]
    for k, wd in cells:
        if k == '|':
            d.line([x + 6, y + 4, x + 6, y + 52], fill=CW[3], width=2)
            d.line([x + 8, y + 4, x + 8, y + 52], fill=CW[0], width=2)
            x += wd
            continue
        on = (k == 'large')
        bevel(x, y, x + wd - 4, y + 56, CW[10] if False else (CW[3] if on else CW[1]), out=not on)
        glyph_c(k, x, y)
        x += wd
    bevel(x1 - 40 - 80, y, x1 - 40 - 24, y + 56, CW[1])
    glyph_c('bin', x1 - 40 - 80, y)
    # work area
    wy = ty0 + th
    d.rectangle([x0, wy, x1 - 40, y1], fill=CW[0], outline=CW[7], width=2)
    # scroll bar
    d.rectangle([x1 - 40, ty0, x1, y1 - 40], fill=CW[1], outline=CW[7], width=2)
    d.rectangle([x1 - 34, ty0 + 60, x1 - 6, ty0 + 380], fill=CW[2], outline=CW[7], width=2)
    d.rectangle([x1 - 40, y1 - 40, x1, y1], fill=CW[1], outline=CW[7], width=2)
    names = ['!Boot', 'Apps', 'Documents', 'Photos', 'Projects', 'Scratch', 'Shared', 'Utilities', 'Notes', 'Holiday', 'Accounts', 'Report']
    for i, nm in enumerate(names):
        cxp = x0 + 70 + (i % 7) * 150
        cyp = wy + 60 + (i // 7) * 130
        k = 'dir'
        if nm in ('Notes', 'Holiday', 'Accounts', 'Report'):
            d.rectangle([cxp - 22, cyp - 30, cxp + 22, cyp + 30], fill=CW[0], outline='black', width=2)
            for j in range(4):
                d.line([cxp - 14, cyp - 16 + j * 10, cxp + 14, cyp - 16 + j * 10], fill=CW[4], width=2)
        else:
            d.rectangle([cxp - 34, cyp - 14, cxp + 34, cyp + 26], fill=CW[9], outline='black', width=2)
            d.rectangle([cxp - 34, cyp - 26, cxp - 6, cyp - 14], fill=CW[9], outline='black', width=2)
        sel = nm == 'Photos'
        if sel:
            tw_ = d.textlength(nm, font=f)
            d.rectangle([cxp - tw_ / 2 - 4, cyp + 38, cxp + tw_ / 2 + 4, cyp + 64], fill=CW[7])
        d.text((cxp, cyp + 52), nm, fill='white' if sel else 'black', font=f, anchor='mm')
        if nm in ('Photos', 'Shared'):
            d.ellipse([cxp + 14, cyp + 4, cxp + 32, cyp + 22], fill=CW[10], outline='black', width=2)
    # a note box
    d.text((x0 + 20, y1 + 30), 'Classic: the toolbar is off until switched on (Display > Toolbar, or Configure > Filer). '
           'Menu button menus are unchanged.', fill='white', font=fs, anchor='lm')
    im.save(os.path.join(OUT, '9-classic-toolbar.png'))
    print('wrote 9-classic-toolbar.png')


if __name__ == '__main__':
    m1()
    m2()
    m3()
    m4()
    mp_general()
    mp_perm(False)
    mp_perm(True)
    mp_sharing()
    classic()
