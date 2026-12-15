# RiscOS-64 on the Pinebook Pro (RK3399): U-Boot's boot script.
# Tools.rk3399.mkcard makes boot.scr from this (a legacy script image).
# U-Boot's standard boot finds it on the card's first partition and runs
# it, whether the U-Boot is Armbian's on the eMMC or Debian's on the card.
# Doc.Plans.PinebookPro 2 and 7.
echo "RiscOS-64: boot.scr on ${devtype} ${devnum}:${distro_bootpart}"
if test -z "${devtype}"; then setenv devtype mmc; setenv devnum 1; setenv distro_bootpart 1; fi
setenv rbootargs ""
setenv rimage Image
setenv rtry Image.try
# The image runs where it is loaded, &2080000 (Images.RK3399 BASE; HAL_RK3399
# s.start's text_offset &80000 makes booti leave it there).  Set here, not
# taken from kernel_addr_r, so that a U-Boot with another default still
# loads it at the one address romlink built it for.
setenv raddr 0x02080000
# riscos.txt: name=value lines, editable on any computer.
if load ${devtype} ${devnum}:${distro_bootpart} ${scriptaddr} riscos.txt; then env import -t ${scriptaddr} ${filesize}; fi
# TryBoot (Doc.Plans.PinebookPro 7.3): "TRYB" in PMUGRF_OS_REG1 boots
# ${rtry} once; it is cleared first, so the next reset boots ${rimage}.
# The saved configuration bytes, for the HAL before any disc is read
# (HAL_RK3399 h.cmos, CMOS_UBOOT_ADDRESS): the boot screen's look.
# Plain "CMOS" since 15/12/2026 (the kernel saves it as Data and the card
# tools name it so, for the Pi firmware's sake); "CMOS,FF2" is what older
# cards and kernels left (FatFS c.name: a type the name does not give is
# written on the end).
load ${devtype} ${devnum}:${distro_bootpart} 0x0207e000 CMOS || load ${devtype} ${devnum}:${distro_bootpart} 0x0207e000 CMOS,FF2 || echo "RiscOS-64: no CMOS file"
if itest *0xff320304 == 0x54525942; then mw.l 0xff320304 0; echo "RiscOS-64: TryBoot: ${rtry}, once"; setenv rimage ${rtry}; setenv rbootargs "${rbootargs} tryboot"; fi
# Which device this booted from, for SDCard to add it first (its $.!Boot is
# then the boot disc): U-Boot's mmc 0 is the eMMC, mmc 1 the SD slot.
setenv bootargs "${rbootargs} bootdev=${devtype}${devnum}"
echo "RiscOS-64: loading ${rimage} at ${raddr}, bootargs \"${bootargs}\""
if load ${devtype} ${devnum}:${distro_bootpart} ${raddr} ${rimage}; then booti ${raddr} - ${fdtcontroladdr}; fi
echo "RiscOS-64: ${rimage} did not load or boot; trying Image"
load ${devtype} ${devnum}:${distro_bootpart} ${raddr} Image && booti ${raddr} - ${fdtcontroladdr}
