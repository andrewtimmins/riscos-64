# 32. Keyboard layouts

Changed from RISC OS 5.30. Source: `Sources/Internat/IntKey` (the InternationalKeyboard
module), `Sources/HWSupport/USB/c/keymap` (the drivers' side), `Sources/Kernel/c/configure`
(`*Keyboard`), `Sources/Kernel/c/keyboard` (the keypad with Num Lock off). The full
interface, including the layout file format, is `Doc/Interface/Keyboard`.

## Introduction

On RISC OS 5.30 the InternationalKeyboard module was the kernel's key handler, with its
layouts compiled in. On RiscOS-64 the keyboard drivers (USB, Bluetooth HID, Virtio) make
the characters, and ask InternationalKeyboard for them with `IntKey_Press`. The layouts
are text files, read when chosen: 22 converted from 5.30's own layouts and 7 more
(UK extended, US international, Irish, Portuguese, Swiss French, Polish programmer's,
Czech). Dead keys compose with the next key: acute then `e` gives `é`; Space, or the
dead key again, gives the accent alone.

Characters go into the keyboard buffer in the current alphabet, as 5.30's module put them:
under `*Alphabet UTF8` their UTF-8 bytes, each byte of &80 and above as a null and the byte.
Translated 26- and 32-bit programs always get Latin-1, whatever the layout.

## Overview

- The machine's layout follows OS_Byte 71's keyboard number, as on 5.30: `*Keyboard`,
  `*Country` and `*Configure Country` choose it. New keyboard-only numbers 73 to 77 name
  the new layouts (`Doc/Plans/Allocations`).
- A keyboard may have a layout of its own (`*KeyboardDevice`), for when several are plugged in.
- Caps Lock and Num Lock are OS_Byte 202's, shared by every keyboard, and set at start-up by
  `*Configure Caps`, `NoCaps`, `ShCaps`, `Num` and `NoNum`. With Num Lock off the keypad gives
  Home, the cursor keys, Page Up and Down, End, Insert and Delete.
- AltGr is the right Alt. Ctrl with AltGr is the desktop's, not a third level.

## SWI calls

Chunk &83580, new in RiscOS-64: `IntKey_Layouts`, `IntKey_Select`, `IntKey_Read`,
`IntKey_Key`, `IntKey_Press`, `IntKey_Reverse`, `IntKey_Register`, `IntKey_Deregister`,
`IntKey_Keyboards`. Their registers are in `Doc/Interface/Keyboard`.

## * Commands

### *Keyboard

Changed from RISC OS 5.30. `*Keyboard <layout>` chooses the machine's layout by its name
(`*Keyboard Germany`, `*Keyboard USAIntl`); a layout added as a file needs no country
number. With no parameter it says the layout in use and lists every layout there is.

### *KeyboardDevice

New. `*KeyboardDevice ["<keyboard>" [<layout> | Default]]` gives one keyboard its own
layout, remembered by the keyboard's name while it is unplugged; with no parameter it
lists the keyboards and their layouts.

## Application notes

- A layout file can be added to `Choices:IntKey.Layouts` without rebuilding anything;
  `*Keyboard` then lists it.
- Configure's Keyboard page (`!KbdSetup`) chooses the person's layout (their Choices,
  applied at each log-in), the machine's (administrators), each keyboard's, the repeat, and
  the locks at start-up, with a picture of the keyboard and a field to try it in.

## Related

`Doc/Interface/Keyboard`; volume 4 chapter 12 (USB); RISC OS 5.30 PRM, International
module and InternationalKeyboard.
