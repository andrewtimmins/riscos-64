#!/usr/bin/env python3
# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""Mock-ups for Doc.Plans.Mail section 9, Calendar (tcal, 20/12/2026).

  python3 mkmockups.py BASE.png OUTDIR

BASE.png is a QEMU screendump of !Mail on the Modern desktop (MailShots
04-click-message-reads-and-marks-read.png): its wallpaper, icon bar and
window frame are kept and the window's inside is drawn again, in Inter
at the sizes !Mail uses (measured from that screendump), with the toolbar
pictures of Sources.Apps.Mail.Bin.mktoolbar.  The Classic one is drawn
whole, 5.30 style, as Doc.Plans.FilerToolbarMockups' is.  Nothing here is
built: it is for Andy's approval.
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.realpath(__file__))
TREE = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(TREE, 'Tools', 'build'))
import r64home  # noqa: E402

FD = os.path.join(r64home.home(), 'Theme-design-0412', 'fonts')
LIB = '/usr/share/fonts/truetype/liberation/'
BASE, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)

# the toolbar's own glyph code (everything but its main())
_tb = os.path.join(TREE, 'Sources', 'Apps', 'Mail', 'Bin', 'mktoolbar')
TB = {}
exec(compile(open(_tb).read().rsplit('\nmain()', 1)[0], _tb, 'exec'), TB)

_fc = {}


def F(w, size):
    k = (w, size)
    if k not in _fc:
        if w.startswith('lib'):
            _fc[k] = ImageFont.truetype(LIB + ('LiberationSans-Bold.ttf' if w == 'libb' else 'LiberationSans-Regular.ttf'), size)
        else:
            _fc[k] = ImageFont.truetype(os.path.join(FD, 'Inter-%s.ttf' % w), size)
    return _fc[k]


TEXT = (32, 32, 36)
TEXT2 = (96, 96, 104)
TEXT3 = (150, 150, 158)
LINE = (224, 224, 224)
LINE2 = (200, 200, 206)
HEAD = (244, 244, 246)
SEL = (229, 237, 250)
BTN = (236, 236, 239)
BTNON = (214, 226, 246)
ACCENT = (31, 95, 196)
WHITE = (255, 255, 255)

CAL = {  # calendar: colour
    'Personal': (31, 95, 196), 'Work': (26, 127, 55), 'Family (Sam)': (214, 110, 0),
    'Home': (125, 60, 180), 'Birthdays': (0, 140, 150), 'Local': (110, 110, 118),
    'UK bank holidays': (200, 40, 40),
}


def tint(c, t):
    return tuple(int(255 - (255 - v) * t) for v in c)


def dark(c, t=0.35):
    return tuple(int(v * (1 - t)) for v in c)


# ------------------------------------------------------------- glyphs
def G_cal(g, plus=False, dot=False):
    if g.classic:
        g.box(3, 5, 21, 21, g.ink, 1.4, 0.4, fill=TB['WHITE'])
        g.d.rectangle((3 * 16, 5 * 16, 21 * 16, 9.5 * 16), fill=(221, 0, 0, 255))
        g.box(3, 5, 21, 21, g.ink, 1.4, 0.4)
        g.line([(8, 3), (8, 7)], g.ink, 1.6)
        g.line([(16, 3), (16, 7)], g.ink, 1.6)
        ink = g.ink
    else:
        g.box(3.5, 5, 20.5, 20.5, r=2)
        g.line([(3.5, 10), (20.5, 10)])
        g.line([(8.5, 3), (8.5, 7)])
        g.line([(15.5, 3), (15.5, 7)])
        ink = g.ink
    if plus:
        g.line([(12, 12.5), (12, 18.5)], g.green if g.classic else ink, 2.0)
        g.line([(9, 15.5), (15, 15.5)], g.green if g.classic else ink, 2.0)
    elif dot:
        g.dot(12, 15.5, 2.4, g.blue)
    else:
        for x in (7.5, 12, 16.5):
            for y in (13.5, 17.5):
                g.dot(x, y, 1.0, ink)


def G_newevent(g):
    G_cal(g, plus=True)


def G_today(g):
    G_cal(g, dot=True)


def G_prev(g):
    g.line([(14.5, 5), (8, 12), (14.5, 19)], g.ink, 2.4 if g.classic else 2.0)


def G_next(g):
    g.line([(9.5, 5), (16, 12), (9.5, 19)], g.ink, 2.4 if g.classic else 2.0)


def G_mail(g):
    TB['envelope'](g, 3, 6, 21, 19)


SETS = TB['SETS']


def glyph(fn, prefix='mb', px=20, ink=None):
    spec = list(SETS[prefix])
    if ink:
        spec[0] = ink
    g = TB['Glyph'](*spec)
    fn(g)
    return g.img.resize((px, px), Image.LANCZOS)


TBG = {n: f for n, f in TB['GLYPHS']}
TBG.update({'calendar': G_cal, 'newevent': G_newevent, 'today': G_today, 'prev': G_prev, 'next': G_next,
            'mail': G_mail})


# ------------------------------------------------------------- drawing helpers
class Canvas:
    def __init__(self, img):
        self.im = img
        self.d = ImageDraw.Draw(img)

    def t(self, x, y, s, f, fill=TEXT, anchor='lm'):
        self.d.text((x, y), s, font=f, fill=fill, anchor=anchor)

    def tw(self, s, f):
        return self.d.textlength(s, font=f)

    def rr(self, box, r, fill=None, outline=None, width=1):
        self.d.rounded_rectangle(box, radius=r, fill=fill, outline=outline, width=width)

    def put(self, g, x, y):
        self.im.paste(g, (int(x), int(y)), g)

    def shadow(self, box, r=8, blur=14, alpha=60, dy=6):
        from PIL import ImageFilter
        x0, y0, x1, y1 = box
        pad = blur * 3
        sh = Image.new('L', (x1 - x0 + 2 * pad, y1 - y0 + 2 * pad), 0)
        ImageDraw.Draw(sh).rounded_rectangle((pad, pad, pad + x1 - x0, pad + y1 - y0), radius=r, fill=alpha)
        sh = sh.filter(ImageFilter.GaussianBlur(blur))
        black = Image.new('RGB', sh.size, (0, 0, 0))
        self.im.paste(black, (x0 - pad, y0 - pad + dy), sh)


def button(c, x, y, label=None, icon=None, on=False, w=None, h=30, f=None):
    f = f or F('Regular', 14)
    tw = c.tw(label, f) if label else 0
    if w is None:
        w = (12 if icon else 16) + (20 if icon else 0) + (6 if icon and label else 0) + tw + (12 if label else 0)
        if icon and not label:
            w = 34
    c.rr((x, y, x + w, y + h), 5, fill=BTNON if on else BTN)
    tx = x + (w - tw) / 2
    if icon:
        gi = glyph(TBG[icon], ink=(31, 75, 150, 255) if on else None)
        ix = x + 10 if label else x + (w - 20) / 2
        c.put(gi, ix, y + (h - 20) / 2)
        tx = ix + 26
    if label:
        c.t(tx, y + h / 2 + 0.5, label, f, (20, 50, 110) if on else TEXT)
    return x + w


def segmented(c, x, y, items, sel, h=30, icons=None):
    f = F('Regular', 14)
    ws = []
    for i, s in enumerate(items):
        ws.append(c.tw(s, f) + 24 + (26 if icons else 0))
    w = sum(ws)
    c.rr((x, y, x + w, y + h), 5, fill=BTN)
    xx = x
    for i, s in enumerate(items):
        if i == sel:
            c.rr((xx + 2, y + 2, xx + ws[i] - 2, y + h - 2), 4, fill=WHITE, outline=(205, 205, 212))
        elif i and i != sel + 1:
            c.d.line((xx, y + 7, xx, y + h - 7), fill=(205, 205, 212))
        tx = xx + 12
        if icons:
            c.put(glyph(TBG[icons[i]], ink=(31, 75, 150, 255) if i == sel else None), tx, y + (h - 20) / 2)
            tx += 26
        c.t(tx, y + h / 2 + 0.5, s, F('Medium' if i == sel else 'Regular', 14), (20, 50, 110) if i == sel else TEXT)
        xx += ws[i]
    return x + w


def search_box(c, x0, y, x1, h=30):
    c.t(x0 - 10, y + h / 2, 'Search', F('Regular', 14), TEXT, 'rm')
    c.d.rectangle((x0, y, x1, y + h), fill=WHITE, outline=(120, 120, 128))


def pane(c, box):
    c.d.rectangle(box, fill=WHITE, outline=LINE)


def tickbox(c, x, y, col, on, s=15):
    if on:
        c.rr((x, y, x + s, y + s), 3, fill=col)
        c.d.line([(x + 3.5, y + 7.8), (x + 6.3, y + 10.6), (x + 11.6, y + 4.6)], fill=WHITE, width=2, joint='curve')
    else:
        c.rr((x, y, x + s, y + s), 3, fill=WHITE, outline=col, width=2)


def menu(c, x, y, title, items, w, hi=None):
    """items: (text, kind) kind in '', 'sep', 'sub', 'tick', 'grey', 'subtick'"""
    f = F('Regular', 14)
    rows = [it for it in items]
    h = 30 + sum(9 if k == 'sep' else 28 for _, k in rows) + 6
    c.shadow((x, y, x + w, y + h), r=8, blur=10, alpha=70, dy=4)
    c.rr((x, y, x + w, y + h), 8, fill=WHITE, outline=(214, 214, 220))
    c.t(x + 14, y + 16, title, F('SemiBold', 13), TEXT2)
    c.d.line((x + 1, y + 30, x + w - 1, y + 30), fill=(232, 232, 236))
    yy = y + 33
    for s, k in rows:
        if k == 'sep':
            c.d.line((x + 10, yy + 4, x + w - 10, yy + 4), fill=(226, 226, 230))
            yy += 9
            continue
        if hi == s:
            c.rr((x + 5, yy, x + w - 5, yy + 26), 5, fill=ACCENT)
        fg = WHITE if hi == s else (TEXT3 if k == 'grey' else TEXT)
        c.t(x + 30, yy + 13.5, s, f, fg)
        if k in ('tick', 'subtick'):
            c.d.line([(x + 11, yy + 13), (x + 15, yy + 17), (x + 22, yy + 9)], fill=fg, width=2, joint='curve')
        if k in ('sub', 'subtick'):
            c.d.line([(x + w - 20, yy + 8), (x + w - 15, yy + 13), (x + w - 20, yy + 18)], fill=fg, width=2)
        yy += 28
    return h


# ------------------------------------------------------------- the data
DEC = 12
TODAY = 17
# (y, m, d, start or None, end, title, calendar, flags)
EVENTS = [
    (2026, 11, 30, '10:00', '11:00', 'Team meeting', 'Work', ''),
    (2026, 12, 1, '18:30', '20:00', 'Choir', 'Personal', 'r'),
    (2026, 12, 3, '16:30', '17:00', 'Dentist', 'Personal', ''),
    (2026, 12, 5, None, None, 'Christmas market', 'Family (Sam)', ''),
    (2026, 12, 7, '10:00', '11:00', 'Team meeting', 'Work', 'r'),
    (2026, 12, 8, '18:30', '20:00', 'Choir', 'Personal', 'r'),
    (2026, 12, 9, '12:30', '13:30', 'Lunch with Sam', 'Personal', ''),
    (2026, 12, 11, '19:00', '23:00', 'Office party', 'Work', ''),
    (2026, 12, 12, '08:00', '12:00', 'Boiler service', 'Home', ''),
    (2026, 12, 14, '10:00', '11:00', 'Team meeting', 'Work', 'r'),
    (2026, 12, 15, '14:00', '15:00', 'Release planning', 'Work', ''),
    (2026, 12, 15, '18:30', '20:00', 'Choir', 'Personal', 'r'),
    (2026, 12, 16, None, None, 'Jo on leave', 'Work', ''),
    (2026, 12, 16, '12:30', '13:30', 'Lunch with Sam', 'Personal', ''),
    (2026, 12, 17, '09:30', '11:00', 'Pi board demo', 'Work', ''),
    (2026, 12, 17, '10:00', '10:30', 'Call with supplier', 'Work', ''),
    (2026, 12, 17, '13:00', '13:45', 'Haircut', 'Personal', ''),
    (2026, 12, 17, '17:00', '18:30', 'School nativity', 'Family (Sam)', ''),
    (2026, 12, 17, '19:30', '22:00', 'Pub quiz', 'Home', ''),
    (2026, 12, 18, '15:00', '16:00', 'Release review', 'Work', ''),
    (2026, 12, 19, '09:00', '10:30', 'Car to garage', 'Home', ''),
    (2026, 12, 21, '10:00', '11:00', 'Team meeting', 'Work', 'r'),
    (2026, 12, 22, '14:00', '15:00', 'Project review', 'Work', 'q'),
    (2026, 12, 22, '18:30', '20:00', 'Choir', 'Personal', 'r'),
    (2026, 12, 23, '10:00', '11:00', 'Pi 5 port review', 'Work', 'r'),
    (2026, 12, 24, None, None, "Christmas at Mum's", 'Family (Sam)', 'span4'),
    (2026, 12, 25, None, None, 'Christmas Day', 'UK bank holidays', ''),
    (2026, 12, 26, None, None, 'Boxing Day', 'UK bank holidays', ''),
    (2026, 12, 28, None, None, 'Boxing Day (substitute day)', 'UK bank holidays', ''),
    (2026, 12, 31, '20:00', '23:59', "New Year's Eve party", 'Home', ''),
    (2027, 1, 1, None, None, "New Year's Day", 'UK bank holidays', ''),
]


def month_days():
    # Monday 30/11/2026 to Sunday 03/01/2027
    out = [(2026, 11, 30)] + [(2026, 12, d) for d in range(1, 32)] + [(2027, 1, d) for d in (1, 2, 3)]
    return out


# ------------------------------------------------------------- the Modern window
WX0, WY0, WX1, WY1 = 99, 46, 1800, 876
TBY = 88


def base():
    im = Image.open(BASE).convert('RGB')
    c = Canvas(im)
    c.d.rectangle((WX0, 84, WX1, WY1), fill=WHITE)
    # the icon bar clock: the mock-ups' time
    c.d.rectangle((1852, 1034, 1900, 1054), fill=im.getpixel((1850, 1030)))
    c.t(1877, 1044, '10:40', F('Regular', 13.5), (40, 44, 52), 'mm')
    return c


def toolbar_calendar(c, view, title):
    x = 110
    x = segmented(c, x, TBY, ['Mail', 'Calendar'], 1, icons=['mail', 'calendar']) + 18
    c.d.line((x - 9, TBY + 4, x - 9, TBY + 26), fill=LINE2)
    x = button(c, x, TBY, 'New event', 'newevent') + 8
    x = button(c, x, TBY, 'Today', 'today') + 8
    x = button(c, x, TBY, None, 'prev') + 4
    x = button(c, x, TBY, None, 'next') + 18
    c.t(x, TBY + 15, title, F('SemiBold', 18), TEXT)
    segmented(c, 1180, TBY, ['Day', 'Week', 'Month', 'List'], view)
    search_box(c, 1548, TBY, 1789)


def left_pane(c, sel_days=None, x0=110, y0=128, x1=380, y1=812, mini_month=True):
    pane(c, (x0, y0, x1, y1))
    y = y0 + 10
    if mini_month:
        c.t(x0 + 12, y + 10, 'December 2026', F('SemiBold', 14), TEXT)
        c.put(glyph(G_prev, px=16), x1 - 52, y + 2)
        c.put(glyph(G_next, px=16), x1 - 28, y + 2)
        y += 28
        cw = (x1 - x0 - 16) / 7
        for i, s in enumerate('MTWTFSS'):
            c.t(x0 + 8 + cw * i + cw / 2, y + 9, s, F('Medium', 12), TEXT3, 'mm')
        y += 22
        days = month_days()
        busy = {(e[0], e[1], e[2]) for e in EVENTS if CAL.get(e[6])}
        for i, (yy, mm, dd) in enumerate(days):
            col, row = i % 7, i // 7
            cx = x0 + 8 + cw * col + cw / 2
            cy = y + row * 25 + 10
            if sel_days and (yy, mm, dd) in sel_days:
                if col == 0 or (yy, mm, dd) == sel_days[0]:
                    c.rr((x0 + 8 + cw * col + 2, cy - 11, x0 + 8 + cw * 7 - 2, cy + 11), 6, fill=SEL)
            if (mm, dd) == (DEC, TODAY):
                c.d.ellipse((cx - 11, cy - 11, cx + 11, cy + 11), fill=ACCENT)
                c.t(cx, cy, str(dd), F('SemiBold', 12.5), WHITE, 'mm')
            else:
                c.t(cx, cy, str(dd), F('Regular', 12.5), TEXT if mm == DEC else TEXT3, 'mm')
            if (yy, mm, dd) in busy and (mm, dd) != (DEC, TODAY):
                c.d.ellipse((cx - 1.5, cy + 9, cx + 1.5, cy + 12), fill=TEXT3)
        y += 5 * 25 + 14
        c.d.line((x0 + 10, y, x1 - 10, y), fill=LINE)
        y += 14
    groups = [('andy@example.org', [('Personal', True), ('Work', True), ('Family (Sam)', True)]),
              ('Home (example.net)', [('Home', True), ('Birthdays', False)]),
              ('On this computer', [('Local', True)]),
              ('Subscribed', [('UK bank holidays', True)])]
    for acct, cals in groups:
        c.put(glyph(G_next, px=12, ink=(120, 120, 128, 255)).rotate(-90), x0 + 8, y + 3)
        c.t(x0 + 26, y + 9, acct, F('SemiBold', 13.5), TEXT)
        y += 24
        for name, on in cals:
            tickbox(c, x0 + 28, y + 2, CAL[name], on)
            c.t(x0 + 52, y + 10, name, F('Regular', 14), TEXT if on else TEXT3)
            if name == 'Birthdays':
                c.t(x1 - 12, y + 10, 'read only', F('Regular', 12), TEXT3, 'rm')
            y += 24
        y += 8
    return y


def status(c, s):
    c.t(114, 858, s, F('Regular', 14), TEXT)


def chip_timed(c, x, y, w, ev, f):
    col = CAL[ev[6]]
    q = 'q' in ev[7]
    c.d.ellipse((x + 4, y + 6, x + 11, y + 13), fill=WHITE if q else col, outline=col, width=2 if q else 1)
    s = '%s %s' % (ev[3], ev[5])
    while c.tw(s, f) > w - 20 and len(s) > 4:
        s = s[:-2] + '…'
    c.t(x + 16, y + 9.5, s, f, TEXT2 if q else TEXT)


def chip_allday(c, x, y, w, ev, f, cont_l=False, cont_r=False):
    col = CAL[ev[6]]
    c.rr((x + 2, y, x + w - 2, y + 19), 4, fill=tint(col, 0.22))
    c.d.rectangle((x + 2, y, x + 5, y + 19), fill=col)
    c.t(x + 10, y + 9.5, ev[5], F('Medium', 12.5), dark(col, 0.45))


# ------------------------------------------------------------- 1: Month
def month_view(c, x0, y0, x1, y1, f=None, classic=False):
    f = f or F('Regular', 12.5)
    hh = 28
    days = month_days()
    rows = 5
    cw = (x1 - x0) / 7.0
    rh = (y1 - y0 - hh) / rows
    d = c.d
    if classic:
        d.rectangle((x0, y0, x1, y0 + hh), fill=(221, 221, 221))
    else:
        d.rectangle((x0 + 1, y0 + 1, x1 - 1, y0 + hh), fill=HEAD)
    for i, s in enumerate(['Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday']):
        c.t(x0 + cw * i + 10, y0 + hh / 2 + 1, s, F('libr' if classic else 'Medium', 18 if classic else 13), (0, 0, 0) if classic else TEXT2)
    gl = (153, 153, 153) if classic else (232, 232, 236)
    for r in range(rows + 1):
        d.line((x0, y0 + hh + r * rh, x1, y0 + hh + r * rh), fill=gl)
    for i in range(1, 7):
        d.line((x0 + cw * i, y0 + hh, x0 + cw * i, y1), fill=gl)
    for i, (yy, mm, dd) in enumerate(days):
        col, row = i % 7, i // 7
        cx0 = x0 + cw * col
        cy0 = y0 + hh + row * rh
        if col >= 5 and not classic:
            d.rectangle((cx0 + 1, cy0 + 1, cx0 + cw - 1, cy0 + rh - 1), fill=(250, 250, 251))
        lab = str(dd) if not (dd == 1) else ('1 %s' % ('Dec' if mm == 12 else 'Jan'))
        if (mm, dd) == (DEC, TODAY):
            if classic:
                d.rectangle((cx0 + 1, cy0 + 1, cx0 + cw - 1, cy0 + rh - 1), outline=(0, 68, 153), width=3)
                c.t(cx0 + 10, cy0 + 16, lab, F('libb', 18), (0, 0, 0))
            else:
                d.rectangle((cx0 + 1, cy0 + 1, cx0 + cw - 1, cy0 + rh - 1), fill=(244, 248, 255))
                c.d.ellipse((cx0 + 5, cy0 + 4, cx0 + 29, cy0 + 28), fill=ACCENT)
                c.t(cx0 + 17, cy0 + 16, lab, F('SemiBold', 13), WHITE, 'mm')
        else:
            c.t(cx0 + 10, cy0 + 16, lab, F('libr', 18) if classic else F('Medium', 13),
                ((119, 119, 119) if mm != DEC else (0, 0, 0)) if classic else (TEXT if mm == DEC else TEXT3))
        evs = [e for e in EVENTS if (e[0], e[1], e[2]) == (yy, mm, dd)]
        # spans that started earlier
        spans = [e for e in EVENTS if 'span' in e[7]]
        lines = []
        for e in spans:
            n = int(e[7][4:])
            import datetime
            s = datetime.date(e[0], e[1], e[2])
            t = datetime.date(yy, mm, dd)
            if 0 <= (t - s).days < n:
                lines.append(('span', e, (t - s).days == 0 or col == 0))
        for e in sorted(evs, key=lambda e: (e[3] is not None, e[3] or '')):
            if 'span' in e[7]:
                continue
            lines.append(('ad' if e[3] is None else 'tm', e, True))
        cap = int((rh - 30) // 21)
        show = lines if len(lines) <= cap else lines[:cap - 1]
        yy0 = cy0 + 30
        for kind, e, first in show:
            if kind == 'span':
                col_ = CAL[e[6]]
                if classic:
                    d.rectangle((cx0, yy0, cx0 + cw, yy0 + 19), fill=col_)
                    if first:
                        c.t(cx0 + 8, yy0 + 10, e[5], F('libr', 16), (0, 0, 0))
                else:
                    d.rectangle((cx0, yy0, cx0 + cw + 1, yy0 + 19), fill=tint(col_, 0.22))
                    if first:
                        d.rectangle((cx0 + 2, yy0, cx0 + 5, yy0 + 19), fill=col_)
                        c.t(cx0 + 10, yy0 + 9.5, e[5], F('Medium', 12.5), dark(col_, 0.45))
            elif kind == 'ad':
                if classic:
                    d.rectangle((cx0 + 3, yy0, cx0 + cw - 3, yy0 + 19), fill=CAL[e[6]])
                    c.t(cx0 + 8, yy0 + 10, e[5], F('libr', 16), WHITE)
                else:
                    chip_allday(c, cx0 + 2, yy0, cw - 4, e, f)
            else:
                if classic:
                    q = 'q' in e[7]
                    d.rectangle((cx0 + 6, yy0 + 5, cx0 + 15, yy0 + 14), fill=WHITE if q else CAL[e[6]], outline=CAL[e[6]] if q else (0, 0, 0))
                    s = '%s %s' % (e[3], e[5])
                    while c.tw(s, F('libr', 16)) > cw - 26:
                        s = s[:-2] + '…'
                    c.t(cx0 + 20, yy0 + 10, s, F('libr', 16), (0, 0, 0))
                else:
                    chip_timed(c, cx0 + 4, yy0, cw - 8, e, f)
            yy0 += 21
        if len(lines) > cap:
            c.t(cx0 + 10, yy0 + 9, '+%d more' % (len(lines) - len(show)), F('libr', 16) if classic else F('SemiBold', 12.5),
                (0, 68, 153) if classic else ACCENT)


def mock_month():
    c = base()
    toolbar_calendar(c, 2, 'December 2026')
    left_pane(c)
    pane(c, (390, 128, 1790, 812))
    month_view(c, 390, 128, 1790, 812)
    status(c, 'andy@example.org and Home (example.net) synchronised at 10:38.   30 events in December.   '
              'Project review is waiting for your answer.')
    c.im.save(os.path.join(OUT, '1-calendar-month.png'))
    print('wrote 1-calendar-month.png')


# ------------------------------------------------------------- 2: Week
def hm(s):
    h, m = s.split(':')
    return int(h) + int(m) / 60.0


def week_view(c, x0, y0, x1, y1, first=14):
    d = c.d
    tcol = 62
    hh = 46
    ad = 28
    days = [(2026, 12, d_) for d_ in range(first, first + 7)]
    cw = (x1 - x0 - tcol) / 7.0
    h0, h1 = 8, 21
    ph = (y1 - y0 - hh - ad) / float(h1 - h0)
    d.rectangle((x0 + 1, y0 + 1, x1 - 1, y0 + hh), fill=HEAD)
    names = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun']
    for i, (yy, mm, dd) in enumerate(days):
        cx = x0 + tcol + cw * i
        if dd == TODAY:
            c.t(cx + 12, y0 + 15, names[i], F('SemiBold', 12.5), ACCENT)
            c.d.ellipse((cx + 10, y0 + 24, cx + 34, y0 + 46 - 2), fill=ACCENT)
            c.t(cx + 22, y0 + 34, str(dd), F('SemiBold', 13.5), WHITE, 'mm')
        else:
            c.t(cx + 12, y0 + 15, names[i], F('Medium', 12.5), TEXT2)
            c.t(cx + 12, y0 + 34, str(dd), F('SemiBold', 15), TEXT)
    gy = y0 + hh
    c.t(x0 + tcol - 8, gy + ad / 2, 'all day', F('Regular', 11.5), TEXT3, 'rm')
    d.line((x0, gy, x1, gy), fill=LINE)
    d.line((x0, gy + ad, x1, gy + ad), fill=LINE2)
    top = gy + ad
    for i in range(7):
        cx = x0 + tcol + cw * i
        d.line((cx, y0 + 4, cx, y1), fill=(232, 232, 236))
        if i >= 5:
            d.rectangle((cx + 1, top + 1, cx + cw - 1, y1 - 1), fill=(250, 250, 251))
    for h in range(h0, h1):
        y = top + (h - h0) * ph
        d.line((x0 + tcol - 4, y, x1, y), fill=(232, 232, 236))
        if h > h0:
            c.t(x0 + tcol - 8, y, '%02d:00' % h, F('Regular', 12), TEXT3, 'rm')
        d.line((x0 + tcol, y + ph / 2, x1, y + ph / 2), fill=(244, 244, 246))
    # all-day row
    for e in EVENTS:
        if e[3] is None and (e[0], e[1], e[2]) in days:
            i = days.index((e[0], e[1], e[2]))
            chip_allday(c, x0 + tcol + cw * i + 2, gy + 4, cw - 4, e, F('Regular', 12.5))
    boxes = {}
    for e in EVENTS:
        if e[3] is None or (e[0], e[1], e[2]) not in days:
            continue
        i = days.index((e[0], e[1], e[2]))
        s, t = hm(e[3]), min(hm(e[4]), h1)
        # side by side where two overlap
        lane, lanes = 0, 1
        for o in EVENTS:
            if o is e or o[3] is None or (o[0], o[1], o[2]) != (e[0], e[1], e[2]):
                continue
            if hm(o[3]) < t and hm(o[4]) > s:
                lanes = 2
                lane = 1 if hm(o[3]) < s or (hm(o[3]) == s and EVENTS.index(o) < EVENTS.index(e)) else 0
        cx = x0 + tcol + cw * i + 3
        w = (cw - 8) / lanes
        bx0 = cx + lane * w
        by0 = top + (s - h0) * ph + 1
        by1 = top + (t - h0) * ph - 2
        col = CAL[e[6]]
        q = 'q' in e[7]
        c.rr((bx0, by0, bx0 + w - 2, by1), 5, fill=WHITE if q else tint(col, 0.18), outline=col if q else None)
        d.rectangle((bx0, by0 + 1, bx0 + 3, by1 - 1), fill=col)
        c.t(bx0 + 10, by0 + 11, e[5], F('SemiBold', 12.5), dark(col, 0.4))
        if by1 - by0 > 34:
            c.t(bx0 + 10, by0 + 28, '%s to %s' % (e[3], e[4]), F('Regular', 12), dark(col, 0.25))
        if 'r' in e[7] and by1 - by0 > 34:
            c.t(bx0 + w - 10, by0 + 11, '↻', F('Regular', 13), dark(col, 0.25), 'rm')
        boxes[e[5], e[2]] = (bx0, by0, bx0 + w, by1)
    # now: Thursday 10:40
    ny = top + (10 + 40 / 60.0 - h0) * ph
    i = 3
    d.line((x0 + tcol + cw * i, ny, x0 + tcol + cw * (i + 1), ny), fill=(220, 40, 40), width=2)
    d.ellipse((x0 + tcol + cw * i - 5, ny - 5, x0 + tcol + cw * i + 5, ny + 5), fill=(220, 40, 40))
    return boxes


def pointer(c, x, y):
    pts = [(0, 0), (0, 17), (4.5, 13), (7.5, 20), (10, 19), (7, 12.5), (12.5, 12.5)]
    c.d.polygon([(x + a, y + b) for a, b in pts], fill=(20, 60, 160), outline=WHITE)


def mock_week():
    c = base()
    toolbar_calendar(c, 1, '14 to 20 December 2026')
    sel = [(2026, 12, d_) for d_ in range(14, 21)]
    left_pane(c, sel)
    pane(c, (390, 128, 1790, 812))
    boxes = week_view(c, 390, 128, 1790, 812)
    bx0, by0, bx1, by1 = boxes['Haircut', 17]
    px, py = int(bx0 + 70), int(by0 + 20)
    h = menu(c, px - 40, py - 10, 'Haircut', [('Open…', ''), ('Duplicate', ''), ('Delete', ''), ('', 'sep'),
             ('Calendar', 'sub'), ('Show as', 'sub'), ('Reminder', 'sub'), ('', 'sep'),
             ('Email the invitees…', 'grey'), ('Copy as text', ''), ('', 'sep'), ('New event here…', '')],
             220, hi='Calendar')
    sy = py - 10 + 33 + 3 * 28 + 9 - 30
    menu(c, px - 40 + 222, sy, 'Calendar', [('Personal', 'tick'), ('Work', ''), ('Family (Sam)', ''), ('Home', ''),
         ('Local', '')], 190)
    pointer(c, px - 40 + 150, py - 10 + 33 + 3 * 28 + 9 + 12)
    status(c, 'Thursday 17/12/2026, 10:40.   Next: Call with supplier ends at 10:30; Haircut at 13:00.   '
              'Menu on an event works on that event; on empty time it offers New event there.')
    c.im.save(os.path.join(OUT, '2-calendar-week-menu.png'))
    print('wrote 2-calendar-week-menu.png')


# ------------------------------------------------------------- 3: event window
def field(c, x, y, w, s, h=28, ph=False):
    c.d.rectangle((x, y, x + w, y + h), fill=WHITE, outline=(170, 170, 178))
    c.t(x + 8, y + h / 2 + 0.5, s, F('Regular', 14), TEXT3 if ph else TEXT)


def popup(c, x, y, w, s, h=28, swatch=None):
    c.rr((x, y, x + w, y + h), 5, fill=BTN)
    tx = x + 10
    if swatch:
        c.rr((x + 10, y + 8, x + 22, y + 20), 3, fill=swatch)
        tx += 20
    c.t(tx, y + h / 2 + 0.5, s, F('Regular', 14), TEXT)
    c.d.line([(x + w - 20, y + 11), (x + w - 15, y + 16), (x + w - 10, y + 11)], fill=TEXT2, width=2)


def checkbox(c, x, y, on, s):
    c.rr((x, y, x + 16, y + 16), 3, fill=ACCENT if on else WHITE, outline=ACCENT if on else (150, 150, 158))
    if on:
        c.d.line([(x + 4, y + 8), (x + 7, y + 11), (x + 12, y + 5)], fill=WHITE, width=2)
    c.t(x + 24, y + 8.5, s, F('Regular', 14), TEXT)


def window(c, x0, y0, x1, y1, title):
    c.shadow((x0, y0, x1, y1), r=8, blur=16, alpha=80, dy=8)
    c.rr((x0, y0, x1, y1), 8, fill=WHITE, outline=(200, 200, 206))
    c.t((x0 + x1) / 2, y0 + 17, title, F('Medium', 14), TEXT, 'mm')
    c.d.line([(x0 + 14, y0 + 12), (x0 + 24, y0 + 22)], fill=(110, 110, 118), width=2)
    c.d.line([(x0 + 24, y0 + 12), (x0 + 14, y0 + 22)], fill=(110, 110, 118), width=2)
    c.d.line((x0 + 1, y0 + 34, x1 - 1, y0 + 34), fill=(234, 234, 238))


def mock_event():
    c = base()
    toolbar_calendar(c, 1, '21 to 27 December 2026')
    left_pane(c, [(2026, 12, d_) for d_ in range(21, 28)])
    pane(c, (390, 128, 1790, 812))
    week_view(c, 390, 128, 1790, 812, first=21)
    x0, y0, x1, y1 = 600, 132, 1220, 868
    window(c, x0, y0, x1, y1, 'Event: Pi 5 port review')
    lx = x0 + 120
    fx = x0 + 134
    fw = x1 - fx - 24
    y = y0 + 52
    lab = lambda yy, s: c.t(lx, yy + 14, s, F('Regular', 14), TEXT2, 'rm')
    lab(y, 'Title')
    field(c, fx, y, fw, 'Pi 5 port review')
    y += 40
    lab(y, 'Where')
    field(c, fx, y, fw, 'Meeting room 2, or https://meet.example.org/pr')
    y += 48
    lab(y, 'Starts')
    field(c, fx, y, 116, '23/12/2026')
    field(c, fx + 124, y, 66, '10:00')
    checkbox(c, fx + 214, y + 6, False, 'All day')
    y += 38
    lab(y, 'Ends')
    field(c, fx, y, 116, '23/12/2026')
    field(c, fx + 124, y, 66, '11:00')
    c.t(fx + 214, y + 14, 'London time (GMT)', F('Regular', 13), TEXT3)
    y += 48
    lab(y, 'Repeats')
    popup(c, fx, y, 230, 'Every week on Wednesday')
    c.t(fx + 244, y + 14, 'until', F('Regular', 14), TEXT2)
    popup(c, fx + 286, y, fw - 286, 'No end')
    y += 38
    lab(y, 'Reminder')
    popup(c, fx, y, 230, '15 minutes before')
    c.t(fx + 244, y + 14, 'by !Alarm', F('Regular', 13), TEXT3)
    y += 38
    lab(y, 'Calendar')
    popup(c, fx, y, 230, 'Work', swatch=CAL['Work'])
    c.t(fx + 244, y + 14, 'Show as', F('Regular', 14), TEXT2)
    popup(c, fx + 310, y, fw - 310, 'Busy')
    y += 48
    lab(y, 'Invitees')
    lh = 4 * 28 + 4
    c.d.rectangle((fx, y, fx + fw, y + lh), fill=WHITE, outline=(170, 170, 178))
    rows = [('You', 'andy@example.org', 'Organiser', (110, 110, 118)),
            ('Sam Taylor', 'sam@example.org', 'Accepted', (26, 127, 55)),
            ('Jo Patel', 'jo@example.net', 'Tentative', (190, 120, 0)),
            ('Chris Lee', 'chris@example.com', 'No answer yet', TEXT3)]
    for i, (n, a, st, col) in enumerate(rows):
        ry = y + 2 + i * 28
        if i == 2:
            c.d.rectangle((fx + 1, ry, fx + fw - 1, ry + 27), fill=SEL)
        c.t(fx + 10, ry + 14, n, F('Medium', 14), TEXT)
        c.t(fx + 10 + c.tw(n, F('Medium', 14)) + 8, ry + 14, a, F('Regular', 13), TEXT3)
        c.d.ellipse((fx + fw - 128, ry + 10, fx + fw - 120, ry + 18), fill=col)
        c.t(fx + fw - 112, ry + 14, st, F('Regular', 13), TEXT2)
    y += lh + 8
    field(c, fx, y, fw - 70, 'Add someone by name or address', ph=True)
    button(c, fx + fw - 62, y, 'Add', h=28, w=62)
    y += 46
    lab(y, 'Notes')
    nh = 104
    c.d.rectangle((fx, y, fx + fw, y + nh), fill=WHITE, outline=(170, 170, 178))
    for i, s in enumerate(['Agenda:', '  1. Where the Pi 5 port stands', '  2. Dates for the January release',
                           '  3. Anything else']):
        c.t(fx + 8, y + 14 + i * 21, s, F('Regular', 14), TEXT)
    y = y1 - 50
    c.d.line((x0 + 1, y - 10, x1 - 1, y - 10), fill=(234, 234, 238))
    button(c, x0 + 20, y, 'Delete', w=90)
    c.t(x0 + 120, y + 15, 'Saving sends the change to the invitees.', F('Regular', 13), TEXT3)
    button(c, x1 - 20 - 120 - 10 - 90, y, 'Cancel', w=90)
    c.rr((x1 - 20 - 120, y, x1 - 20, y + 30), 5, fill=ACCENT)
    c.t(x1 - 80, y + 15.5, 'Save and send', F('Medium', 14), WHITE, 'mm')
    status(c, 'A double-click on an event, or Open… on its menu, opens it in a window of its own.')
    c.im.save(os.path.join(OUT, '3-event-window.png'))
    print('wrote 3-event-window.png')


# ------------------------------------------------------------- 4: invitation in a message
def mock_invite():
    c = base()
    x = 110
    x = segmented(c, x, TBY, ['Mail', 'Calendar'], 0, icons=['mail', 'calendar']) + 18
    c.d.line((x - 9, TBY + 4, x - 9, TBY + 26), fill=LINE2)
    for lab, ic in [('Get Mail', 'getmail'), ('Write', 'write'), ('Reply', 'reply'), ('Reply All', 'replyall'),
                    ('Forward', 'forward'), ('Delete', 'delete'), ('Read', 'read')]:
        x = button(c, x, TBY, lab, ic) + 8
    search_box(c, 1548, TBY, 1789)
    pane(c, (110, 128, 380, 812))
    y = 138
    tree = [(0, 'andy@example.org', True), (1, 'Inbox (2)', False), (1, 'Drafts', False), (1, 'Sent', False),
            (1, 'Junk', False), (1, 'Trash', False), (1, 'Projects', False), (2, 'RISC OS', False),
            (0, 'Home (example.net)', True), (1, 'Inbox', False), (1, 'Sent', False), (1, 'Trash', False)]
    for lvl, s, acct in tree:
        if s == 'Inbox (2)':
            c.d.rectangle((111, y - 1, 379, y + 21), fill=SEL)
        if acct:
            c.put(glyph(G_next, px=12, ink=(120, 120, 128, 255)).rotate(-90), 116, y + 4)
        c.t(122 + 16 * lvl + (12 if acct else 0), y + 10, s, F('SemiBold' if acct else 'Regular', 14), TEXT)
        y += 22 if not acct else 24
    pane(c, (390, 128, 1050, 812))
    c.d.rectangle((391, 129, 1049, 150), fill=HEAD)
    for xx, s in ((406, 'From'), (606, 'Subject'), (891, 'Date')):
        c.t(xx, 140, s, F('Regular', 14), TEXT)
    rows = [('Sam Taylor', 'Invitation: Project review', '18/12/2026 09:12', True, True),
            ('Bob', 'Newest: the long one', '18/12/2026 23:59', False, False),
            ('News', 'HTML only - newsletter', '17/12/2026 18:00', True, False),
            ('Carol "C"', 'Multipart - alternative', '16/12/2026 14:00', False, False),
            ('Renée François', 'Café crème à la carte', '15/12/2026 10:30', False, False),
            ('Alice Example', 'First message, plain text', '14/12/2026 09:12', False, False)]
    y = 161
    for i, (fr, su, da, unread, inv) in enumerate(rows):
        if i == 0:
            c.d.rectangle((391, y - 10, 1049, y + 11), fill=SEL)
        f = F('SemiBold' if unread else 'Regular', 14)
        c.t(406, y, fr, f, TEXT)
        sx = 606
        if inv:
            c.put(glyph(G_cal, px=16), sx, y - 8)
            sx += 21
        c.t(sx, y, su, f, TEXT)
        c.t(891, y, da, f, TEXT)
        y += 22
    pane(c, (1060, 128, 1790, 812))
    hx = 1076
    for i, s in enumerate(['From: Sam Taylor <sam@example.org>', 'To: andy@example.org, jo@example.net, chris@example.com',
                           'Date: Fri, 18 Dec 2026 09:12:00 +0000', 'Subject: Invitation: Project review']):
        c.t(hx, 145 + i * 22, s, F('Regular', 14), TEXT2)
    # the invitation card
    cx0, cy0, cx1, cy1 = 1074, 236, 1776, 500
    c.rr((cx0, cy0, cx1, cy1), 8, fill=(250, 251, 253), outline=(214, 220, 230))
    col = CAL['Work']
    c.rr((cx0 + 18, cy0 + 18, cx0 + 98, cy0 + 106), 8, fill=WHITE, outline=(214, 220, 230))
    c.d.rounded_rectangle((cx0 + 18, cy0 + 18, cx0 + 98, cy0 + 42), radius=8, fill=(200, 40, 40), corners=(True, True, False, False))
    c.t(cx0 + 58, cy0 + 31, 'TUE', F('SemiBold', 12.5), WHITE, 'mm')
    c.t(cx0 + 58, cy0 + 68, '22', F('SemiBold', 30), TEXT, 'mm')
    c.t(cx0 + 58, cy0 + 95, 'December', F('Regular', 12), TEXT2, 'mm')
    tx = cx0 + 120
    c.t(tx, cy0 + 30, 'Project review', F('SemiBold', 18), TEXT)
    c.t(tx, cy0 + 56, 'Tuesday 22/12/2026, 14:00 to 15:00, every week', F('Regular', 14), TEXT)
    c.t(tx, cy0 + 78, 'Meeting room 2, or https://meet.example.org/pr', F('Regular', 14), TEXT2)
    c.t(tx, cy0 + 100, 'Organiser Sam Taylor.  Invitees: you, Jo Patel, Chris Lee', F('Regular', 14), TEXT2)
    c.d.ellipse((tx, cy0 + 122, tx + 10, cy0 + 132), fill=(26, 127, 55))
    c.t(tx + 18, cy0 + 127, 'You are free then.  Later that day: Choir at 18:30.', F('Regular', 13.5), (20, 100, 45))
    by = cy0 + 154
    bx = tx
    c.rr((bx, by, bx + 110, by + 32), 5, fill=(26, 127, 55))
    c.t(bx + 55, by + 16, 'Accept', F('Medium', 14), WHITE, 'mm')
    bx += 120
    button(c, bx, by, 'Tentative', w=110, h=32)
    bx += 120
    button(c, bx, by, 'Decline', w=110, h=32)
    bx += 130
    c.t(bx, by + 16, 'Into', F('Regular', 14), TEXT2)
    popup(c, bx + 38, by + 2, 150, 'Work', swatch=col)
    checkbox(c, tx, by + 52, True, 'Send Sam a reply')
    c.t(tx, by + 86, 'Menu on the card: Reply with a note…, Suggest another time…, Show in Calendar',
        F('Regular', 13), TEXT3)
    body = ['Hi all,', '', 'Weekly review of the release, starting next Tuesday.  The agenda is in the event.', '',
            'Sam', '', '(invite.ics, 2 KB, text/calendar; method REQUEST)']
    for i, s in enumerate(body):
        c.t(hx, cy1 + 30 + i * 22, s, F('Regular', 14), TEXT3 if s.startswith('(') else TEXT)
    status(c, 'andy@example.org (connected):  6 messages.   2 unread in Inbox.   1 invitation to answer.   Last checked 10:38.')
    c.im.save(os.path.join(OUT, '4-invitation-in-message.png'))
    print('wrote 4-invitation-in-message.png')


# ------------------------------------------------------------- 5: Classic
CW = ["#FFFFFF", "#DDDDDD", "#BBBBBB", "#999999", "#777777", "#555555", "#333333", "#000000",
      "#004499", "#EEEE00", "#00CC00", "#DD0000", "#EEEEBB", "#558800", "#FFBB00", "#00BBFF"]


def mock_classic():
    global CAL
    keep = CAL
    # flat colours from the Wimp's sixteen where one is near, as 5.30 artwork would be
    CAL = {'Personal': (0, 68, 153), 'Work': (85, 136, 0), 'Family (Sam)': (221, 119, 0), 'Home': (136, 68, 170),
           'Birthdays': (0, 153, 170), 'Local': (119, 119, 119), 'UK bank holidays': (221, 0, 0)}
    im = Image.new('RGB', (1920, 1080), '#777799')
    c = Canvas(im)
    d = c.d
    f = F('libr', 20)
    fs = F('libr', 18)

    def bevel(x0, y0, x1, y1, fill, out=True):
        d.rectangle([x0, y0, x1, y1], fill=fill)
        hi, lo = (CW[0], CW[4]) if out else (CW[4], CW[0])
        d.line([x0, y0, x1, y0], fill=hi, width=2)
        d.line([x0, y0, x0, y1], fill=hi, width=2)
        d.line([x0, y1, x1, y1], fill=lo, width=2)
        d.line([x1, y0, x1, y1], fill=lo, width=2)

    d.rectangle([0, 990, 1920, 1080], fill=CW[2])
    d.line([0, 990, 1920, 990], fill=CW[0], width=2)
    for i, nm in enumerate(['SDCard', 'HardDisc4', 'RAM', 'Network']):
        x = 20 + i * 120
        bevel(x + 26, 1000, x + 82, 1044, CW[1])
        d.text((x + 54, 1060), nm, fill='black', font=fs, anchor='mm')
    # !Mail on the right of the icon bar
    gx = 1700
    c.put(glyph(TB['g_unread'], 'mc', 48), gx, 998)
    d.text((gx + 24, 1060), 'Mail', fill='black', font=fs, anchor='mm')
    d.text((1840, 1030), '10:40', fill='black', font=fs, anchor='mm')

    x0, y0, x1, y1 = 40, 30, 1880, 960
    tb = 44
    d.rectangle([x0, y0, x1, y0 + tb], fill=CW[12], outline=CW[7], width=2)
    for bx in (x0, x0 + tb):
        bevel(bx, y0, bx + tb - 2, y0 + tb, CW[1])
    d.rectangle([x0 + 18, y0 + 14, x0 + 28, y0 + 24], outline='black', width=2)
    d.line([x0 + tb + 14, y0 + 12, x0 + tb + 30, y0 + 28], fill='black', width=2)
    d.line([x0 + tb + 14, y0 + 28, x0 + tb + 30, y0 + 12], fill='black', width=2)
    d.text(((x0 + x1) // 2, y0 + 22), 'Mail: Calendar', fill='black', font=f, anchor='mm')
    bevel(x1 - tb, y0, x1, y0 + tb, CW[1])
    bevel(x1 - 2 * tb, y0, x1 - tb - 2, y0 + tb, CW[1])
    d.rectangle([x1 - 2 * tb + 14, y0 + 14, x1 - 2 * tb + 28, y0 + 28], outline='black', width=2)
    # toolbar
    ty = y0 + tb
    th = 66
    d.rectangle([x0, ty, x1, ty + th], fill=CW[1], outline=CW[7], width=2)
    x = x0 + 12
    y = ty + 9

    def tbtn(x, icon, label, on=False, w=None):
        lw = d.textlength(label, font=fs) if label else 0
        w = w or (int(lw) + 62 if label else 50)
        bevel(x, y, x + w, y + 48, CW[3] if on else CW[1], out=not on)
        gi = glyph(TBG[icon], 'mc', 32)
        c.put(gi, x + 8, y + 8)
        if label:
            d.text((x + 48, y + 25), label, fill='black', font=fs, anchor='lm')
        return x + w + 6

    x = tbtn(x, 'mail', 'Mail')
    x = tbtn(x, 'calendar', 'Calendar', on=True) + 10
    d.line([x - 8, y + 4, x - 8, y + 44], fill=CW[3], width=2)
    d.line([x - 6, y + 4, x - 6, y + 44], fill=CW[0], width=2)
    x = tbtn(x, 'newevent', 'New event')
    x = tbtn(x, 'today', 'Today')
    x = tbtn(x, 'prev', None)
    x = tbtn(x, 'next', None) + 16
    d.text((x, y + 25), 'December 2026', fill='black', font=F('libb', 24), anchor='lm')
    x = 1300
    for i, s in enumerate(['Day', 'Week', 'Month', 'List']):
        w = int(d.textlength(s, font=fs)) + 28
        bevel(x, y + 4, x + w, y + 44, CW[3] if s == 'Month' else CW[1], out=s != 'Month')
        d.text((x + w / 2, y + 25), s, fill='black', font=fs, anchor='mm')
        x += w + 4
    # writable search field
    bevel(1620, y + 4, x1 - 14, y + 44, CW[0], out=False)
    d.text((1632, y + 25), 'Search', fill=CW[4], font=fs, anchor='lm')
    wy = ty + th
    d.rectangle([x0, wy, x1, y1], fill=CW[1], outline=CW[7], width=2)
    # calendars pane: a sunken white well
    lx0, lx1 = x0 + 12, x0 + 330
    bevel(lx0, wy + 12, lx1, y1 - 56, CW[0], out=False)
    yy = wy + 28
    groups = [('andy@example.org', [('Personal', True), ('Work', True), ('Family (Sam)', True)]),
              ('Home (example.net)', [('Home', True), ('Birthdays', False)]),
              ('On this computer', [('Local', True)]),
              ('Subscribed', [('UK bank holidays', True)])]
    for acct, cals in groups:
        d.text((lx0 + 14, yy), acct, fill='black', font=F('libb', 18), anchor='lm')
        yy += 30
        for name, on in cals:
            # an option icon (sunken box, tick when on), then the colour
            bevel(lx0 + 20, yy - 11, lx0 + 42, yy + 11, CW[0], out=False)
            if on:
                d.line([(lx0 + 24, yy), (lx0 + 30, yy + 6), (lx0 + 39, yy - 7)], fill='black', width=3)
            d.rectangle([lx0 + 52, yy - 8, lx0 + 68, yy + 8], fill=CAL[name], outline='black')
            d.text((lx0 + 78, yy), name, fill='black' if on else CW[4], font=fs, anchor='lm')
            yy += 30
        yy += 10
    # month well
    mx0, mx1 = lx1 + 12, x1 - 12
    bevel(mx0, wy + 12, mx1, y1 - 56, CW[0], out=False)
    month_view(c, mx0 + 3, wy + 15, mx1 - 2, y1 - 59, classic=True)
    # vertical scroll bar
    # status line
    d.text((x0 + 16, y1 - 28), 'andy@example.org and Home (example.net) synchronised at 10:38.   30 events in December.',
           fill='black', font=fs, anchor='lm')
    d.text((x0, 1015 - 44 + 0), '', font=fs)
    CAL = keep
    im.save(os.path.join(OUT, '5-classic-month.png'))
    print('wrote 5-classic-month.png')


mock_month()
mock_week()
mock_event()
mock_invite()
mock_classic()
