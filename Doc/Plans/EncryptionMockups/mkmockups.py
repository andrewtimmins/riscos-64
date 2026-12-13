#!/usr/bin/env python3
"""Mock-ups for Doc/Plans/FSFeatures 3 (disc encryption and quotas): the
Discs page (Configure's disc manager) and the Users page as they are,
with what encryption and quotas add.  Drawn with DiscManagerMockups'
furniture (OS units, 2 a pixel, the standard Wimp colours) so they sit
beside that page's mock-ups and the screenshots of the real pages.
python3 -I mkmockups.py OUTDIR; then convert each .svg to .png."""
import importlib.util, os, sys

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("dm", os.path.join(here, "..", "DiscManagerMockups", "mkmockups.py"))
dm = importlib.util.module_from_spec(spec)
sys.argv = [sys.argv[0], os.path.join(OUT, "dm-unused")]
spec.loader.exec_module(dm)
W, S, slab, button, field, label, group, radio, window = dm.W, dm.S, dm.slab, dm.button, dm.field, dm.label, dm.group, dm.radio, dm.window
dm.FS["LUKS"] = (W[6], "Encrypted")
dm.FS["crypt"] = (W[8], "ADFS G")


def save(s, name):
    dm.OUT = OUT
    s.save(name)


def padlock(s, x, y, closed=True, z=1):
    s.rect(x, y + 10 * z, 24 * z, 20 * z, W[14], W[7], 2)
    if closed:
        s.add('<path d="M%d %d v-8 a8 8 0 0 1 %d 0 v8" stroke="#000" stroke-width="3" fill="none"/>' % (x + 4 * z, y + 10 * z, 16 * z))
    else:
        s.add('<path d="M%d %d v-8 a8 8 0 0 1 %d 0 v-2" stroke="#000" stroke-width="3" fill="none"/>' % (x + 4 * z, y + 10 * z, 16 * z))


def toolbar(s, x, y, names, status, shaded=()):
    bx = x + 16
    for n in names:
        w = 24 + len(n) * 15
        button(s, bx, y, w, n, shaded=n in shaded, h=44)
        bx += w + 10
    if status:
        s.text(x + 1860 - 40, y + 32, status, anchor="end", c=W[5], size=24)


def band(s, x, y, w, title, l2, l3, parts, sprite="usb", sel=None):
    dm.sprite_disc(s, x + 12, y + 18, sprite, big=True)
    s.text(x + 90, y + 34, title, bold=True)
    s.text(x + 90, y + 66, l2, size=22)
    s.text(x + 90, y + 94, l3, size=22, c=W[5])
    bx, bw = x + 380, w - 380 - 16
    px = bx
    for p in parts:
        pw = int(bw * p["frac"])
        selected = sel == p["name"]
        s.rect(px, y + 8, pw - 6, 104, W[12] if selected else W[0], W[7] if selected else W[5], 4 if selected else 2)
        s.rect(px + 2, y + 10, pw - 10, 14, p["colour"])
        s.text(px + 12, y + 52, p["name"], size=24, bold=True)
        if p.get("lock") is not None:
            padlock(s, px + pw - 44, y + 30, p["lock"])
        s.text(px + 12, y + 78, p["l2"], size=22)
        s.text(px + 12, y + 102, p["l3"], size=20, c=W[5])
        px += pw
    return 120


# ---------------------------------------------------------------- 1 the Discs page
def discs_page():
    s = S(1880, 1060)
    wx, wy, ww, wh = window(s, 20, 20, 1840, 1020, "Disc manager", vscroll=True)
    toolbar(s, wx, wy + 12, ["Open", "Dismount", "Eject", "Name...", "Check...", "Format...", "Unlock...",
                             "Encryption...", "Quotas...", "Info..."],
            "", shaded=("Open", "Dismount", "Name...", "Check...", "Quotas..."))
    s.text(wx + ww - 24, wy + 100, "USB1: encrypted, locked", anchor="end", c=W[5], size=24)
    y = wy + 110
    s.text(wx + 16, y + 20, "Devices", size=24)
    y += 36
    y += band(s, wx, y, ww, "SD card", "SD0, 14.8 GB, MBR", "SanDisk SC16G, boot device", [
        {"name": "Loader", "frac": 0.18, "colour": W[10], "l2": "FAT32, 256.0 MB", "l3": "190.2 MB free", "lock": None},
        {"name": "HardDisc", "frac": 0.82, "colour": W[8], "l2": "ADFS G, 14.5 GB", "l3": "9.1 GB free  -  quotas on", "lock": None}],
        sprite="sd") + 12
    y += band(s, wx, y, ww, "USB disc", "USB1, 64.0 GB, no partitions", "Kingston DataTraveler, removable", [
        {"name": "USB1", "frac": 1.0, "colour": W[6], "l2": "Encrypted (LUKS2, Adiantum), 64.0 GB",
         "l3": "Locked: Unlock... asks for its passphrase", "lock": True}], sel="USB1") + 12
    y += band(s, wx, y, ww, "USB disc", "USB2, 500.0 GB, GPT", "Samsung T7, removable", [
        {"name": "Photos", "frac": 1.0, "colour": W[8], "l2": "ADFS G on Crypt0 (LUKS2, AES-XTS), 500.0 GB",
         "l3": "Unlocked by andy  -  311.4 GB free", "lock": False}]) + 12
    s.text(wx + 16, y + 40, "A padlock closed: encrypted and locked.  Open: encrypted, unlocked; its files are readable until it is locked or removed.", size=22, c=W[5])
    save(s, "discs.svg")


# ---------------------------------------------------------------- 2 encrypting a disc
def encrypt_dialogue():
    s = S(1180, 1000)
    wx, wy, ww, wh = window(s, 20, 20, 1140, 960, "Encrypt USB3")
    y = wy + 24
    s.rect(wx + 24, y, ww - 48, 92, W[12], W[5], 2)
    s.text(wx + 44, y + 38, "Everything on USB3 (Kingston, 64.0 GB) will be erased.", bold=True)
    s.text(wx + 44, y + 72, "It is then encrypted as a whole and given a new filing system.", size=22)
    y += 120
    group(s, wx + 24, y, ww - 48, 250, "Passphrase")
    label(s, wx + 330, y + 36, "Passphrase"); field(s, wx + 350, y + 36, 600, "•" * 18)
    label(s, wx + 330, y + 100, "Again"); field(s, wx + 350, y + 100, 600, "•" * 18)
    s.rect(wx + 350, y + 168, 600, 14, W[2]); s.rect(wx + 350, y + 168, 450, 14, W[10])
    s.text(wx + 350, y + 220, "Strong: about 70 bits.  It cannot be recovered if it is forgotten.", size=22, c=W[5])
    y += 280
    group(s, wx + 24, y, ww - 48, 250, "Disc")
    label(s, wx + 330, y + 36, "Name"); field(s, wx + 350, y + 36, 400, "Backup")
    label(s, wx + 330, y + 100, "Filing system"); field(s, wx + 350, y + 100, 400, "ADFS G")
    slab(s, wx + 758, y + 100, 52, 52)
    label(s, wx + 330, y + 164, "Cipher"); field(s, wx + 350, y + 164, 600, "Adiantum (this computer's choice)")
    slab(s, wx + 958, y + 164, 52, 52)
    s.text(wx + 350, y + 240, "This processor has no AES instructions, so Adiantum is faster here.", size=22, c=W[5])
    y += 280
    radio(s, wx + 40, y, "Remember the passphrase for my account (in my Keyring)", on=True, square=True)
    s.text(wx + 40, y + 76, "LUKS2, as Linux's cryptsetup: the disc opens on Linux too.", size=22, c=W[5])
    button(s, wx + ww - 24 - 200 - 16 - 168, y + 120, 168, "Cancel")
    button(s, wx + ww - 24 - 200, y + 112, 200, "Encrypt", default=True, h=68)
    save(s, "encrypt.svg")


# ---------------------------------------------------------------- 3 the recovery key
def recovery_key():
    s = S(1180, 760)
    wx, wy, ww, wh = window(s, 20, 20, 1140, 720, "Recovery key for USB3")
    y = wy + 30
    s.text(wx + 40, y + 20, "If the passphrase is ever forgotten, this key is the only way back in.", bold=True)
    s.text(wx + 40, y + 56, "Keep it somewhere safe, away from the disc.  It is shown once.", size=22)
    y += 90
    slab(s, wx + 40, y, ww - 80, 150, W[0], out=False)
    groups = ["204813", "559217", "730064", "118352", "947701", "036688", "582140", "671095"]
    for i, g in enumerate(groups):
        s.text(wx + 92 + (i % 4) * 250, y + 60 + (i // 4) * 62, g, size=38)
    y += 180
    button(s, wx + 40, y, 168, "Print...")
    button(s, wx + 224, y, 168, "Save...")
    s.text(wx + 410, y + 34, "Save puts a text file where you choose (a USB stick, not this disc).", size=22, c=W[5])
    y += 90
    group(s, wx + 24, y, ww - 48, 130, "To check you have it")
    label(s, wx + 330, y + 40, "Group 3"); field(s, wx + 350, y + 40, 180, "730064")
    label(s, wx + 760, y + 40, "Group 7"); field(s, wx + 780, y + 40, 180, "")
    y += 168
    button(s, wx + ww - 24 - 200 - 16 - 168, y + 8, 168, "Back")
    button(s, wx + ww - 24 - 200, y, 200, "Continue", default=True, h=68, shaded=True)
    save(s, "recovery.svg")


# ---------------------------------------------------------------- 4 unlocking on insertion
def unlock_dialogue():
    s = S(1060, 600)
    wx, wy, ww, wh = window(s, 20, 20, 1020, 560, "Encrypted disc")
    y = wy + 30
    padlock(s, wx + 40, y, True, 2)
    s.text(wx + 120, y + 26, "USB1 (Kingston, 64.0 GB) is encrypted.", bold=True)
    s.text(wx + 120, y + 60, "Type its passphrase, or its recovery key, to use it.", size=22)
    y += 110
    label(s, wx + 270, y, "Passphrase"); field(s, wx + 290, y, 660, "•" * 12)
    y += 76
    radio(s, wx + 290, y, "Remember it for my account", on=False, square=True)
    y += 52
    radio(s, wx + 290, y, "Unlock it read-only", on=False, square=True)
    y += 70
    s.text(wx + 40, y + 20, "Remembered passphrases are kept in your Keyring and used when the disc is next plugged in.", size=20, c=W[5])
    y += 60
    button(s, wx + 40, y + 8, 168, "Ignore")
    button(s, wx + ww - 24 - 200 - 16 - 168, y + 8, 168, "Cancel")
    button(s, wx + ww - 24 - 200, y, 200, "Unlock", default=True, h=68)
    save(s, "unlock.svg")


# ---------------------------------------------------------------- 5 Encryption... and Quotas... for a disc
def disc_encryption_window():
    s = S(1180, 900)
    wx, wy, ww, wh = window(s, 20, 20, 1140, 860, "Encryption of USB2")
    y = wy + 36
    group(s, wx + 24, y, ww - 48, 300, "Disc")
    rows = [("Format", "LUKS2 (opens with Linux's cryptsetup)"), ("Cipher", "AES-256-XTS, 4096-byte sectors"),
            ("State", "Unlocked by andy, as Crypt0"), ("UUID", "6c1f0e2a-9b0d-4f11-8f4e-3e2b7a54d1c9")]
    for i, (k, v) in enumerate(rows):
        label(s, wx + 270, y + 30 + i * 62, k); field(s, wx + 290, y + 30 + i * 62, ww - 360, v)
    y += 330
    group(s, wx + 24, y, ww - 48, 330, "Keys")
    hx = wx + 48
    s.rect(hx, y + 30, ww - 96, 44, W[2])
    for k, t in ((0, "Slot"), (120, "Opens with"), (560, "Key derivation")):
        s.text(hx + 12 + k, y + 62, t, size=22)
    s.rect(hx, y + 74, ww - 96, 160, W[0], W[3])
    rows = [("0", "Passphrase", "Argon2id, 64 MB, 4 passes"), ("1", "Recovery key", "PBKDF2-SHA256"),
            ("2", "Passphrase", "Argon2id, 64 MB, 4 passes")]
    for i, r in enumerate(rows):
        if i == 2:
            s.rect(hx + 2, y + 78 + i * 50, ww - 100, 46, W[7])
        c = W[0] if i == 2 else W[7]
        for k, t in zip((0, 120, 560), r):
            s.text(hx + 12 + k, y + 110 + i * 50, t, size=22, c=c)
    bx = hx
    for n in ("Add passphrase...", "Change...", "New recovery key...", "Remove"):
        w = 30 + len(n) * 14
        button(s, bx, y + 256, w, n)
        bx += w + 14
    y += 360
    s.text(wx + 40, y + 20, "Removing a key asks for another that still opens the disc.  The last key cannot be removed.", size=20, c=W[5])
    y += 40
    button(s, wx + 40, y + 8, 260, "Decrypt disc...")
    button(s, wx + ww - 24 - 184, y, 184, "Close", default=True, h=68)
    save(s, "disc-encryption.svg")


def quotas_window():
    s = S(1180, 940)
    wx, wy, ww, wh = window(s, 20, 20, 1140, 900, "Quotas on HardDisc")
    y = wy + 24
    radio(s, wx + 40, y, "Limit how much each account may keep on this disc", on=True, square=True)
    s.text(wx + 40, y + 76, "Administrators (root) are never limited.  Over a soft limit for 7 days, writes are refused.", size=20, c=W[5])
    y += 100
    group(s, wx + 24, y, ww - 48, 190, "For new accounts")
    label(s, wx + 260, y + 36, "Space: warn at"); field(s, wx + 280, y + 36, 170, "8 GB")
    label(s, wx + 640, y + 36, "refuse at"); field(s, wx + 660, y + 36, 170, "10 GB")
    label(s, wx + 260, y + 104, "Files: warn at"); field(s, wx + 280, y + 104, 170, "none")
    label(s, wx + 640, y + 104, "refuse at"); field(s, wx + 660, y + 104, 170, "none")
    y += 220
    hx = wx + 40
    s.rect(hx, y, ww - 80, 44, W[2])
    cols = (0, 220, 560, 760, 900)
    for k, t in zip(cols, ("Account", "Space used", "Warn at", "Refuse at", "Files")):
        s.text(hx + 12 + k, y + 32, t, size=22)
    s.rect(hx, y + 44, ww - 80, 260, W[0], W[3])
    rows = [("andy", "4.2 GB", "8 GB", "10 GB", "41,207"), ("sam", "8.6 GB  (6 days left)", "8 GB", "10 GB", "9,880"),
            ("jo", "1.1 GB", "8 GB", "10 GB", "2,316"), ("guest", "12 MB", "500 MB", "1 GB", "48")]
    for i, r in enumerate(rows):
        for k, t in zip(cols, r):
            s.text(hx + 12 + k, y + 82 + i * 54, t, size=22, c=W[11] if (i == 1 and k == 220) else W[7])
        s.rect(hx + 12 + 220, y + 92 + i * 54, 300, 6, W[2])
        frac = {0: .42, 1: .86, 2: .11, 3: .012}[i]
        s.rect(hx + 12 + 220, y + 92 + i * 54, int(300 * frac), 6, W[11] if i == 1 else W[10])
    y += 320
    button(s, wx + 40, y, 168, "Limits...")
    s.text(wx + 230, y + 34, "ADFS G keeps owners.  FAT and NTFS discs have none, so no quotas there.", size=20, c=W[5])
    y += 90
    button(s, wx + ww - 24 - 184 - 16 - 168, y + 8, 168, "Cancel")
    button(s, wx + ww - 24 - 184, y, 184, "Set", default=True, h=68)
    save(s, "quotas.svg")


# ---------------------------------------------------------------- 6 the Users page
def users_page(autologin=False):
    s = S(1640, 1100)
    wx, wy, ww, wh = window(s, 20, 20, 1600, 1060, "Users", vscroll=False)
    y = wy + 14
    label(s, wx + 140, y, "Accounts", anchor="start")
    label(s, wx + 520, y, "Log in automatically as"); field(s, wx + 540, y, 240, "None" if not autologin else "jo")
    slab(s, wx + 788, y, 52, 52)
    for i, n in enumerate(("Add...", "Delete...", "Password...")):
        button(s, wx + 1000 + i * 196, y, 180, n)
    y += 70
    hx = wx + 20
    cols = (0, 260, 640, 860, 1100, 1300)
    s.rect(hx, y, ww - 40, 44, W[2])
    for k, t in zip(cols, ("User name", "Full name", "Type", "Signed in", "Home", "Disc space")):
        s.text(hx + 8 + k, y + 32, t, size=22)
    s.rect(hx, y + 44, ww - 40, 170, W[0], W[3])
    rows = [("andy", "Andy Timmins", "Administrator", "Yes, at the screen", "Encrypted, open", "4.2 of 10 GB"),
            ("sam", "Sam Taylor", "Standard", "No", "Encrypted, locked", "8.6 of 10 GB"),
            ("jo", "Jo Reed", "Standard", "No", "Not encrypted", "1.1 of 10 GB")]
    sel = 2 if autologin else 1
    for i, r in enumerate(rows):
        if i == sel:
            s.rect(hx + 2, y + 48 + i * 44, ww - 44, 44, W[7])
        for k, t in zip(cols, r):
            s.text(hx + 8 + k, y + 80 + i * 44, t, size=22, c=W[0] if i == sel else W[7])
    y += 240
    gx, gw = wx + 20, (ww - 60) // 2
    group(s, gx, y, gw, 230, "Account")
    label(s, gx + 210, y + 30, "Full name"); field(s, gx + 230, y + 30, gw - 260, rows[sel][1])
    label(s, gx + 210, y + 92, "User name"); field(s, gx + 230, y + 92, gw - 260, rows[sel][0])
    radio(s, gx + 20, y + 156, "Administrator", square=True)
    hx2 = gx + gw + 20
    group(s, hx2, y, gw, 520, "Home and its files")
    label(s, hx2 + 230, y + 30, "Home directory"); field(s, hx2 + 250, y + 30, gw - 280, "$.Home." + rows[sel][0])
    radio(s, hx2 + 20, y + 100, "Encrypt this account's home", on=not autologin, square=True, shaded=autologin)
    if autologin:
        s.rect(hx2 + 20, y + 156, gw - 40, 118, W[12], W[5], 2)
        s.text(hx2 + 36, y + 190, "jo logs in automatically, with no password", size=22, bold=True)
        s.text(hx2 + 36, y + 222, "to open an encrypted home.  Turn off automatic", size=22)
        s.text(hx2 + 36, y + 254, "log-in (above) to encrypt it.", size=22)
    else:
        s.text(hx2 + 60, y + 182, "Opened by sam's password at log-in, locked at log-out.", size=20, c=W[5])
        s.text(hx2 + 60, y + 210, "Adiantum, ADFS G.  Administrators can read it while sam is logged in.", size=20, c=W[5])
        button(s, hx2 + 60, y + 236, 280, "Recovery key...")
        radio(s, hx2 + 20, y + 306, "Let administrators open it without sam (escrow)", on=False, square=True)
    label(s, hx2 + 230, y + 380, "Disc space"); field(s, hx2 + 250, y + 380, gw - 480, rows[sel][5] + " on HardDisc")
    button(s, hx2 + gw - 210, y + 380, 180, "Limits...")
    s.rect(hx2 + 250, y + 442, gw - 480, 8, W[2])
    s.rect(hx2 + 250, y + 442, int((gw - 480) * (0.86 if sel == 1 else 0.11)), 8, W[14] if sel == 1 else W[10])
    s.text(hx2 + 250, y + 486, "Over the warning: 6 days left to make room." if sel == 1 else "", size=20, c=W[5])
    y2 = y + 260
    group(s, gx, y2, gw, 260, "Programs")
    label(s, gx + 210, y2 + 30, "Editor"); field(s, gx + 230, y2 + 30, gw - 320, "None")
    label(s, gx + 210, y2 + 92, "Login shell"); field(s, gx + 230, y2 + 92, gw - 320, "/bin/sh")
    label(s, gx + 210, y2 + 154, "Other groups"); field(s, gx + 230, y2 + 154, gw - 260, "")
    y = y + 560
    for i, n in enumerate(("Switching...", "Saved passwords...")):
        button(s, wx + ww - 20 - 184 - 16 - 184 - (i + 1) * 290, y + 8, 270, n)
    button(s, wx + ww - 20 - 184 - 16 - 184, y + 8, 184, "Set")
    button(s, wx + ww - 20 - 184, y, 184, "Close", default=True, h=68)
    save(s, "users-autologin.svg" if autologin else "users.svg")


def users_recovery():
    s = S(1180, 700)
    wx, wy, ww, wh = window(s, 20, 20, 1140, 660, "Recovery key for sam's home")
    y = wy + 30
    s.text(wx + 40, y + 20, "If sam forgets the password, this key opens the home.", bold=True)
    s.text(wx + 40, y + 56, "An administrator resetting the password is asked for it; without it the files stay locked.", size=20)
    y += 90
    slab(s, wx + 40, y, ww - 80, 150, W[0], out=False)
    for i, g in enumerate(["881204", "390517", "006372", "551829", "730018", "264955", "118407", "693320"]):
        s.text(wx + 92 + (i % 4) * 250, y + 60 + (i // 4) * 62, g, size=38)
    y += 180
    button(s, wx + 40, y, 168, "Print...")
    button(s, wx + 224, y, 168, "Save...")
    button(s, wx + 408, y, 260, "Make a new key...")
    s.text(wx + 40, y + 100, "A new key replaces this one: the old key stops working.", size=20, c=W[5])
    y += 150
    button(s, wx + ww - 24 - 184, y, 184, "Close", default=True, h=68)
    save(s, "users-recovery.svg")


discs_page(); encrypt_dialogue(); recovery_key(); unlock_dialogue(); disc_encryption_window(); quotas_window()
users_page(); users_page(autologin=True); users_recovery()
print("written to", OUT)
