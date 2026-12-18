#!/usr/bin/env python3
"""Mock-ups for Doc.Plans.DevTools (tdevtools, 07/12/2026): the throwback
flow, the native text and code editor, and the template editor, drawn in
the Paper style with Theme-design-0412's mockup.py pieces.

  python3 devtools_mockup.py [output directory]

MOCKUP_DIR names the directory holding mockup.py and its fonts (default
Theme-design-0412 in RISCOS64_HOME, Tools/build/home.sh); the output directory defaults to
its devtools subdirectory.

Every shape is drawn here: no vendor artwork and no screenshots of other
products.  Fonts: Inter (OFL 1.1, from mockup.py's fonts directory) for
the interface and DejaVu Sans Mono (Bitstream Vera/DejaVu licence, from
the host) for code.  The C file, names and figures are made up for the
picture; nothing in them was measured on a board.
"""
import os
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "..", "..", "Tools", "build"))
import r64home  # noqa: E402  RISCOS64_HOME, where the design library is kept
THEME = os.environ.get('MOCKUP_DIR') or os.path.join(r64home.home(), 'Theme-design-0412')
sys.path.insert(0, THEME)
import mockup as M                      # noqa: E402
from mockup import (L, SS, W, H, STYLES, font, text, tw, rr, ring, shadow, frosted, sym,   # noqa: E402
                    draw_icon, put_icon, wallpaper, window_frame, hexc, A, pointer, ellipsis,
                    checkbox, button, field, popup, menu, radio, stroke, Icon, lighten, darken,
                    warning_badge)
from PIL import Image, ImageFont        # noqa: E402

st = STYLES['A']
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(THEME, 'devtools')
WHITE = hexc('#FFFFFF')
DANGER = st['danger']
AMBER = hexc('#E8A10C')
GREEN = hexc('#2E9D57')
TOOLBAR_BG = hexc('#F6F6F8')
TABSTRIP_BG = hexc('#EDEDF0')

# ------------------------------------------------------------- fonts ---

_mf = {}


def mono(size, w='r'):
    key = (size, w)
    if key not in _mf:
        name = {'r': 'DejaVuSansMono', 'b': 'DejaVuSansMono-Bold', 'i': 'DejaVuSansMono-Oblique'}[w]
        _mf[key] = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/%s.ttf' % name, int(round(size * SS)))
    return _mf[key]


UI = lambda s: font(st['ui'], s)          # noqa: E731
UIM = lambda s: font(st['ui_med'], s)     # noqa: E731
UIB = lambda s: font(st['ui_bold'], s)    # noqa: E731


# ------------------------------------------------- new app icons ---

def g_code(ic):
    w = hexc('#FFFFFF')
    ic.line([(19, 16), (12, 24), (19, 32)], 3, w)
    ic.line([(29, 16), (36, 24), (29, 32)], 3, w)
    ic.line([(26, 13), (22, 35)], 2.6, A(w, 0.8))


def g_hammer(ic):
    w = hexc('#FFFFFF')
    ic.line([(15, 35), (27, 23)], 4, w)
    c = (30.5, 17.5)
    u, v = (0.707, 0.707), (0.707, -0.707)
    pts = [(c[0] + a * 9 * u[0] + b * 3.8 * v[0], c[1] + a * 9 * u[1] + b * 3.8 * v[1])
           for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    ic.poly(pts, w)


def g_window(ic):
    w = hexc('#FFFFFF')
    ic.rrect(10, 12, 38, 36, 3.5, w)
    ic.rrect(12.5, 18, 35.5, 33.5, 1.5, hexc('#2F7BE0'))
    ic.rrect(15, 21, 26, 25, 1, w)
    ic.rrect(15, 27.5, 32, 31, 1, A(w, 0.75))
    ic.ellipse(13, 13.6, 16, 16.6, hexc('#2F7BE0'))


M.APPS['compiler'] = (hexc('#5A6577'), hexc('#2C333F'), g_hammer)
M.APPS['codeedit'] = (hexc('#FFB54C'), hexc('#F08A24'), g_code)
M.APPS['templates'] = (hexc('#62B4FF'), hexc('#2564D8'), g_window)


# --------------------------------------------------- extra glyphs ---

def magnifier(img, cx, cy, s, col, w=1.6):
    r = s * 0.34
    M.ring(img, (cx - s / 2 + 1, cy - s / 2 + 1, cx - s / 2 + 1 + 2 * r, cy - s / 2 + 1 + 2 * r), r, col, w)
    l = L(img, cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2)
    a = (cx - s / 2 + 1 + 2 * r * 0.85, cy - s / 2 + 1 + 2 * r * 0.85)
    l.d.line([l.p(*a), l.p(cx + s / 2 - 1, cy + s / 2 - 1)], fill=col, width=int(round(w * SS)))
    l.done()


def glyph2(img, kind, cx, cy, s, col, w=1.5):
    """toolbar symbols, monoline, s across."""
    import math
    l = L(img, cx - s, cy - s, cx + s, cy + s)
    h = s / 2.0
    if kind in ('undo', 'redo'):
        r = h * 0.62
        ccx, ccy = cx, cy + h * 0.3
        l.d.arc(l.b(ccx - r, ccy - r, ccx + r, ccy + r), 180, 360, fill=col, width=int(round(w * SS)))
        ex = ccx - r if kind == 'undo' else ccx + r
        stroke(l, [(ex - h * 0.36, ccy - h * 0.3), (ex, ccy + h * 0.1), (ex + h * 0.36, ccy - h * 0.3)], w, col)
    elif kind == 'hammer':
        M.srr(l.d, l.b(cx - h * 0.75, cy - h * 0.85, cx + h * 0.55, cy - h * 0.3), 1.5 * SS, fill=col)
        stroke(l, [(cx - h * 0.1, cy - h * 0.3), (cx - h * 0.1, cy + h * 0.9)], w * 1.4, col)
    elif kind == 'play':
        l.d.polygon([l.p(cx - h * 0.45, cy - h * 0.7), l.p(cx + h * 0.7, cy), l.p(cx - h * 0.45, cy + h * 0.7)], fill=col)
    elif kind == 'plus':
        stroke(l, [(cx - h * 0.6, cy), (cx + h * 0.6, cy)], w, col)
        stroke(l, [(cx, cy - h * 0.6), (cx, cy + h * 0.6)], w, col)
    elif kind == 'up':
        stroke(l, [(cx - h * 0.55, cy + h * 0.25), (cx, cy - h * 0.3), (cx + h * 0.55, cy + h * 0.25)], w, col)
    elif kind == 'down':
        stroke(l, [(cx - h * 0.55, cy - h * 0.25), (cx, cy + h * 0.3), (cx + h * 0.55, cy - h * 0.25)], w, col)
    elif kind == 'wrap':
        stroke(l, [(cx - h * 0.8, cy - h * 0.55), (cx + h * 0.8, cy - h * 0.55)], w, col)
        stroke(l, [(cx - h * 0.8, cy), (cx + h * 0.45, cy), (cx + h * 0.8, cy + h * 0.2), (cx + h * 0.45, cy + h * 0.55),
                   (cx - h * 0.05, cy + h * 0.55)], w, col)
        stroke(l, [(cx + h * 0.15, cy + h * 0.32), (cx - h * 0.08, cy + h * 0.55), (cx + h * 0.15, cy + h * 0.78)], w, col)
    elif kind == 'split':
        l.d.rounded_rectangle(l.b(cx - h * 0.85, cy - h * 0.7, cx + h * 0.85, cy + h * 0.7), radius=2 * SS,
                              outline=col, width=int(round(w * SS)))
        stroke(l, [(cx, cy - h * 0.7), (cx, cy + h * 0.7)], w, col)
    elif kind == 'align':      # align left edges
        stroke(l, [(cx - h * 0.8, cy - h * 0.85), (cx - h * 0.8, cy + h * 0.85)], w, col)
        M.srr(l.d, l.b(cx - h * 0.55, cy - h * 0.6, cx + h * 0.6, cy - h * 0.15), 1 * SS, fill=col)
        M.srr(l.d, l.b(cx - h * 0.55, cy + h * 0.15, cx + h * 0.15, cy + h * 0.6), 1 * SS, fill=col)
    elif kind == 'alignc':
        stroke(l, [(cx, cy - h * 0.85), (cx, cy + h * 0.85)], w * 0.8, col)
        M.srr(l.d, l.b(cx - h * 0.7, cy - h * 0.6, cx + h * 0.7, cy - h * 0.15), 1 * SS, fill=col)
        M.srr(l.d, l.b(cx - h * 0.4, cy + h * 0.15, cx + h * 0.4, cy + h * 0.6), 1 * SS, fill=col)
    elif kind == 'alignt':
        stroke(l, [(cx - h * 0.85, cy - h * 0.8), (cx + h * 0.85, cy - h * 0.8)], w, col)
        M.srr(l.d, l.b(cx - h * 0.6, cy - h * 0.55, cx - h * 0.15, cy + h * 0.6), 1 * SS, fill=col)
        M.srr(l.d, l.b(cx + h * 0.15, cy - h * 0.55, cx + h * 0.6, cy + h * 0.15), 1 * SS, fill=col)
    elif kind == 'dist':
        for xx in (-0.7, 0.0, 0.7):
            l.d.rounded_rectangle(l.b(cx + h * xx - h * 0.18, cy - h * 0.55, cx + h * xx + h * 0.18, cy + h * 0.55),
                                  radius=1 * SS, fill=col)
    elif kind == 'grid':
        for i in range(3):
            for j in range(3):
                x = cx - h * 0.6 + i * h * 0.6
                y = cy - h * 0.6 + j * h * 0.6
                l.d.ellipse(l.b(x - 1.3, y - 1.3, x + 1.3, y + 1.3), fill=col)
    elif kind == 'info':
        l.d.ellipse(l.b(cx - h, cy - h, cx + h, cy + h), fill=col)
    l.done()


def sev_icon(img, kind, cx, cy, s=16):
    if kind == 'error':
        rr(img, (cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2), s / 2, fill=DANGER)
        sym(img, 'close', cx, cy, s * 0.72, WHITE, 1.6)
    elif kind == 'warning':
        warning_badge(img, st, cx - s / 2 - 1, cy - s / 2 - 1, s + 2)
    else:
        rr(img, (cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2), s / 2, fill=st['accent'])
        rr(img, (cx - 1, cy - 1, cx + 1, cy + 4), 1, fill=WHITE)
        rr(img, (cx - 1, cy - 5, cx + 1, cy - 3), 1, fill=WHITE)


def badge(img, n, cx, cy):
    """a numbered step marker for the flow picture."""
    shadow(img, (cx - 14, cy - 14, cx + 14, cy + 14), 14, 2, 6, 0.25)
    rr(img, (cx - 14, cy - 14, cx + 14, cy + 14), 14, fill=hexc('#E5489A'))
    ring(img, (cx - 14, cy - 14, cx + 14, cy + 14), 14, WHITE, 2)
    text(img, cx, cy + 0.5, str(n), UIB(14), WHITE, 'mm')


# -------------------------------------------------------- the icon bar ---

def devbar(img, apps=('edit', 'compiler', 'templates')):
    """the floating Paper icon bar as the board shows it: devices on the
    left with their names, applications on the right with none (Andy,
    04/12), then the status symbols and the clock."""
    hgt = st['bar_h']
    f = UI(st['small'])
    box = (10, H - hgt - 10, W - 10, H - 10)
    shadow(img, box, 18, 6, 24, 0.16)
    frosted(img, box, 18, st['bar_bg'], blur=30)
    ring(img, box, 18, st['bar_edge'], 1)
    ring(img, (box[0] - 1, box[1] - 1, box[2] + 1, box[3] + 1), 19, A(hexc('#000000'), 0.08), 1)
    y0 = box[1]
    x = box[0] + 16
    for name, kind in (('SD card', 'dev:sd'), ('HardDisc4', 'dev:disc'), ('Apps', 'app:store'),
                       ('Network', 'dev:net')):
        cw = max(64, tw(name, f) + 16)
        put_icon(img, draw_icon(st, kind, 36), x + (cw - 36) / 2.0, y0 + 6)
        text(img, x + cw / 2.0, y0 + hgt - 12, name, f, st['bar_text'], 'mm')
        x += cw + 4
    xr = box[2] - 18
    cy = y0 + hgt / 2.0
    cf = UIM(st['body'])
    text(img, xr, cy, '14:32', cf, st['bar_text'], 'rm')
    xr -= tw('14:32', cf) + 18
    for k in ('vol', 'bt', 'wifi'):
        sym(img, k, xr - 10, cy, 20, st['bar_sym'], 1.7)
        xr -= 34
    xr -= 6
    rr(img, (xr, cy - 14, xr + 1, cy + 14), 0, fill=A(st['bar_text'], 0.18))
    xr -= 20
    for name in reversed(apps):
        put_icon(img, draw_icon(st, 'app:' + name, 36), xr - 40, cy - 18)
        xr -= 52
    magnifier(img, xr - 18, cy, 22, st['bar_sym'], 2.0)


# ------------------------------------------------------------- C source ---

C_FILE = r'''/* main.c: Clock, a small Wimp task that shows the time */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "oslib/wimp.h"
#include "oslib/font.h"
#include "prefs.h"

#define POLL_MASK   (wimp_MASK_NULL | wimp_MASK_LEAVING)
#define FONT_SIZE   (24 * 16)   /* 24 point, in 1/16 point */

static int        quit;
static wimp_w     main_w;
static font_f     clock_font;
static char       now[16];

/* the time, formatted as the preferences ask */
static void update_time(void)
{
    time_t t = time(NULL);
    const char *fmt = prefs.show_seconds ? "%H:%M:%S" : "%H:%M";

    strftime(now, sizeof now, fmt, localtime(&t));
}

static void redraw(wimp_draw *d)
{
    osbool more = wimp_redraw_window(d);

    while (more) {
        int x = d->box.x0 - d->xscroll + 24;
        int y = d->box.y1 - d->yscroll - 64;

        font_paint(clock_font, now, font_OS_UNITS, x, y, NULL, NULL, 0);
        more = wimp_get_rectangle(d);
    }
}

static void open_clock(void)
{
    wimp_window_state state;

    state.w = main_w;
    wimp_get_window_state(&state);
    state.next = wimp_TOP;
    wimp_open_window((wimp_open *) &stat);
}

int main(void)
{
    wimp_block block;

    wimp_initialise(wimp_VERSION_RO3, "Clock", NULL, NULL);
    prefs_load("Choices:Clock.Prefs");
    clock_font = font_find_font(prefs.face_name, FONT_SIZE, FONT_SIZE,
                                0, 0, NULL, NULL);
    main_w = load_window("main", 1);
    update_time();
    open_clock();

    while (!quit) {
        switch (wimp_poll(POLL_MASK, &block, NULL)) {
        case wimp_REDRAW_WINDOW_REQUEST:
            redraw(&block.redraw);
            break;
        case wimp_OPEN_WINDOW_REQUEST:
            wimp_open_window(&block.open);
            break;
        case wimp_CLOSE_WINDOW_REQUEST:
            quit = TRUE;
            break;
        case wimp_USER_MESSAGE:
        case wimp_USER_MESSAGE_RECORDED:
            if (block.message.action == message_QUIT)
                quit = TRUE;
            break;
        }
    }
    wimp_close_down(0);
    return 0;
}
'''.split('\n')

ERR1 = 47      # 'stat' undeclared
ERR2 = 58      # too many arguments to load_window
ERR1_COL = C_FILE[ERR1 - 1].index('stat)') + 1
ERR2_COL = C_FILE[ERR2 - 1].index('load_window') + 1

CODE = dict(kw=hexc('#8E3FC7'), type=hexc('#0B7A8C'), str=hexc('#B4441C'), com=hexc('#7D8590'),
            num=hexc('#1F66D1'), const=hexc('#1F66D1'), pre=hexc('#B5650D'), fn=hexc('#2953A6'),
            plain=hexc('#1D1D21'), punct=hexc('#55555C'))
KW = set('if else while for do switch case break continue return goto default sizeof typedef struct union '
         'enum static const extern volatile inline'.split())
TYPES = set('int char void unsigned signed long short float double bool size_t time_t osbool font_f wimp_w '
            'wimp_i wimp_block wimp_draw wimp_window_state wimp_open'.split())
TOK = re.compile(r'(//.*$)|(/\*.*?(?:\*/|$))|("(?:[^"\\]|\\.)*")|(\'(?:[^\'\\]|\\.)*\')|'
                 r'(\b0x[0-9A-Fa-f]+\b|\b\d+\b)|([A-Za-z_]\w*)|(\s+)|(.)')


def c_tokens(line, in_com=False):
    """(col, text, kind) for one line of C, and whether a comment is open."""
    out = []
    i = 0
    if in_com:
        e = line.find('*/')
        if e < 0:
            return [(0, line, 'com')], True
        out.append((0, line[:e + 2], 'com'))
        i = e + 2
    s = line.lstrip()
    if s.startswith('#') and i == 0:
        m = re.match(r'(\s*#\s*\w+)(.*)$', line)
        out.append((0, m.group(1), 'pre'))
        rest = m.group(2)
        off = len(m.group(1))
        mm = re.search(r'(<[^>]*>|"[^"]*")', rest)
        if mm and m.group(1).strip() == '#include':
            out.append((off + mm.start(), mm.group(1), 'str'))
            return out, False
        line_rest_tokens, st_ = c_tokens(' ' * off + rest, False)
        return out + [t for t in line_rest_tokens if t[0] >= off], st_
    for m in TOK.finditer(line, i):
        g = m.lastindex
        t = m.group(0)
        c = m.start()
        if g == 1:
            out.append((c, t, 'com'))
        elif g == 2:
            out.append((c, t, 'com'))
            if not t.endswith('*/') or len(t) < 4:
                return out, True
        elif g in (3, 4):
            out.append((c, t, 'str'))
        elif g == 5:
            out.append((c, t, 'num'))
        elif g == 6:
            if t in KW:
                k = 'kw'
            elif t in TYPES:
                k = 'type'
            elif re.match(r'^[a-z]+_[A-Z][A-Z0-9_]*$', t) or re.match(r'^[A-Z][A-Z0-9_]+$', t):
                k = 'const'
            elif line[m.end():].lstrip().startswith('('):
                k = 'fn'
            else:
                k = 'plain'
            out.append((c, t, k))
        elif g == 7:
            pass
        else:
            out.append((c, t, 'punct'))
    return out, False


def comment_state_before(n):
    s = False
    for i in range(n - 1):
        s = c_tokens(C_FILE[i], s)[1]
    return s


# --------------------------------------------------------- the editor ---

def tb_btn(img, x, cy, kind, label=None, w=None, primary=False, on=False):
    """a toolbar button: a symbol, a symbol and a label, or a label."""
    f = UIM(13)
    if w is None:
        w = 32 if label is None else (34 + tw(label, f) + (0 if kind else -14))
    box = (x, cy - 15, x + w, cy + 15)
    col = st['text2']
    if primary:
        shadow(img, box, 7, 1, 2, 0.14)
        rr(img, box, 7, fill=st['accent'])
        col = WHITE
    elif on:
        rr(img, box, 7, fill=A(st['accent'], 0.14))
        col = st['accent']
    if kind:
        gx = x + 16
        if kind == 'find':
            magnifier(img, gx, cy, 15, col, 1.6)
        else:
            glyph2(img, kind, gx, cy, 16, col, 1.6)
    if label:
        text(img, x + (30 if kind else 12), cy + 0.5, label, f, col if (primary or on) else st['text'], 'lm')
    return x + w


def tb_sep(img, x, cy):
    rr(img, (x, cy - 11, x + 1, cy + 11), 0, fill=st['sep'])
    return x + 1


def status_bar(img, x0, y0, x1, left, right, h=28):
    rr(img, (x0, y0, x1, y0 + h), 0, fill=TOOLBAR_BG)
    rr(img, (x0, y0, x1, y0 + 1), 0, fill=st['sep'])
    f = UI(12)
    x = x0 + 14
    for t in left:
        text(img, x, y0 + h / 2 + 0.5, t, f, st['text2'], 'lm')
        x += tw(t, f) + 22
    x = x1 - 14
    for i, t in enumerate(reversed(right)):
        text(img, x, y0 + h / 2 + 0.5, t, f, st['text2'], 'rm')
        x -= tw(t, f) + 11
        if i < len(right) - 1:
            rr(img, (x - 1, y0 + 8, x, y0 + h - 8), 0, fill=A(hexc('#000000'), 0.12))
            x -= 11


def tabs_strip(img, x0, y0, x1, tabs, active, h=36):
    """tabs: (name, icon kind, modified)."""
    rr(img, (x0, y0, x1, y0 + h), 0, fill=TABSTRIP_BG)
    rr(img, (x0, y0 + h - 1, x1, y0 + h), 0, fill=st['sep'])
    f = UI(13)
    fb = UIM(13)
    x = x0 + 6
    for i, (name, kind, mod) in enumerate(tabs):
        w = tw(name, fb) + 66
        if i == active:
            rr(img, (x, y0 + 5, x + w, y0 + h + 4), 7, fill=st['content'])
            ring(img, (x, y0 + 5, x + w, y0 + h + 6), 7, st['sep'])
            rr(img, (x + 1, y0 + h - 1, x + w - 1, y0 + h + 2), 0, fill=st['content'])
            rr(img, (x + 10, y0 + 5, x + w - 10, y0 + 7), 1, fill=st['accent'])
        put_icon(img, draw_icon(st, kind, 18), x + 10, y0 + 5 + (h - 5) / 2 - 9)
        text(img, x + 34, y0 + 5 + (h - 5) / 2 + 0.5, name, fb if i == active else f,
             st['text'] if i == active else st['text2'], 'lm')
        cx = x + w - 17
        cy = y0 + 5 + (h - 5) / 2
        if mod:
            rr(img, (cx - 4, cy - 4, cx + 4, cy + 4), 4, fill=st['text2'])
        else:
            sym(img, 'close', cx, cy, 10, st['text3'], 1.4)
        x += w + 4
    glyph2(img, 'plus', x + 16, y0 + h / 2 + 2, 14, st['text2'], 1.5)


def squiggle(img, x0, x1, y, col):
    l = L(img, x0, y - 3, x1, y + 3)
    pts = []
    x = x0
    k = 0
    while x <= x1:
        pts.append((x, y + (1.6 if k % 2 else -1.6)))
        x += 2.5
        k += 1
    stroke(l, pts, 1.1, col)
    l.done()


def editor(img, x, y, w, h, title, tabs, active, rows, dev=True, cursor=None, hl=None, matches=(),
           cur_match=None, output=None, findbar=None, status=None, focused=True, toolbar=None,
           changed=(), prose=None, diag_marks=None):
    """the editor's window.  rows: list of dicts n (line number), t (text),
    fold ('open'/'closed'/None), annot ((kind, text) or None)."""
    work = window_frame(img, st, x, y, w, h, title, focused)
    wx0, wy0, wx1, wy1 = work
    # toolbar
    tbh = 46
    rr(img, (wx0, wy0, wx1, wy0 + tbh), 0, fill=TOOLBAR_BG)
    cy = wy0 + tbh / 2
    xx = wx0 + 12
    # the file's own icon: drag it to save, as RISC OS saves
    rr(img, (xx, cy - 16, xx + 34, cy + 16), 8, fill=A(hexc('#000000'), 0.05))
    put_icon(img, draw_icon(st, 'doc:code' if dev else 'doc:text', 26), xx + 4, cy - 13)
    xx += 44
    xx = tb_sep(img, xx, cy) + 8
    xx = tb_btn(img, xx, cy, 'undo') + 2
    xx = tb_btn(img, xx, cy, 'redo') + 8
    xx = tb_sep(img, xx, cy) + 8
    xx = tb_btn(img, xx, cy, 'find', on=bool(findbar)) + 8
    if dev:
        xx = tb_sep(img, xx, cy) + 10
        xx = tb_btn(img, xx, cy, 'hammer', 'Build', primary=True) + 6
        xx = tb_btn(img, xx, cy, 'play', 'Run') + 10
        f = UI(13)
        bw = 150
        rr(img, (xx, cy - 14, xx + bw, cy + 14), 7, fill=WHITE)
        ring(img, (xx, cy - 14, xx + bw, cy + 14), 7, st['ctl_edge'])
        text(img, xx + 10, cy + 0.5, 'Target:', f, st['text2'], 'lm')
        text(img, xx + 10 + tw('Target: ', f), cy + 0.5, 'all', UIM(13), st['text'], 'lm')
        sym(img, 'chevdown', xx + bw - 14, cy, 11, st['text2'], 1.4)
        # the mode, StrongED-style, at the right
        mw = 118
        mx = wx1 - 12 - mw
        glyph2(img, 'split', mx - 26, cy, 16, st['text2'], 1.5)
        rr(img, (mx, cy - 14, mx + mw, cy + 14), 7, fill=WHITE)
        ring(img, (mx, cy - 14, mx + mw, cy + 14), 7, st['ctl_edge'])
        text(img, mx + 10, cy + 0.5, 'Mode:', f, st['text2'], 'lm')
        text(img, mx + 10 + tw('Mode: ', f), cy + 0.5, 'C', UIM(13), st['text'], 'lm')
        sym(img, 'chevdown', mx + mw - 14, cy, 11, st['text2'], 1.4)
    else:
        xx = tb_sep(img, xx, cy) + 10
        f = UI(13)
        bw = 170
        rr(img, (xx, cy - 14, xx + bw, cy + 14), 7, fill=WHITE)
        ring(img, (xx, cy - 14, xx + bw, cy + 14), 7, st['ctl_edge'])
        text(img, xx + 10, cy + 0.5, 'Inter, 14 point', f, st['text'], 'lm')
        sym(img, 'chevdown', xx + bw - 14, cy, 11, st['text2'], 1.4)
        xx += bw + 8
        xx = tb_btn(img, xx, cy, 'wrap', on=True) + 4
    rr(img, (wx0, wy0 + tbh, wx1, wy0 + tbh + 1), 0, fill=st['sep'])
    # tabs
    ty = wy0 + tbh + 1
    tabs_strip(img, wx0, ty, wx1, tabs, active)
    top = ty + 36
    # find bar
    if findbar:
        top = find_bar(img, wx0, top, wx1, findbar)
    bottom = wy1 - 28
    if output:
        oh = output.get('h', 232)
        out_pane(img, wx0, bottom - oh, wx1, bottom, output)
        bottom -= oh
    # text area
    sbw = 12
    tx0, tx1 = wx0, wx1 - sbw
    if prose:
        prose_area(img, tx0, top, tx1, bottom, prose, cursor)
    else:
        code_area(img, tx0, top, tx1, bottom, rows, dev, cursor, hl, matches, cur_match, changed, diag_marks)
    # the slim scroll thumb, beside the text only
    th0 = top + 6 + (bottom - top) * 0.32 * (0 if not rows or rows[0]['n'] < 10 else 1)
    th1 = th0 + (bottom - top) * 0.46
    rr(img, (wx1 - 9, th0, wx1 - 3, th1), 3, fill=st['thumb'])
    if status:
        status_bar(img, wx0, wy1 - 28, wx1, status[0], status[1])
    # round the bottom corners back over the status bar
    return work, (tx0, top, tx1, bottom)


LH = 20
CW = None


def code_area(img, x0, y0, x1, y1, rows, dev, cursor, hl, matches, cur_match, changed, diag_marks):
    global CW
    fm = mono(13.5)
    CW = tw('M', fm)
    gw = 74 if dev else 20
    rr(img, (x0, y0, x0 + gw, y1), 0, fill=hexc('#FAFAFB'))
    rr(img, (x0 + gw, y0, x0 + gw + 1, y1), 0, fill=A(hexc('#000000'), 0.05))
    cx0 = x0 + gw + 14
    y = y0 + 8
    in_com = comment_state_before(rows[0]['n']) if rows else False
    fnum = mono(12.5)
    for r in rows:
        if y + LH > y1:
            break
        n = r['n']
        line = r['t']
        is_cur = cursor and cursor[0] == n
        if hl == n:
            rr(img, (x0 + gw + 1, y, x1, y + LH), 0, fill=A(DANGER, 0.10))
            rr(img, (x0 + gw - 3, y, x0 + gw, y + LH), 0, fill=DANGER)
        elif is_cur:
            rr(img, (x0 + gw + 1, y, x1, y + LH), 0, fill=A(st['accent'], 0.06))
        for (ln, c0, c1) in matches:
            if ln == n:
                cur = cur_match == (ln, c0)
                bx = (cx0 + (c0 - 1) * CW - 1, y + 1, cx0 + (c1 - 1) * CW + 1, y + LH - 1)
                rr(img, bx, 3, fill=hexc('#FFB648') if cur else hexc('#FFE9A3'))
                if cur:
                    ring(img, bx, 3, hexc('#D98A12'), 1.2)
        if dev:
            numcol = st['text'] if (is_cur or hl == n) else st['text3']
            text(img, x0 + 50, y + 14.5, str(n), fnum, numcol, 'rs')
            if r.get('fold') == 'open':
                sym(img, 'chevdown', x0 + 61, y + LH / 2, 10, st['text3'], 1.3)
            elif r.get('fold') == 'closed':
                sym(img, 'chev', x0 + 61, y + LH / 2, 10, st['text2'], 1.4)
            if n in changed:
                rr(img, (x0 + gw - 4, y, x0 + gw - 1, y + LH), 0, fill=hexc('#4C8DFF'))
            if diag_marks and n in diag_marks:
                sev_icon(img, diag_marks[n], x0 + 10, y + LH / 2, 12)
        toks, in_com = c_tokens(line, in_com) if dev else ([(0, line, 'plain')], False)
        for (c, t, k) in toks:
            if not t.strip():
                continue
            text(img, cx0 + c * CW, y + 14.5, t, mono(13.5, 'i' if k == 'com' else 'r'), CODE[k], 'ls')
        if r.get('fold') == 'closed':
            px = cx0 + len(line) * CW + 8
            rr(img, (px, y + 3, px + 92, y + LH - 3), 7, fill=A(hexc('#000000'), 0.06))
            text(img, px + 46, y + LH / 2 + 0.5, '{ %d lines }' % r['hidden'], UI(11.5), st['text2'], 'mm')
        for (kind, ln, c0, c1) in r.get('squig', ()):
            squiggle(img, cx0 + (c0 - 1) * CW, cx0 + (c1 - 1) * CW, y + LH - 2, DANGER if kind == 'error' else AMBER)
        if is_cur:
            ccx = cx0 + (cursor[1] - 1) * CW
            rr(img, (ccx - 0.5, y + 2, ccx + 1.5, y + LH - 2), 0, fill=st['accent'])
        y += LH
        if r.get('annot'):
            kind, msg = r['annot']
            col = DANGER if kind == 'error' else AMBER
            ah = 30
            rr(img, (cx0 - 6, y + 2, x1 - 16, y + ah - 2), 6, fill=A(col, 0.08))
            rr(img, (cx0 - 6, y + 2, cx0 - 3, y + ah - 2), 1.5, fill=col)
            sev_icon(img, kind, cx0 + 10, y + ah / 2, 14)
            text(img, cx0 + 24, y + ah / 2 + 0.5, msg, UI(13), darken(col, 0.25), 'lm')
            fx = x1 - 30
            for lab in reversed(('Next problem  F8', 'Quick fix')):
                fw = tw(lab, UIM(12))
                text(img, fx, y + ah / 2 + 0.5, lab, UIM(12), st['accent'], 'rm')
                fx -= fw + 18
            y += ah


def prose_area(img, x0, y0, x1, y1, paras, cursor):
    f = UI(15)
    fb = UIB(19)
    y = y0 + 34
    left = x0 + 64
    width = min(x1 - left - 64, 760)
    ln = 0
    for kind, para in paras:
        if kind == 'h':
            text(img, left, y + 4, para, fb, st['text'], 'ls')
            y += 40
            continue
        if kind == 'li':
            rr(img, (left + 4, y - 8, left + 10, y - 2), 3, fill=st['text'])
            lx = left + 22
        else:
            lx = left
        words = para.split(' ')
        cur = ''
        for wd in words:
            t = (cur + ' ' + wd).strip()
            if tw(t, f) > width - (lx - left):
                text(img, lx, y, cur, f, st['text'], 'ls')
                y += 26
                ln += 1
                cur = wd
            else:
                cur = t
        text(img, lx, y, cur, f, st['text'], 'ls')
        if cursor == 'end-' + para[:8]:
            ccx = lx + tw(cur, f) + 1
            rr(img, (ccx, y - 16, ccx + 1.6, y + 5), 0, fill=st['accent'])
        y += 26 + (12 if kind == 'p' else 4)


def find_bar(img, x0, y0, x1, fb):
    replace = fb.get('replace') is not None
    h = 90 if replace else 50
    rr(img, (x0, y0, x1, y0 + h), 0, fill=TOOLBAR_BG)
    rr(img, (x0, y0 + h - 1, x1, y0 + h), 0, fill=st['sep'])
    fx, fw = x0 + 16, 420
    # find field, focused
    y = y0 + 10
    rr(img, (fx - 3, y - 3, fx + fw + 3, y + 33), 9, fill=A(st['accent'], 0.30))
    rr(img, (fx, y, fx + fw, y + 30), 7, fill=WHITE)
    ring(img, (fx, y, fx + fw, y + 30), 7, st['ctl_edge'])
    magnifier(img, fx + 16, y + 15, 14, st['text2'], 1.5)
    fq = mono(13)
    text(img, fx + 32, y + 15.5, fb['find'], fq, st['text'], 'lm')
    cx = fx + 32 + tw(fb['find'], fq) + 1
    rr(img, (cx, y + 7, cx + 1.5, y + 23), 0, fill=st['accent'])
    text(img, fx + fw - 128, y + 15.5, fb['count'], UI(12.5), st['text2'], 'rm')
    # toggles inside the field: case, word, pattern
    tx = fx + fw - 116
    for lab, on in (('Aa', fb.get('case')), ('W', fb.get('word')), ('.*', fb.get('regex'))):
        b = (tx, y + 4, tx + 30, y + 26)
        if on:
            rr(img, b, 5, fill=A(st['accent'], 0.16))
            ring(img, b, 5, A(st['accent'], 0.55))
        text(img, tx + 15, y + 15.5, lab, UIB(12) if lab != '.*' else mono(12.5, 'b'),
             st['accent'] if on else st['text2'], 'mm')
        tx += 36
    bx = fx + fw + 12
    for k in ('up', 'down'):
        glyph2(img, k, bx + 14, y + 15, 14, st['text'], 1.6)
        bx += 30
    # scope
    sx = bx + 10
    f = UI(13)
    sw = 190
    rr(img, (sx, y, sx + sw, y + 30), 7, fill=WHITE)
    ring(img, (sx, y, sx + sw, y + 30), 7, st['ctl_edge'])
    text(img, sx + 10, y + 15.5, 'In: ', f, st['text2'], 'lm')
    text(img, sx + 10 + tw('In: ', f), y + 15.5, fb.get('scope', 'This file'), UIM(13), st['text'], 'lm')
    sym(img, 'chevdown', sx + sw - 14, y + 15, 11, st['text2'], 1.4)
    sym(img, 'close', x1 - 26, y + 15, 12, st['text2'], 1.5)
    if replace:
        y2 = y0 + 50
        rr(img, (fx, y2, fx + fw, y2 + 30), 7, fill=WHITE)
        ring(img, (fx, y2, fx + fw, y2 + 30), 7, st['ctl_edge'])
        text(img, fx + 12, y2 + 15.5, fb['replace'], fq, st['text'], 'lm')
        text(img, fx + fw - 12, y2 + 15.5, 'Replace with', UI(12), st['text3'], 'rm')
        bx = fx + fw + 12
        for lab in ('Replace', 'Replace all', 'Preview changes'):
            bw = tw(lab, UIM(13)) + 26
            rr(img, (bx, y2, bx + bw, y2 + 30), 7, fill=WHITE)
            ring(img, (bx, y2, bx + bw, y2 + 30), 7, st['ctl_edge'])
            text(img, bx + bw / 2, y2 + 15.5, lab, UIM(13), st['text'], 'mm')
            bx += bw + 8
    return y0 + h


def out_pane(img, x0, y0, x1, y1, o):
    rr(img, (x0, y0, x1, y0 + 1), 0, fill=A(hexc('#000000'), 0.14))
    rr(img, (x0, y0 + 1, x1, y1), 0, fill=hexc('#FBFBFC'))
    hh = 38
    f = UI(13)
    tx = x0 + 16
    for i, lab in enumerate(o.get('tabs', ('Problems', 'Output'))):
        fl = UIB(13) if i == 0 else UIM(13)
        text(img, tx, y0 + hh / 2 + 1, lab, fl, st['text'] if i == 0 else st['text2'], 'lm')
        if i == 0:
            rr(img, (tx, y0 + hh - 3, tx + tw(lab, fl), y0 + hh - 1), 1, fill=st['accent'])
        tx += tw(lab, fl) + 22
    text(img, tx + 4, y0 + hh / 2 + 1, o['summary'], f, st['text2'], 'lm')
    # filter chips at the right
    cx = x1 - 50
    for lab, sev in reversed((('2', 'error'), ('1', 'warning'))):
        cw = tw(lab, UIM(12)) + 36
        cx -= cw
        rr(img, (cx, y0 + 8, cx + cw, y0 + hh - 8), 11, fill=A(hexc('#000000'), 0.05))
        sev_icon(img, sev, cx + 13, y0 + hh / 2, 12)
        text(img, cx + 25, y0 + hh / 2 + 0.5, lab, UIM(12), st['text'], 'lm')
        cx -= 8
    sym(img, 'close', x1 - 24, y0 + hh / 2, 11, st['text2'], 1.4)
    rr(img, (x0, y0 + hh, x1, y0 + hh + 1), 0, fill=st['sep'])
    y = y0 + hh + 6
    fm = mono(12.5)
    for i, row in enumerate(o['rows']):
        if row[0] == 'head':
            put_icon(img, draw_icon(st, 'doc:code', 16), x0 + 18, y + 6)
            text(img, x0 + 42, y + 15, row[1], UIB(12.5), st['text'], 'lm')
            text(img, x0 + 42 + tw(row[1], UIB(12.5)) + 10, y + 15, row[2], UI(12), st['text3'], 'lm')
            y += 28
            continue
        sev, line, col, msg, sel = row
        b = (x0 + 8, y, x1 - 8, y + 28)
        fg, fg2 = st['text'], st['text2']
        if sel:
            rr(img, b, 6, fill=st['accent'])
            fg = fg2 = WHITE
        sev_icon(img, sev, x0 + 46, y + 14, 14)
        text(img, x0 + 62, y + 14.5, msg, UI(13), fg, 'lm')
        loc = 'line %d, column %d' % (line, col)
        text(img, x1 - 22, y + 14.5, loc, UI(12), fg2 if not sel else A(WHITE, 0.85), 'rm')
        y += 30
    if o.get('raw'):
        y += 6
        rr(img, (x0 + 16, y, x1 - 16, y + 1), 0, fill=st['sep'])
        y += 10
        for t in o['raw']:
            text(img, x0 + 22, y + 10, t, fm, st['text3'], 'lm')
            y += 18


def code_rows(first, last, folded=(), annot=None, squig=None):
    """display rows for lines first..last; a function's signature line (the
    one before a lone '{') and any line ending in '{' can fold."""
    rows = []
    n = first
    while n <= last:
        t = C_FILE[n - 1]
        r = dict(n=n, t=t)
        nxt = C_FILE[n] if n < len(C_FILE) else ''
        if nxt == '{' or (t.endswith('{') and t.strip() != '{'):
            r['fold'] = 'open'
        if n in folded:
            r['fold'] = 'closed'
            k = n + 1
            while k <= len(C_FILE) and C_FILE[k - 1] != '}':
                k += 1
            r['hidden'] = k - n
            rows.append(r)
            n = k + 1
            continue
        if annot and n in annot:
            r['annot'] = annot[n]
        if squig and n in squig:
            r['squig'] = squig[n]
        rows.append(r)
        n += 1
    return rows


# -------------------------------------------------------------- scenes ---

TITLE = 'ADFS::HardDisc4.$.Projects.Clock.c.main'
TABS = [('main.c', 'doc:code', True), ('prefs.c', 'doc:code', False), ('prefs.h', 'doc:code', False),
        ('Makefile', 'doc:gear', False)]


def save(img, name):
    out = os.path.join(OUT, name)
    img = img.resize((W, H), Image.LANCZOS).convert('RGB')
    img.save(out, optimize=True)
    print('wrote', out)


def editor_code():
    img = wallpaper(st['wall'])
    devbar(img)
    # mark the function bodies that open a block (lines ending with '{' at
    # the left margin are function openers in this file)
    rows = code_rows(1, 70, folded=(27,))
    typed = '    struct tm *tm = lo'
    for r in rows:
        if r['n'] == 23:
            r['t'] = typed
    x, y, w, h = 190, 36, 1540, 948
    work, area = editor(img, x, y, w, h, TITLE + ' *', TABS, 0, rows, cursor=(23, len(typed) + 1), changed=(23,),
                        status=(['Line 23, column %d' % (len(typed) + 1), 'No selection'],
                                ['Spaces: 4', 'UTF-8', 'LF', 'C', 'Text &FFF']))
    # a completion list, from the words and the headers' names
    fm = mono(13.5)
    cx0 = area[0] + 74 + 14
    ry = area[1] + 8 + (23 - 1 - 10) * LH       # rows 1-27, then the fold, then 39...
    # the cursor row: rows before it in display
    disp = [r['n'] for r in rows].index(23)
    ry = area[1] + 8 + disp * LH + LH
    px = cx0 + (len(typed) - 2) * CW - 34
    items = [('localtime', 'time.h', 'fn'), ('locale_t', 'locale.h', 'type'), ('load_window', 'windows.h', 'fn'),
             ('long', 'keyword', 'kw')]
    mw, ih = 330, 26
    box = (px, ry + 4, px + mw, ry + 4 + 8 + ih * len(items) + 34)
    for dy, blur, a in st['menu_sh']:
        shadow(img, box, 9, dy, blur, a)
    rr(img, box, 9, fill=hexc('#FFFFFF'))
    ring(img, box, 9, st['menu_edge'])
    yy = box[1] + 4
    for i, (name, src, k) in enumerate(items):
        b = (box[0] + 4, yy, box[2] - 4, yy + ih)
        if i == 0:
            rr(img, b, 5, fill=A(st['accent'], 0.12))
        tag = {'fn': 'f', 'type': 't', 'kw': 'k'}[k]
        rr(img, (b[0] + 6, yy + 5, b[0] + 22, yy + 21), 4, fill=A(CODE[k], 0.16))
        text(img, b[0] + 14, yy + 13.5, tag, UIB(11), CODE[k], 'mm')
        text(img, b[0] + 32, yy + 14.5, 'lo', mono(13, 'b'), st['text'], 'ls')
        text(img, b[0] + 32 + 2 * tw('M', mono(13)), yy + 14.5, name[2:], mono(13), st['text'], 'ls')
        text(img, b[2] - 10, yy + 13.5, src, UI(12), st['text3'], 'rm')
        yy += ih
    rr(img, (box[0], yy + 4, box[2], yy + 5), 0, fill=st['sep'])
    text(img, box[0] + 14, yy + 20, 'struct tm *localtime(const time_t *t)', mono(12), st['text2'], 'lm')
    save(img, 'editor-code.png')


def editor_build():
    img = wallpaper(st['wall'])
    devbar(img)
    first = 27
    rows = code_rows(first, 70,
                     annot={ERR1: ('error', "'stat' undeclared (first use in this function); did you mean 'state'?")},
                     squig={ERR1: [('error', ERR1, ERR1_COL, ERR1_COL + 4)],
                            ERR2: [('error', ERR2, ERR2_COL, ERR2_COL + 11)]})
    x, y, w, h = 190, 36, 1540, 948
    out = dict(summary='make all in Clock  ·  failed after 3.4 s', h=268,
               rows=[('head', 'c.main', 'HardDisc4.$.Projects.Clock'),
                     ('error', ERR1, ERR1_COL, "'stat' undeclared (first use in this function); did you mean 'state'?", True),
                     ('error', ERR2, ERR2_COL, "too many arguments to function 'load_window'; expected 1, have 2", False),
                     ('head', 'c.prefs', 'HardDisc4.$.Projects.Clock'),
                     ('warning', 18, 12, "unused variable 'len' [-Wunused-variable]", False)],
               raw=['gcc -O2 -Wall -c c/main -o o/main', 'make: *** [Makefile:14: o/main] Error 1'])
    editor(img, x, y, w, h, TITLE, [(n, k, False) for n, k, _ in TABS], 0, rows,
           cursor=(ERR1, ERR1_COL), hl=ERR1, output=out,
           diag_marks={ERR1: 'error', ERR2: 'error'},
           status=(['Line %d, column %d' % (ERR1, ERR1_COL), '2 errors, 1 warning'], ['Spaces: 4', 'UTF-8', 'LF', 'C', 'Text &FFF']))
    save(img, 'editor-build.png')


def editor_find():
    img = wallpaper(st['wall'])
    devbar(img)
    rows = code_rows(9, 80, folded=(19, 27, 40))
    matches = []
    for n, t in enumerate(C_FILE, 1):
        for m in re.finditer(r'\bquit\b', t):
            matches.append((n, m.start() + 1, m.end() + 1))
    x, y, w, h = 190, 36, 1540, 948
    editor(img, x, y, w, h, TITLE, [(n, k, False) for n, k, _ in TABS], 0, rows,
           cursor=(62, 13), matches=matches, cur_match=(62, 13),
           findbar=dict(find='quit', replace='finished', count='2 of 4', word=True, scope='This file'),
           status=(['Line 62, column 13', '4 found'], ['Spaces: 4', 'UTF-8', 'LF', 'C', 'Text &FFF']))
    # the Menu button's menu: RISC OS's tree, Paper's look
    items = [('File', '', '>'), ('Save', '', '>'), ('Select', '', '>'), ('Edit', '', '>'), ('Find', '', '>-'),
             ('View', '', '>'), ('Mode', '', '>'), ('Build', '', '>-'), ('New view', '', ''), ('Choices…', '', '')]
    mx, my = 880, 330
    mb = menu(img, st, mx, my, 'Edit', items, 214, hi=4)
    sub = [('Find…', 'Ctrl+F', ''), ('Replace…', 'Ctrl+H', ''), ('Find next', 'F3', ''),
           ('Find previous', 'Shift+F3', '-'), ('Go to line…', 'Ctrl+G', ''), ('Find in files…', 'Ctrl+Shift+F', '-'),
           ('Bookmarks', '', '>'), ('Throwback', '', '>')]
    rowy = my + st['menu_pad'] + 26 + st['row_h'] * 4
    sb = menu(img, st, mb[2] - 4, rowy - st['menu_pad'] - 26, 'Find', sub, 262, hi=1)
    pointer(img, sb[0] + 150, sb[1] + st['menu_pad'] + 26 + st['row_h'] * 1.5 + 2)
    save(img, 'editor-find.png')


def editor_plain():
    img = wallpaper(st['wall'])
    devbar(img, apps=('edit',))
    paras = [('h', 'Village hall: things to sort before Saturday'),
             ('p', 'Jo has the keys from Friday at 6. The café urn needs descaling, and the float for the '
                   'door should be £40 in coins, not notes.'),
             ('li', 'Tables out by 9, chairs by 9:30. Leave the stage clear for the choir.'),
             ('li', 'Raffle prizes are in the blue box under the stairs. Number them before we open.'),
             ('li', 'Ask Ruth whether the projector still needs the adaptor.'),
             ('p', 'If it rains, the plant stall moves inside next to the kitchen hatch. Signs are in the '
                   'cupboard; the arrows are reversible.'),
             ('p', 'Café prices: tea 80p, coffee £1.20, cake £1.50. Children eat free. Keep the cash tin '
                   'away from the door.')]
    x, y, w, h = 380, 110, 1160, 700
    words = sum(len(p.split()) for _, p in paras)
    editor(img, x, y, w, h, 'ADFS::HardDisc4.$.Home.Documents.Hall notes *',
           [('Hall notes', 'doc:text', True), ('Shopping', 'doc:text', False)], 0, [], dev=False,
           prose=paras, cursor='end-Ask Ruth',
           status=(['%d words' % words], ['UTF-8', 'Text']))
    save(img, 'editor-plain.png')


def compiler_window(img, x, y, w, h):
    work = window_frame(img, st, x, y, w, h, 'Compiler: Clock', False)
    wx0, wy0, wx1, wy1 = work
    rr(img, (wx0, wy0, wx1, wy1), 0, fill=st['dialog'])
    rr(img, (x, wy1 - 12, x + w, wy1), 0, fill=st['dialog'])
    f = UI(13)
    text(img, wx0 + 20, wy0 + 30, 'Project', f, st['text2'], 'lm')
    rr(img, (wx0 + 90, wy0 + 15, wx1 - 20, wy0 + 45), 7, fill=WHITE)
    ring(img, (wx0 + 90, wy0 + 15, wx1 - 20, wy0 + 45), 7, st['ctl_edge'])
    put_icon(img, draw_icon(st, 'dir', 20), wx0 + 98, wy0 + 20)
    text(img, wx0 + 124, wy0 + 30.5, 'HardDisc4.$.Projects.Clock', f, st['text'], 'lm')
    text(img, wx0 + 20, wy0 + 70, 'Target', f, st['text2'], 'lm')
    popup(img, st, wx0 + 90, wy0 + 56, 130, 'all')
    button(img, st, wx1 - 20 - 96, wy0 + 56, 96, 'Build', 'default')
    button(img, st, wx1 - 20 - 96 - 10 - 80, wy0 + 56, 80, 'Clean')
    checkbox(img, st, wx0 + 20, wy0 + 100, True, 'Send errors to the editor (throwback)')
    # the log
    ly = wy0 + 134
    rr(img, (wx0 + 16, ly, wx1 - 16, wy1 - 54), 8, fill=WHITE)
    ring(img, (wx0 + 16, ly, wx1 - 16, wy1 - 54), 8, st['ctl_edge'])
    fm = mono(12)
    lines = [('make: Entering directory /HardDisc4/Projects/Clock', st['text2']),
             ('gcc -O2 -Wall -c c/prefs -o o/prefs', st['text2']),
             ("c/prefs:18:12: warning: unused variable 'len'", darken(AMBER, 0.2)),
             ('gcc -O2 -Wall -c c/main -o o/main', st['text2']),
             ("c/main:%d:%d: error: 'stat' undeclared (first" % (ERR1, ERR1_COL), DANGER),
             ("    use in this function); did you mean 'state'?", DANGER),
             ("c/main:%d:%d: error: too many arguments to" % (ERR2, ERR2_COL), DANGER),
             ("    function 'load_window'", DANGER),
             ('make: *** [Makefile:14: o/main] Error 1', st['text']),
             ('Throwback: 3 messages sent to Edit', st['accent'])]
    yy = ly + 18
    for t, c in lines:
        text(img, wx0 + 28, yy, t, fm, c, 'lm')
        yy += 21
    # result line
    rr(img, (wx0 + 16, wy1 - 42, wx0 + 16 + 230, wy1 - 16), 13, fill=A(DANGER, 0.12))
    sev_icon(img, 'error', wx0 + 32, wy1 - 29, 14)
    text(img, wx0 + 46, wy1 - 28.5, 'Failed: 2 errors, 1 warning', UIM(12.5), darken(DANGER, 0.2), 'lm')
    text(img, wx1 - 20, wy1 - 28.5, '3.4 s', UI(12.5), st['text3'], 'rm')
    return work


def arrow(img, pts, col, w=2.2, dash=None):
    l = L(img, min(p[0] for p in pts) - 10, min(p[1] for p in pts) - 10,
          max(p[0] for p in pts) + 10, max(p[1] for p in pts) + 10)
    # quadratic bezier through the middle point
    (x0, y0), (cx, cy), (x1, y1) = pts
    path = []
    for i in range(41):
        t = i / 40.0
        path.append(((1 - t) ** 2 * x0 + 2 * (1 - t) * t * cx + t * t * x1,
                     (1 - t) ** 2 * y0 + 2 * (1 - t) * t * cy + t * t * y1))
    for i in range(0, 40, 2):
        stroke(l, path[i:i + 2], w, col)
    import math
    dx, dy = path[-1][0] - path[-3][0], path[-1][1] - path[-3][1]
    a = math.atan2(dy, dx)
    hx, hy = path[-1]
    s = 11
    l.d.polygon([l.p(hx, hy), l.p(hx - s * math.cos(a - 0.45), hy - s * math.sin(a - 0.45)),
                 l.p(hx - s * math.cos(a + 0.45), hy - s * math.sin(a + 0.45))], fill=col)
    l.done()


def throwback():
    img = wallpaper(st['wall'])
    devbar(img)
    cw = compiler_window(img, 40, 150, 560, 520)
    first = 38
    rows = code_rows(first, 70, annot={ERR1: ('error', "'stat' undeclared (first use in this function); "
                                                       "did you mean 'state'?")},
                     squig={ERR1: [('error', ERR1, ERR1_COL, ERR1_COL + 4)],
                            ERR2: [('error', ERR2, ERR2_COL, ERR2_COL + 11)]})
    out = dict(summary='from Compiler  ·  make all in Clock', h=250, tabs=('Throwback', 'Output'),
               rows=[('head', 'c.main', 'HardDisc4.$.Projects.Clock'),
                     ('error', ERR1, ERR1_COL, "'stat' undeclared (first use in this function); did you mean 'state'?", True),
                     ('error', ERR2, ERR2_COL, "too many arguments to function 'load_window'", False),
                     ('head', 'c.prefs', 'HardDisc4.$.Projects.Clock'),
                     ('warning', 18, 12, "unused variable 'len'", False)])
    ex, ey, ew, eh = 660, 120, 1220, 860
    work, area = editor(img, ex, ey, ew, eh, TITLE, [(n, k, False) for n, k, _ in TABS], 0, rows,
                        cursor=(ERR1, ERR1_COL), hl=ERR1, output=out, diag_marks={ERR1: 'error', ERR2: 'error'},
                        status=(['Line %d, column %d' % (ERR1, ERR1_COL)], ['UTF-8', 'LF', 'C', 'Text &FFF']))
    # caption card
    cx0, cy0, cw_, ch = 40, 22, 560, 112
    shadow(img, (cx0, cy0, cx0 + cw_, cy0 + ch), 12, 4, 16, 0.12)
    rr(img, (cx0, cy0, cx0 + cw_, cy0 + ch), 12, fill=A(WHITE, 0.92))
    text(img, cx0 + 18, cy0 + 26, 'Throwback: the compiler reports, the editor shows', UIB(14.5), st['text'], 'lm')
    steps = ['Build runs make; the SDK reads GCC\'s messages',
             'DDEUtils sends each one to the editor that registered',
             'Edit, StrongED or Zap lists them; double-click opens the line']
    for i, s in enumerate(steps):
        rr(img, (cx0 + 18, cy0 + 44 + i * 22, cx0 + 34, cy0 + 60 + i * 22), 8, fill=hexc('#E5489A'))
        text(img, cx0 + 26, cy0 + 52.5 + i * 22, str(i + 1), UIB(10.5), WHITE, 'mm')
        text(img, cx0 + 44, cy0 + 52.5 + i * 22, s, UI(13), st['text2'], 'lm')
    # flow
    badge(img, 1, cw[2] - 20 - 48, cw[1] + 56 - 12)
    pane_y = area[3] + 19
    arrow(img, [(cw[0] + 300, cw[1] + 352), (590, pane_y - 40), (ex - 34, pane_y)], hexc('#E5489A'))
    rr(img, (300, 772, 620, 834), 10, fill=A(WHITE, 0.94))
    ring(img, (300, 772, 620, 834), 10, A(hexc('#E5489A'), 0.5))
    text(img, 314, 791, 'DDEUtils_ThrowbackSend', mono(12, 'b'), st['text'], 'lm')
    text(img, 314, 814, 'Message_ThrowbackStart, ErrorsIn,', mono(11), st['text2'], 'lm')
    badge(img, 2, ex - 18, pane_y)
    sel_y = area[3] + 38 + 6 + 28 + 14
    badge(img, 3, ex + ew - 210, sel_y)
    badge(img, 4, ex - 18, area[1] + 8 + [r['n'] for r in rows].index(ERR1) * LH + 10)
    pointer(img, ex + 400, sel_y + 4)
    save(img, 'throwback.png')


# ------------------------------------------------------ template editor ---

WIMP16 = ['#FFFFFF', '#DDDDDD', '#BBBBBB', '#999999', '#777777', '#555555', '#333333', '#000000',
          '#004499', '#EEEE00', '#00CC00', '#DD0000', '#EEEEBB', '#558800', '#FFBB00', '#00BBFF']


def handles(img, b, col):
    x0, y0, x1, y1 = b
    ring(img, (x0 - 2, y0 - 2, x1 + 2, y1 + 2), 4, col, 1.6)
    for hx in (x0, (x0 + x1) / 2, x1):
        for hy in (y0, (y0 + y1) / 2, y1):
            if hx == (x0 + x1) / 2 and hy == (y0 + y1) / 2:
                continue
            rr(img, (hx - 4, hy - 4, hx + 4, hy + 4), 1.5, fill=WHITE)
            ring(img, (hx - 4, hy - 4, hx + 4, hy + 4), 1.5, col, 1.4)


def dashed(img, x0, y0, x1, y1, col):
    l = L(img, min(x0, x1), min(y0, y1), max(x0, x1) + 1, max(y0, y1) + 1)
    n = int(max(abs(x1 - x0), abs(y1 - y0)) // 6)
    for i in range(0, n, 2):
        a = i / float(n)
        b = (i + 1) / float(n)
        l.d.line([l.p(x0 + (x1 - x0) * a, y0 + (y1 - y0) * a), l.p(x0 + (x1 - x0) * b, y0 + (y1 - y0) * b)],
                 fill=col, width=int(1.2 * SS))
    l.done()


def designed_window(img, x, y, w, h, sel=True):
    """the window being designed: a Preferences dialogue in Paper."""
    work = window_frame(img, st, x, y, w, h, 'Preferences', True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    M.group(img, st, wx0 + 22, wy0 + 36, w - 44, 110, 'Clock face')
    radio(img, st, wx0 + 40, wy0 + 54, True, 'Digital')
    radio(img, st, wx0 + 160, wy0 + 54, False, 'Analogue')
    checkbox(img, st, wx0 + 40, wy0 + 86, True, 'Show seconds')
    checkbox(img, st, wx0 + 40, wy0 + 116, False, '24-hour clock')
    M.group(img, st, wx0 + 22, wy0 + 182, w - 44, 108, 'Time')
    text(img, wx0 + 40, wy0 + 210, 'Time server', UI(st['body']), st['text'], 'lm')
    fb = (wx0 + 160, wy0 + 196, wx0 + 160 + 230, wy0 + 196 + 28)
    field(img, st, fb[0], fb[1], 230, 'pool.ntp.org')
    text(img, wx0 + 40, wy0 + 258, 'Alarm sound', UI(st['body']), st['text'], 'lm')
    popup(img, st, wx0 + 160, wy0 + 244, 230, 'Chime')
    by = wy1 - 22 - st['ctl_h']
    button(img, st, wx1 - 22 - 96, by, 96, 'Set', 'default')
    button(img, st, wx1 - 22 - 96 - 12 - 96, by, 96, 'Cancel')
    if sel:
        handles(img, fb, st['accent'])
        pink = hexc('#E5489A')
        dashed(img, fb[0], fb[1] - 18, fb[0], wy0 + 284, pink)
        dashed(img, fb[2], fb[1] - 18, fb[2], wy0 + 284, pink)
        t = '460 × 56'
        rr(img, (fb[2] - 74, fb[1] - 34, fb[2], fb[1] - 12), 6, fill=hexc('#2A2A30'))
        text(img, fb[2] - 37, fb[1] - 22.5, t, UIM(11.5), WHITE, 'mm')
    return work, fb


def palette_item(img, x, y, w, kind, label):
    rr(img, (x, y, x + w, y + 54), 8, fill=WHITE)
    ring(img, (x, y, x + w, y + 54), 8, A(hexc('#000000'), 0.09))
    cx, cy = x + w / 2, y + 20
    if kind == 'label':
        text(img, cx, cy, 'Abc', UI(13), st['text'], 'mm')
    elif kind == 'field':
        rr(img, (cx - 30, cy - 9, cx + 30, cy + 9), 4, fill=WHITE)
        ring(img, (cx - 30, cy - 9, cx + 30, cy + 9), 4, st['ctl_edge'])
        rr(img, (cx - 22, cy - 5, cx - 21, cy + 5), 0, fill=st['accent'])
    elif kind == 'display':
        rr(img, (cx - 30, cy - 9, cx + 30, cy + 9), 4, fill=A(hexc('#000000'), 0.05))
        text(img, cx, cy + 0.5, '42', UI(11), st['text2'], 'mm')
    elif kind == 'button':
        rr(img, (cx - 28, cy - 10, cx + 28, cy + 10), 5, fill=WHITE)
        ring(img, (cx - 28, cy - 10, cx + 28, cy + 10), 5, st['ctl_edge'])
    elif kind == 'default':
        rr(img, (cx - 28, cy - 10, cx + 28, cy + 10), 5, fill=st['accent'])
    elif kind == 'option':
        rr(img, (cx - 8, cy - 8, cx + 8, cy + 8), 4, fill=st['accent'])
        sym(img, 'check', cx, cy, 13, WHITE, 1.7)
    elif kind == 'radio':
        rr(img, (cx - 8, cy - 8, cx + 8, cy + 8), 8, fill=st['accent'])
        rr(img, (cx - 3, cy - 3, cx + 3, cy + 3), 3, fill=WHITE)
    elif kind == 'popup':
        rr(img, (cx - 30, cy - 9, cx + 30, cy + 9), 4, fill=WHITE)
        ring(img, (cx - 30, cy - 9, cx + 30, cy + 9), 4, st['ctl_edge'])
        sym(img, 'chevdown', cx + 20, cy, 9, st['text2'], 1.3)
    elif kind == 'number':
        rr(img, (cx - 30, cy - 9, cx + 12, cy + 9), 4, fill=WHITE)
        ring(img, (cx - 30, cy - 9, cx + 12, cy + 9), 4, st['ctl_edge'])
        text(img, cx - 9, cy + 0.5, '12', UI(11), st['text'], 'mm')
        glyph2(img, 'up', cx + 22, cy - 4, 9, st['text2'], 1.3)
        glyph2(img, 'down', cx + 22, cy + 4, 9, st['text2'], 1.3)
    elif kind == 'sprite':
        put_icon(img, draw_icon(st, 'doc:image', 24), cx - 12, cy - 12)
    elif kind == 'group':
        ring(img, (cx - 30, cy - 10, cx + 30, cy + 12), 5, A(hexc('#000000'), 0.25))
        rr(img, (cx - 24, cy - 12, cx - 4, cy - 9), 1, fill=st['text2'])
    elif kind == 'slab':
        rr(img, (cx - 26, cy - 9, cx + 26, cy + 9), 3, fill=hexc('#DDDDDD'))
        ring(img, (cx - 26, cy - 9, cx + 26, cy + 9), 3, A(hexc('#000000'), 0.3))
    text(img, cx, y + 44, label, UI(11.5), st['text2'], 'mm')


PALETTE = [('label', 'Label'), ('field', 'Writable'), ('display', 'Display'), ('button', 'Action'),
           ('default', 'Default'), ('option', 'Option'), ('radio', 'Radio'), ('popup', 'Pop-up'),
           ('number', 'Number'), ('sprite', 'Sprite'), ('group', 'Group box'), ('slab', 'Slab (classic)')]


def tmpl_window(img, focused=True, props_compact=True):
    x, y, w, h = 70, 30, 1780, 956
    work = window_frame(img, st, x, y, w, h, 'ADFS::HardDisc4.$.Projects.Clock.Templates *', focused)
    wx0, wy0, wx1, wy1 = work
    # toolbar
    tbh = 46
    rr(img, (wx0, wy0, wx1, wy0 + tbh), 0, fill=TOOLBAR_BG)
    cy = wy0 + tbh / 2
    xx = wx0 + 12
    rr(img, (xx, cy - 16, xx + 34, cy + 16), 8, fill=A(hexc('#000000'), 0.05))
    put_icon(img, draw_icon(st, 'doc:data', 26), xx + 4, cy - 13)
    xx = tb_sep(img, xx + 44, cy) + 8
    xx = tb_btn(img, xx, cy, 'undo') + 2
    xx = tb_btn(img, xx, cy, 'redo') + 8
    xx = tb_sep(img, xx, cy) + 10
    # Design / Test segmented
    sw = 180
    rr(img, (xx, cy - 15, xx + sw, cy + 15), 7, fill=A(hexc('#000000'), 0.06))
    shadow(img, (xx + 3, cy - 12, xx + sw / 2, cy + 12), 5, 1, 3, 0.12)
    rr(img, (xx + 3, cy - 12, xx + sw / 2, cy + 12), 5, fill=WHITE)
    text(img, xx + sw / 4 + 1, cy + 0.5, 'Design', UIM(13), st['text'], 'mm')
    glyph2(img, 'play', xx + sw / 2 + 22, cy, 12, st['text2'])
    text(img, xx + sw * 0.75 + 8, cy + 0.5, 'Test', UIM(13), st['text2'], 'mm')
    xx += sw + 12
    xx = tb_sep(img, xx, cy) + 8
    for k in ('align', 'alignc', 'alignt', 'dist'):
        xx = tb_btn(img, xx, cy, k) + 2
    xx = tb_sep(img, xx + 6, cy) + 8
    xx = tb_btn(img, xx, cy, 'grid', 'Snap to grid', on=True) + 8
    rr(img, (xx, cy - 14, xx + 84, cy + 14), 7, fill=WHITE)
    ring(img, (xx, cy - 14, xx + 84, cy + 14), 7, st['ctl_edge'])
    text(img, xx + 12, cy + 0.5, '100%', UI(13), st['text'], 'lm')
    sym(img, 'chevdown', xx + 70, cy, 11, st['text2'], 1.4)
    tx = wx1 - 12
    for lab in reversed(('Export header…', 'Classic look')):
        bw = tw(lab, UIM(13)) + 24
        tx -= bw
        rr(img, (tx, cy - 14, tx + bw, cy + 14), 7, fill=WHITE)
        ring(img, (tx, cy - 14, tx + bw, cy + 14), 7, st['ctl_edge'])
        text(img, tx + bw / 2, cy + 0.5, lab, UIM(13), st['text'], 'mm')
        tx -= 8
    rr(img, (wx0, wy0 + tbh, wx1, wy0 + tbh + 1), 0, fill=st['sep'])
    top = wy0 + tbh + 1
    bot = wy1 - 28
    # left: windows, and the icons of the selected one
    lw = 260
    rr(img, (wx0, top, wx0 + lw, bot), 0, fill=hexc('#F7F7F9'))
    rr(img, (wx0 + lw, top, wx0 + lw + 1, bot), 0, fill=st['sep'])
    text(img, wx0 + 18, top + 24, 'Windows', UIB(12.5), st['text2'], 'lm')
    glyph2(img, 'plus', wx0 + lw - 24, top + 24, 14, st['text2'], 1.5)
    yy = top + 40
    wins = [('progInfo', 'About this program'), ('main', 'Clock face'), ('prefs', 'Preferences'),
            ('saveas', 'Save box'), ('alarm', 'Alarm went off')]
    for i, (n, d) in enumerate(wins):
        b = (wx0 + 8, yy, wx0 + lw - 8, yy + 46)
        if n == 'prefs':
            rr(img, b, 7, fill=A(st['accent'], 0.14))
        rr(img, (b[0] + 10, yy + 9, b[0] + 46, yy + 37), 4, fill=WHITE)
        ring(img, (b[0] + 10, yy + 9, b[0] + 46, yy + 37), 4, A(hexc('#000000'), 0.18))
        rr(img, (b[0] + 10, yy + 9, b[0] + 46, yy + 15), 2, fill=hexc('#E6E6EA'))
        rr(img, (b[0] + 14, yy + 19, b[0] + 34, yy + 22), 1, fill=hexc('#C9C9D0'))
        rr(img, (b[0] + 14, yy + 26, b[0] + 42, yy + 29), 1, fill=hexc('#C9C9D0'))
        text(img, b[0] + 58, yy + 16, n, mono(13, 'b' if n == 'prefs' else 'r'), st['text'], 'lm')
        text(img, b[0] + 58, yy + 33, d, UI(12), st['text2'], 'lm')
        yy += 50
    rr(img, (wx0 + 12, yy + 6, wx0 + lw - 12, yy + 7), 0, fill=st['sep'])
    yy += 24
    text(img, wx0 + 18, yy, 'Icons in prefs', UIB(12.5), st['text2'], 'lm')
    yy += 14
    icons = [(0, 'Group', 'Clock face'), (1, 'Radio', 'Digital'), (2, 'Radio', 'Analogue'),
             (3, 'Option', 'Show seconds'), (4, 'Option', '24-hour clock'), (5, 'Group', 'Time'),
             (6, 'Label', 'Time server'), (7, 'Writable', 'pool.ntp.org'), (8, 'Label', 'Alarm sound'),
             (9, 'Pop-up', 'Chime'), (10, 'Action', 'Cancel'), (11, 'Default', 'Set')]
    for num, kind, t in icons:
        b = (wx0 + 8, yy, wx0 + lw - 8, yy + 26)
        sel = num == 7
        if sel:
            rr(img, b, 6, fill=st['accent'])
        c1 = WHITE if sel else st['text3']
        c2 = WHITE if sel else st['text']
        text(img, b[0] + 30, yy + 13.5, str(num), mono(12), c1, 'rm')
        text(img, b[0] + 40, yy + 13.5, kind, UIM(12.5), c2, 'lm')
        text(img, b[0] + 112, yy + 13.5, ellipsis(t, UI(12.5), 120), UI(12.5), A(WHITE, 0.9) if sel else st['text2'], 'lm')
        yy += 27
    # right: palette and properties
    rw = 340
    rx0 = wx1 - rw
    rr(img, (rx0, top, wx1, bot), 0, fill=hexc('#F7F7F9'))
    rr(img, (rx0, top, rx0 + 1, bot), 0, fill=st['sep'])
    text(img, rx0 + 18, top + 24, 'Palette', UIB(12.5), st['text2'], 'lm')
    text(img, wx1 - 18, top + 24, 'drag onto the window', UI(11.5), st['text3'], 'rm')
    pw = (rw - 36 - 16) / 3.0
    for i, (k, lab) in enumerate(PALETTE):
        palette_item(img, rx0 + 18 + (i % 3) * (pw + 8), top + 40 + (i // 3) * 62, pw, k, lab)
    py = top + 40 + 4 * 62 + 10
    rr(img, (rx0 + 12, py, wx1 - 12, py + 1), 0, fill=st['sep'])
    py += 24
    text(img, rx0 + 18, py, 'Icon 7  ·  Writable field', UIB(13), st['text'], 'lm')
    py += 22
    f = UI(12.5)

    def prow(label, y_, value=None, kind='field', w_=180):
        text(img, rx0 + 18, y_ + 14, label, f, st['text2'], 'lm')
        bx = wx1 - 18 - w_
        if kind in ('field', 'popup', 'mono'):
            rr(img, (bx, y_, bx + w_, y_ + 28), 6, fill=WHITE)
            ring(img, (bx, y_, bx + w_, y_ + 28), 6, st['ctl_edge'])
            text(img, bx + 10, y_ + 14.5, value, mono(12) if kind == 'mono' else f, st['text'], 'lm')
            if kind == 'popup':
                sym(img, 'chevdown', bx + w_ - 14, y_ + 14, 10, st['text2'], 1.3)
        return y_ + 36

    py = prow('Type', py, 'Writable field', 'popup')
    py = prow('Text', py, 'pool.ntp.org')
    py = prow('Space for', py, '64 characters', 'popup')
    py = prow('Keys', py, 'Return, Tab, arrows', 'popup')
    py = prow('Allowed', py, '0-9a-z.\\-', 'mono')
    py = prow('Border', py, 'Writable', 'popup')
    text(img, rx0 + 18, py + 14, 'Colours', f, st['text2'], 'lm')
    for i, c in enumerate(('#000000', '#FFFFFF')):
        bx = wx1 - 18 - 180 + i * 34
        rr(img, (bx, py + 2, bx + 24, py + 26), 6, fill=hexc(c))
        ring(img, (bx, py + 2, bx + 24, py + 26), 6, A(hexc('#000000'), 0.25))
    text(img, wx1 - 18 - 180 + 74, py + 14.5, 'text on background', UI(12), st['text3'], 'lm')
    py += 40
    text(img, rx0 + 18, py + 10, 'Validation', f, st['text2'], 'lm')
    text(img, wx1 - 18, py + 10, 'R7;A0-9a-z.\\-;KRTA;Pptr_write', mono(11.5), st['text'], 'rm')
    text(img, rx0 + 18, py + 44, 'All properties…', UIM(12.5), st['accent'], 'lm')
    # centre: the canvas
    cx0, cx1 = wx0 + lw + 1, rx0
    rr(img, (cx0, top, cx1, bot), 0, fill=hexc('#ECECF0'))
    l = L(img, cx0, top, cx1, bot)
    gx = cx0 + 8
    while gx < cx1:
        gy = top + 8
        while gy < bot:
            l.d.ellipse(l.b(gx - 0.8, gy - 0.8, gx + 0.8, gy + 0.8), fill=A(hexc('#000000'), 0.16))
            gy += 16
        gx += 16
    l.done()
    dw, dh = 560, 420
    dx = cx0 + (cx1 - cx0 - dw) / 2
    dy = top + 70
    dwork, fb = designed_window(img, dx, dy, dw, dh)
    # the work area's size handle and its numbers
    rr(img, (dx + dw - 5, dy + dh - 5, dx + dw + 5, dy + dh + 5), 2, fill=WHITE)
    ring(img, (dx + dw - 5, dy + dh - 5, dx + dw + 5, dy + dh + 5), 2, st['text2'], 1.2)
    text(img, dx, dy + dh + 26, 'prefs  ·  work area 1120 × 860 OS units  ·  opens centred, no scroll bars',
         UI(12), st['text2'], 'lm')
    status_bar(img, wx0, bot, wx1,
               ['5 windows', 'prefs: 12 icons', 'Icon 7 at x 320, y -416, 460 × 56 OS units'],
               ['Grid 8 OS units', 'Templates &FEC'])
    return work, (cx0, top, cx1, bot), fb


def templates_main():
    img = wallpaper(st['wall'])
    devbar(img)
    tmpl_window(img)
    save(img, 'templates-main.png')


def card(img, x, y, w, h, title):
    text(img, x + 4, y - 10, title, UIB(12.5), st['text2'], 'ls')
    rr(img, (x - 1, y - 1, x + w + 1, y + h + 1), st['card_r'] + 1, fill=st['card_edge'])
    rr(img, (x, y, x + w, y + h), st['card_r'], fill=st['card_bg'])


def prop_row(img, x, y, w, label, hint=None):
    text(img, x + 16, y + (14 if hint else 20), label, UI(13.5), st['text'], 'lm')
    if hint:
        text(img, x + 16, y + 33, hint, UI(12), st['text2'], 'lm')


def templates_icon():
    img = wallpaper(st['wall'])
    devbar(img)
    tmpl_window(img, focused=False)
    rr(img, (0, 0, W, H), 0, fill=A(hexc('#000000'), 0.12))
    x, y, w, h = 300, 54, 1320, 924
    work = window_frame(img, st, x, y, w, h, 'Icon 7 in prefs: Writable field', True, dialog=True)
    wx0, wy0, wx1, wy1 = work
    m = 24
    colw = (w - 3 * m) / 2.0
    lx = wx0 + m
    rx = lx + colw + m
    # ---- left column
    cy = wy0 + 40
    card(img, lx, cy, colw, 206, 'What it is')
    prop_row(img, lx, cy + 6, colw, 'Kind of icon', 'Sets the type, button type and border together')
    popup(img, st, lx + colw - 16 - 250, cy + 12, 250, 'Writable field')
    M.row_sep(img, st, lx + 16, cy + 56, colw - 16)
    prop_row(img, lx, cy + 62, colw, 'Text')
    field(img, st, lx + colw - 16 - 250, cy + 68, 250, 'pool.ntp.org')
    M.row_sep(img, st, lx + 16, cy + 104, colw - 16)
    prop_row(img, lx, cy + 110, colw, 'Space for', 'Indirected: the text is kept outside the icon')
    field(img, st, lx + colw - 16 - 250, cy + 116, 110, '64')
    text(img, lx + colw - 16 - 130, cy + 130.5, 'characters', UI(13), st['text2'], 'lm')
    M.row_sep(img, st, lx + 16, cy + 156, colw - 16)
    prop_row(img, lx, cy + 162, colw, 'Font')
    popup(img, st, lx + colw - 16 - 250, cy + 168, 250, 'Desktop font')
    # validation
    cy2 = cy + 206 + 44
    vh = 340
    card(img, lx, cy2, colw, vh, 'Validation string')
    vrows = [('R', 'Border', 'Writable field (R7)', 'popup'),
             ('A', 'Characters allowed', '0-9a-z.\\-', 'mono'),
             ('K', 'Keys', None, 'chips'),
             ('P', 'Pointer over it', 'ptr_write', 'mono'),
             ('D', 'Show typing as', 'off (plain text)', 'popup')]
    ry = cy2 + 10
    for letter, lab, val, kind in vrows:
        rr(img, (lx + 16, ry + 8, lx + 40, ry + 32), 6, fill=A(st['accent'], 0.12))
        text(img, lx + 28, ry + 20.5, letter, mono(13, 'b'), st['accent'], 'mm')
        text(img, lx + 52, ry + 20.5, lab, UI(13.5), st['text'], 'lm')
        vx = lx + colw - 16 - 250
        if kind == 'popup':
            popup(img, st, vx, ry + 6, 250, val)
        elif kind == 'mono':
            rr(img, (vx, ry + 6, vx + 250, ry + 34), 6, fill=WHITE)
            ring(img, (vx, ry + 6, vx + 250, ry + 34), 6, st['ctl_edge'])
            text(img, vx + 10, ry + 20.5, val, mono(12.5), st['text'], 'lm')
        else:
            cxx = vx
            for c in ('Return: next', 'Tab', 'Arrows'):
                cw = tw(c, UIM(12)) + 22
                rr(img, (cxx, ry + 8, cxx + cw, ry + 32), 12, fill=A(st['accent'], 0.14))
                text(img, cxx + cw / 2, ry + 20.5, c, UIM(12), st['accent'], 'mm')
                cxx += cw + 6
        sym(img, 'close', lx + colw - 16 - 250 - 20, ry + 20, 10, st['text3'], 1.3)
        ry += 44
        M.row_sep(img, st, lx + 16, ry - 2, colw - 16)
    text(img, lx + 16, ry + 18, '+ Add a command', UIM(13), st['accent'], 'lm')
    text(img, lx + colw - 16, ry + 18, 'F  colours   L  line spacing   S  sprites', UI(12), st['text3'], 'rm')
    ry += 40
    text(img, lx + 16, ry + 14, 'As stored', UI(12), st['text2'], 'lm')
    rr(img, (lx + 16, ry + 26, lx + colw - 16, ry + 56), 6, fill=hexc('#F4F4F6'))
    text(img, lx + 26, ry + 41.5, 'R7;A0-9a-z.\\-;KRTA;Pptr_write', mono(13), st['text'], 'lm')
    text(img, lx + colw - 26, ry + 41.5, 'Copy', UIM(12), st['accent'], 'rm')
    # names for the program
    cy3 = cy2 + vh + 44
    card(img, lx, cy3, colw, 112, 'For the program')
    prop_row(img, lx, cy3 + 6, colw, 'Name in the header', 'Export header writes it as a C #define')
    rr(img, (lx + colw - 16 - 250, cy3 + 12, lx + colw - 16, cy3 + 40), 6, fill=WHITE)
    ring(img, (lx + colw - 16 - 250, cy3 + 12, lx + colw - 16, cy3 + 40), 6, st['ctl_edge'])
    text(img, lx + colw - 16 - 240, cy3 + 26.5, 'prefs_TIMESERVER', mono(12.5), st['text'], 'lm')
    M.row_sep(img, st, lx + 16, cy3 + 56, colw - 16)
    text(img, lx + 16, cy3 + 84, '#define prefs_TIMESERVER 7', mono(12.5), st['text2'], 'lm')
    text(img, lx + colw - 16, cy3 + 84, 'kept beside the file, not in it', UI(12), st['text3'], 'rm')
    # ---- right column
    cy = wy0 + 40
    card(img, rx, cy, colw, 256, 'Behaviour')
    prop_row(img, rx, cy + 6, colw, 'When clicked', 'Button type 15: takes the caret, then the keys')
    popup(img, st, rx + colw - 16 - 250, cy + 12, 250, 'Writable')
    M.row_sep(img, st, rx + 16, cy + 56, colw - 16)
    prop_row(img, rx, cy + 62, colw, 'Selection group', '0 = none; radio icons share a number')
    field(img, st, rx + colw - 16 - 80, cy + 68, 80, '0')
    M.row_sep(img, st, rx + 16, cy + 112, colw - 16)
    prop_row(img, rx, cy + 118, colw, 'Starts')
    sx = rx + colw - 16
    for lab, on in reversed((('Selected', False), ('Shaded', False), ('Hidden', False))):
        sw = tw(lab, UI(13)) + 62
        sx -= sw
        # a switch
        rr(img, (sx, cy + 128, sx + 34, cy + 148), 10, fill=st['accent'] if on else A(hexc('#000000'), 0.16))
        rr(img, (sx + (16 if on else 2), cy + 130, sx + (32 if on else 18), cy + 146), 8, fill=WHITE)
        text(img, sx + 42, cy + 138.5, lab, UI(13), st['text'], 'lm')
    M.row_sep(img, st, rx + 16, cy + 164, colw - 16)
    checkbox(img, st, rx + 16, cy + 182, False, 'Adjust click leaves other selections alone')
    checkbox(img, st, rx + 16, cy + 216, False, 'The program draws it (needs help to redraw)')
    cy2 = cy + 256 + 44
    card(img, rx, cy2, colw, 290, 'Appearance')
    prop_row(img, rx, cy2 + 6, colw, 'Shows')
    for i, (lab, on) in enumerate((('Text', True), ('Sprite', False), ('Border', True), ('Filled', True))):
        checkbox(img, st, rx + 140 + i * 100, cy2 + 18, on, lab)
    M.row_sep(img, st, rx + 16, cy2 + 56, colw - 16)
    prop_row(img, rx, cy2 + 62, colw, 'Text alignment')
    segx, segw = rx + colw - 16 - 300, 300
    rr(img, (segx, cy2 + 68, segx + segw, cy2 + 96), 7, fill=A(hexc('#000000'), 0.06))
    for i, t in enumerate(('Left', 'Centre', 'Right')):
        bx = segx + 3 + i * (segw - 6) / 3.0
        bw = (segw - 6) / 3.0
        if i == 0:
            shadow(img, (bx, cy2 + 71, bx + bw, cy2 + 93), 5, 1, 3, 0.12)
            rr(img, (bx, cy2 + 71, bx + bw, cy2 + 93), 5, fill=WHITE)
        text(img, bx + bw / 2, cy2 + 82.5, t, UIM(12.5), st['text'] if i == 0 else st['text2'], 'mm')
    checkbox(img, st, rx + 16, cy2 + 114, True, 'Centred vertically')
    M.row_sep(img, st, rx + 16, cy2 + 146, colw - 16)
    for j, (lab, selc) in enumerate((('Text colour', 7), ('Background', 0))):
        yy = cy2 + 154 + j * 56
        prop_row(img, rx, yy, colw, lab, 'Wimp colour %d' % selc)
        for i, c in enumerate(WIMP16):
            bx = rx + 200 + (i % 8) * 30
            by = yy + 4 + (i // 8) * 26
            if i == selc:
                rr(img, (bx - 3, by - 3, bx + 25, by + 25), 8, fill=A(st['accent'], 0.45))
                rr(img, (bx - 1, by - 1, bx + 23, by + 23), 7, fill=WHITE)
            rr(img, (bx, by, bx + 22, by + 22), 6, fill=hexc(c))
            ring(img, (bx, by, bx + 22, by + 22), 6, A(hexc('#000000'), 0.18))
        if j == 0:
            M.row_sep(img, st, rx + 16, yy + 56, colw - 16)
    # preview and the flags word, for experts
    py = cy2 + 290 + 24
    rr(img, (rx, py, rx + colw, py + 108), st['card_r'], fill=hexc('#F0F0F3'))
    text(img, rx + 16, py + 20, 'Preview', UIB(12.5), st['text2'], 'lm')
    field(img, st, rx + 16, py + 40, 230, 'pool.ntp.org', focus=True)
    text(img, rx + colw - 16, py + 22, 'Icon flags', UI(12), st['text2'], 'rm')
    text(img, rx + colw - 16, py + 52, '&0700F135', mono(17, 'b'), st['text'], 'rm')
    text(img, rx + colw - 16, py + 82, 'Show as bits…', UIM(12.5), st['accent'], 'rm')
    # buttons
    by = wy1 - m - st['ctl_h']
    button(img, st, lx, by, 120, 'Revert')
    button(img, st, wx1 - m - 96, by, 96, 'Apply', 'default')
    text(img, wx1 - m - 96 - 16, by + 14.5, 'Changes show in the window as you make them', UI(12.5), st['text3'], 'rm')
    save(img, 'templates-icon.png')


def overview():
    names = [('editor-code.png', 'Editor: C with colours, line numbers, folding, tabs'),
             ('editor-build.png', 'Editor: Build, with the problems pane and the line marked'),
             ('editor-find.png', 'Editor: find and replace bar, and the Menu-button tree'),
             ('editor-plain.png', 'Editor as a plain notepad: developer parts hidden'),
             ('throwback.png', 'Throwback: Compiler to DDEUtils to the editor, at the line'),
             ('templates-main.png', 'Template editor: windows, canvas, palette, properties'),
             ('templates-icon.png', "Template editor: one icon's properties in plain words")]
    sheet = Image.new('RGB', (W, H), (244, 244, 246))
    from PIL import ImageDraw
    d = ImageDraw.Draw(sheet)
    ft = ImageFont.truetype(os.path.join(THEME, 'fonts', 'Inter-SemiBold.ttf'), 26)
    fc = ImageFont.truetype(os.path.join(THEME, 'fonts', 'Inter-Medium.ttf'), 16)
    fs = ImageFont.truetype(os.path.join(THEME, 'fonts', 'Inter-Regular.ttf'), 15)
    d.text((48, 30), 'RiscOS-64 developer tools: mock-ups for agreement', font=ft, fill=(29, 29, 33))
    d.text((48, 66), 'Doc.Plans.DevTools  ·  07/12/2026  ·  Paper theme, drawn at the board\'s 1920 × 1080',
           font=fs, fill=(110, 110, 118))
    tw_, th_ = 480, 270
    gap = 60
    x0 = (W - 3 * tw_ - 2 * gap) // 2
    for i, (fn, cap) in enumerate(names):
        col, row = i % 3, i // 3
        x = x0 + col * (tw_ + gap)
        y = 100 + row * (th_ + 56)
        if row == 2:
            x = x0 + (tw_ + gap)          # the last one alone, in the middle
        im = Image.open(os.path.join(OUT, fn)).convert('RGB').resize((tw_, th_), Image.LANCZOS)
        d.rectangle([x - 1, y - 1, x + tw_, y + th_], outline=(200, 200, 206))
        sheet.paste(im, (x, y))
        d.text((x, y + th_ + 6), '%d  %s' % (i + 1, fn), font=fc, fill=(29, 29, 33))
        d.text((x, y + th_ + 26), cap, font=fs, fill=(110, 110, 118))
    out = os.path.join(OUT, 'overview.png')
    sheet.save(out, optimize=True)
    print('wrote', out)


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    editor_code()
    editor_build()
    editor_find()
    editor_plain()
    throwback()
    templates_main()
    templates_icon()
    overview()
