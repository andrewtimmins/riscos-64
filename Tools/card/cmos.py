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
"""cmos: the configuration every new card starts with, the one source for
every board (CardImage 2.1: Tools.pi.mkimage and Tools.rk3399 mkcard and
mkvendor all call it).  The HAL's defaults (Sources.HAL.HAL_BCM2837 c.cmos,
cmos_defaults, which the other HALs share), and on every board:

  - WimpMode Auto: the monitor's or panel's preferred mode, from the HAL's
    EDID (Mode2CMOS bit 4; Kernel c.sysinfo), never a pinned 1920 by 1080;
  - *Configure Watchdog 16 (Kernel h.cmos CMOS_WATCHDOG): every board has a
    watchdog driver (HAL c.watchdog), so a hung machine restarts itself.
    A board without one names it in Images/Parity.exceptions
    ("BOARD card:CMOS/Watchdog <the hardware's reason>") and passes
    watchdog=False;
  - FileSystem ADFS where the HardDisc is ADFS G (adfs=True), else the
    HAL's (FatFS).

Then the version word, as *SaveCMOS writes it (Kernel c.cmos).  The
kernel reads it as $.!Boot.Loader.CMOS, partition 1 being mounted at the
HardDisc's !Boot.Loader (Kernel c.loaderdisc), and writes every change back
to it through a new file renamed over the old.
"""
import struct

ADFS_NUMBER = 8                         # Programmer.HdrSrc hdr.FSNumbers, fsnumber_adfs


def cmos(adfs=False, watchdog=True):
    b = bytearray(2048)
    b[0x10] = (1 << 4) | (1 << 1)       # DBTBCMOS: boot enable, loud
    b[0x0B] = 2 << 3                    # StartCMOS: NoCaps, Num
    b[0x86] = 64                        # FontCMOS: 256K
    b[0xC8] = 64                        # FontMaxCMOS: 4096K
    b[0xCA] = 36 ^ 12                   # FontMax2CMOS: 36 point
    b[0xCB] = 36 ^ 24                   # FontMax3CMOS: 36 point
    b[0xCC] = 16                        # FontMax4CMOS: 16 point
    b[0xC2] = 2                         # MouseStepCMOS
    b[0x1C] = (1 << 0) | (1 << 1)       # FileSwitchCMOS
    b[0x94] = 0xF0                      # SoundCMOS
    b[0xC5] = 0x6F                      # WimpFlagsCMOS: 5.30's factory 111 (the HAL's default; the
                                        # Wimp reads bits 2, 3, 5 and 6 since 13/12/2026)
    b[0xC3] |= 1 << 4                   # Mode2CMOS: WimpMode Auto, from the HAL's EDID
    if watchdog:
        b[0x101] = 16                   # CMOS_WATCHDOG: 16 seconds
    if adfs:
        b[0x05] = ADFS_NUMBER           # FileLangCMOS: *Configure FileSystem ADFS
    return bytes(b) + struct.pack("<I", 1)
