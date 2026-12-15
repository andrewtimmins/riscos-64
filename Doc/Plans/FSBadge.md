# Filing system badges on icon bar discs

12/12/2026 (tfsbadge).  Andy: "the filer on the iconbar icon; can we put a
little round circle over the icon, like we do with the share circle on the
filer window, that is coloured to represent the filesystem in use, eg adfs,
ufs, btrfs etc".

## 1. How it is drawn

Three ways were weighed:

  - **The Filer makes a composite sprite** (disc picture with the dot
    painted in) and names it in the icon.  Rejected: a sprite per filing
    system per theme per disc kind (harddisc, sdcard, usbdisc, ramfs), all
    made again at every theme change, and an icon bar icon's sprite comes
    from the Wimp's pool, so the Filer would have to add them there.
  - **The Filer draws it itself.**  Not possible: the icon bar is the
    Wimp's window, its icons are drawn by the Wimp, and a task gets no
    redraw for them.
  - **The Wimp draws a badge for any icon that asks** (chosen).  A new
    validation string command, ours, not 5.30's:

        B<RRGGBB>     a badge in that colour over the icon's sprite

    The Filer gives a disc's icon `S<sprite>;B<colour>`.  The Wimp draws
    the badge straight after the sprite (Desktop.Wimp c.paint,
    paint_badge), in the same call, so it is drawn wherever and whenever
    the sprite is: the icon bar scrolling, the Modern panel, a selection,
    an update of the icon, a theme change (the badge's own size follows
    the theme, below).  Nothing has to be remade when anything changes,
    and any other program can badge its own icons the same way.  `B` is
    not used by 5.30's Wimp (s.Wimp01-Wimp10 look only for A, D, F, K, L,
    R, S and our X).

## 2. Where it sits and how big it is

Exactly where the share badge sits on a shared folder in a Filer window
(Desktop.Filer c.dir, plot_badge): over the bottom left of the sprite,
its centre 10 OS units in from the sprite's left and 20 up from its
bottom, on a 68-unit sprite.  The sizes are the share badge's in each
look:

| Look    | Badge it matches                    | White ring (outside) | Dot             |
|---------|-------------------------------------|----------------------|-----------------|
| Classic | ROM badge_share, 16 px (mkbadge)    | radius 16 OS units   | radius 12, flat |
| Modern  | theme badge_share (mkpaper)         | radius 12 OS units   | radius 9, with a darker edge 1 px |

A smaller sprite (half size) scales all of it.  The badge is kept inside
the icon's box (moved right or up if the box is no bigger than the sprite)
and clipped to it.  One thing added to the share badge's look, for
contrast on light bars: a one-pixel shadow ring (black at 28%) outside the
white ring.  The white ring carries it on dark bars.  Anti-aliased at 32
bits a pixel (c.aa); VDU circles otherwise.

## 3. The colours

Data, not code: `Resources:$.Resources.Filer.FSColours` (in the Filer
module; source `Desktop/Filer/Resources/FSColours`), or the person's own
`Choices:Filer.FSColours` in its place.  One line per filing system,
`<fs>[/<variant>] <RRGGBB> [<name shown>]`, keyed by the name the module
mounts discs under, `*` for anything else.  Read through Lib.KernelLib
h.fsbadge by the Filer (local discs) and !Network (network discs).  A new
filing system gets a colour by a line in the file.

The seven local filing systems most often on the bar together have
Okabe and Ito's colour-blind safe set; the network and rarer ones Paul
Tol's muted set.  Colour is never the only cue: the help text and the
disc's Info name the filing system (WCAG 2.2, 1.4.1).

| Filing system           | Key       | Colour  | Source        |
|-------------------------|-----------|---------|---------------|
| ADFS (G, F+, E, ...)    | ADFS      | #0072B2 | Okabe-Ito blue |
| FAT12/16/32 and exFAT   | FatFS     | #E69F00 | Okabe-Ito orange |
| ext2/3/4                | ExtFS     | #009E73 | Okabe-Ito bluish green |
| Btrfs                   | Btrfs     | #CC79A7 | Okabe-Ito reddish purple |
| UFS                     | UFS       | #D55E00 | Okabe-Ito vermillion |
| NTFS                    | NTFS      | #56B4E9 | Okabe-Ito sky blue |
| RAM discs (RAMFS)       | RAM, tmpfs| #F0E442 | Okabe-Ito yellow |
| MTP (phones, cameras)   | MTP       | #882255 | Tol wine |
| Images, ArchiveFS, ISO  | Image, ArchiveFS | #999933 | Tol olive |
| ResourceFS (no disc icon) | Resources | #BBBBBB | grey |
| ShareFS                 | ShareFS   | #332288 | Tol indigo |
| NFS                     | NFS       | #44AA99 | Tol teal |
| SMB                     | SMB       | #AA4499 | Tol purple |
| WebDAV                  | WebDAV    | #88CCEE | Tol cyan |
| SFTP                    | SFTP      | #117733 | Tol green |
| Cloud drives            | Cloud     | #DDCC77 | Tol sand |
| anything else           | *         | #8C8C8C | neutral grey |

Room for the filing system extension interface: see section 6, which
says how the colour and name will come through FSExtend.  The Filer
decides a disc's colour and name in one function (c.filer, disc_badge),
and !Network in one (disc_valid), so only those two change.

exFAT is one colour with FAT, as ADFS's formats are one colour; a line
`FatFS/exFAT <colour>` would give it its own.

## 4. Its meaning

  - Interactive help over a disc's icon: "HardDisc: ADFS (G format).
    Click SELECT to display the root directory.  The coloured circle shows
    its filing system; MENU gives the disc's options." (Filer Messages
    HDisc, HDiscB; FmtADFS says how ADFS's format is put.)
  - The format comes from `Disc$Variant$<fs>$<disc>`, which ExtFS, UFS and
    Btrfs already set and ADFS ("G", "F+", "E", "D", "L") and FatFS
    ("FAT32", "exFAT") now set too.
  - The disc's menu title is 5.30's "ADFS::HardDisc", which names it; its
    Info (the Discs page's Info window) says "ADFS (G)", now from what
    ADFS says rather than only the partition type.

## 5. Turning it off

Configure, Filer, Windows, "Icon bar": "Show the filing system on icon bar
discs", on by default.  Saved with the page's other Filer settings, as
`Filer_Visibility ... -DiscBadges` or `-NoDiscBadges` in the Filer's
choices, which sets `Filer$DiscBadges` (1 or 0).  The Filer and !Network
look at it once a second and redraw their icons when it changes.

## 5a. Network shares (tnetfiler, 15/12/2026)

Andy: "add the same little circles we have on the iconbar to the network shares so we know
which protocol is in use".  !Network gives every share in its window the badge of its protocol,
from the same table (FSColours' ShareFS, NFS, SMB, WebDAV, SFTP and Cloud lines, looked up by
the protocol's filing system name, h.drives DRIVES_NETWORK_FS), in large, small and full info,
and the icon bar's mounted shares had it already (disc_valid).  One function, proto_badge, makes
the validation command for both, and both follow Filer$DiscBadges.  The window's icons are
plotted with Wimp_PlotIcon as text-and-sprite icons with no text, so that the sprite and the
badge are in the validation string; the badge comes first ("B332288;Sfile_bda"), because
Wimp_PlotIcon takes the sprite's name as the rest of the string after S.

## 6. Through FSExtend (to be done when tfsfeat is merged)

FSExtend (branch tfsfeat, Doc.Interface.FSExtensions, Doc.Plans.
FSExtensions "The icon bar's filing system badges"; approved 12/12/2026)
takes these badges in.  Service_FilerBadges (&81C45-&81C47) is withdrawn
there; this work never used it, so nothing breaks.  Not built here: the
merge does it.

What changes, and only in disc_badge() (Filer) and disc_valid()
(!Network):

  - The colour becomes the key `badge.colour` (uint, &RRGGBB) in the
    disc's description, read with FSExtend_Describe (&83382) on the
    disc's root ("ADFS::HardDisc.$").  The name comes from the same list:
    `format.name` (and `format.variant`, which replaces reading
    `Disc$Variant$<fs>$<disc>`; the variables stay, for 5.30 programs).
  - FSExtend's base description fills `badge.colour` from the FSColours
    file (Resources, then Choices), so the table in section 3 stays the
    default and the file stays where it is; the format's own keys win
    over the base, and any other extension can give one in its
    "extension" list.  Order, as now: the extension's colour, then the
    table, then the neutral grey (#8C8C8C) when Describe has no colour
    or FSExtend is not running.
  - h.fsbadge's parser moves to FSExtend (which reads the file); the
    Filer keeps h.fsbadge only as the fallback when FSExtend_Describe
    fails, so a ROM without FSExtend still badges.
  - Redraw: instead of rereading the table on a restyle, the Filer
    subscribes (FSExtend_Subscribe 0, keys "described,mounted,
    dismounted") and gives the poll word to Wimp_Poll; a "described"
    event for a disc reruns disc_badge() for that disc and, if its
    validation string changed, sets the icon again.  An extension that
    changes a colour sends that event.
  - Describe is answered from memory (no disc reads), so it is cheap
    enough to call on every icon bar refresh; still, the Filer keeps
    the last answer per disc and asks again only on an event.
  - Drawing does not change: the Wimp's validation `B<RRGGBB>` stays.
    Badges on directory and file icons (ShareFS's shared folder) are
    FSExtend_Badges (&83389), a separate thing.
  - The Filer$DiscBadges option and the Configure tick box do not change.

