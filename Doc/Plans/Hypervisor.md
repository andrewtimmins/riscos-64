# Hypervisor and virtual machines (10/12/2026, branch thyp)

State at 15/12/2026: Built: OS_Hypervisor (&91) and !VMs; see PRM 1.11 and
Doc.Interface.Hypervisor.

Andy approved the plan on 10/12/2026 ("lets make a start on this").  This
document is Phase 0 of it: the design, complete enough to build from.  Phase 1
(RiscOS-64 as a guest on QEMU's `virt` machine) is built and its status is in
section 12.  Mock-ups of every window are in `Doc/Plans/HypervisorMockups`
(drawn by `mkmockups.py`, copies in `/projects/riscos-64/Backups/hyp-mockups`);
no UI code exists, by Andy's rule that mock-ups come before UI code.

Contents: 1 Aims, 2 What the hardware gives us, 3 Architecture (EL2 stub),
4 Virtual CPUs, timers and interrupts, 5 Memory, 6 Guest types, 7 The `virt`
machine and Phase 1, 8 The SWI interface, 9 !VMs, 10 Configure, 11 Linux VM
compatibility mode, 12 Phases, tests and what QEMU proves, 13 Open points.

## 1 Aims

1. Run other operating systems on RiscOS-64 as virtual machines, from a RISC OS
   desktop app (!VMs), with the conventions of the rest of the desktop.
2. The first guest is RiscOS-64 itself (a second copy, for testing and
   isolation), then Linux arm64, then 32-bit RISC OS 5, then, by a separate
   track, 26-bit machines.
3. The same `virt` guest image boots on QEMU `-M virt`, on KVM on any ARM64
   host, and (Phase 3) on our own hypervisor.  One guest HAL, so the guest is
   proven before the hypervisor exists, and the hypervisor is proven against a
   guest that already works.

Non-goals: nested virtualisation; device pass-through (until VFIO-like needs
appear); x86 guests (a different CPU: emulation, not virtualisation); guests on
the 1 GB Pi 3 as a default (the Linux VM mode is off there; a small RiscOS-64
or RISC OS 5 guest of 128 to 256 MB is fine).

## 2 What the hardware gives us

| | Pi 3 (BCM2837) | RK3399 (Pinebook Pro) |
|---|---|---|
| Cores | 4 x Cortex-A53 | 4 x A53 + 2 x A72 |
| Architecture | ARMv8.0-A | ARMv8.0-A |
| VHE (ARMv8.1) | no | no |
| Exception levels | EL3 (firmware), EL2, EL1, EL0 | same (TF-A at EL3) |
| Stage-2 translation | yes | yes |
| AArch32 at EL1 | yes (A53) | yes (A53 and A72) |
| Interrupt controller | BCM2836 local controller plus ARMC: no virtualisation | GIC-500 (GICv3): has the virtualisation extensions (ICH/ICV system registers) |
| Physical address range | 40 bits | 40 bits |
| FEAT_RNG, pointer auth, SVE | no | no |

Consequences.  No VHE means the host kernel cannot run at EL2 with the
hypervisor in it (Linux's VHE mode): the design is the other one, **nVHE**: the
kernel stays at EL1, as it is today, and a small, separate EL2 stub does the
world switch (section 3).  No GIC virtualisation on the Pi means the guest's
interrupt controller is emulated in software there (section 4.3).  The
A53's and A72's AArch32 support at EL1 means a 32-bit guest kernel can run
natively in a VM (section 6.3), not only through the translator.

## 3 Architecture: the EL2 stub

### 3.1 How we are entered today (read from the tree, 10/12/2026)

* **Pi 3.** The VideoCore firmware's start code (or an armstub) enters the HAL
  at EL2 or EL3 (HAL_BCM2837 `s.start`, `drop_to_el1`).  Secondary CPUs come
  by the spin table and the same path.
* **RK3399.** U-Boot's `booti` jumps to the Image header at EL2
  (HAL_RK3399 `s.start`: `entry` records `CurrentEL`, then `drop_to_el1`);
  secondary CPUs are started by PSCI `CPU_ON` into `hal_secondary_start`,
  which also calls `drop_to_el1`.
* `drop_to_el1` (both HALs, and the new HAL_Virt) sets `HCR_EL2.RW`,
  lets EL1 use the physical counter and timer (`CNTHCTL_EL2`), clears
  `CNTVOFF_EL2`, sets `VPIDR_EL2`/`VMPIDR_EL2` to the real values, `ERET`s to
  EL1 and never returns to EL2.  So **EL2 is entered, configured once, and
  abandoned**: the entry point is exactly where the stub is installed.
* A machine entered at EL1 (any KVM guest, QEMU without
  `virtualization=on`) has no EL2: the hypervisor reports "not available".

### 3.2 The stub

A new part of each HAL (shared source, `Sources/Arch/AArch64/s/hyp`, so no drift
between boards) holds the EL2 code and read-only data.  It is part of the HAL
image, so it is loaded where the firmware put the image and is never moved
(the kernel never takes RAM below the HAL image).

* **At boot, on every CPU, in `drop_to_el1`:** `VBAR_EL2` is set to the stub's
  vector table before the `ERET`.  `HCR_EL2` is as today (`RW`, nothing
  trapped), so with no virtual machine running the stub costs nothing and
  does nothing.  A CPU that was entered at EL1 skips this.
* **EL2 has its own address space** (nVHE): the stub builds, once, a small
  stage-1 EL2 translation (`TTBR0_EL2`, `TCR_EL2`, `MAIR_EL2`) identity-mapping
  its text and data, a per-CPU stack and a per-CPU area.  The tables are in HAL
  memory (a reservation made in `HAL_Init`, 16 KB per CPU).  The MMU at EL2 is
  turned on by the first `HVC #STUB_INIT` from the kernel once it has told the
  stub where the per-CPU areas are (a physical address, the kernel's choice).
  Until then EL2 runs with its MMU off and the stub only answers
  `STUB_INIT` and `STUB_VERSION`.
* **The stub's whole API is `HVC`** from EL1, with the function in `X0`:

  | Function | Meaning |
  |---|---|
  | `STUB_VERSION` | the stub's version and the CPU's features (GIC virtualisation, AArch32 at EL1, VMID bits) |
  | `STUB_INIT` | per-CPU area, EL2 MMU on |
  | `VM_ENTER vcpu` | the world switch: run this vCPU until it exits; returns the exit reason |
  | `TLB_VMID vmid` / `TLB_IPA vmid ipa` | stage-2 TLB invalidation (`TLBI` for EL1&0 regimes needs EL2) |
  | `STUB_SHUTDOWN` | return the CPU to the "abandoned EL2" state |

  Every other `HVC` from EL1 at a time when no vCPU is loaded returns an error
  to the caller.  `HVC` from a guest is a guest-to-hypervisor call: it is an
  exit like any other (used for the PSCI conduit, section 4.4).
* **The kernel never runs at EL2.**  All policy (what to map, what an exit
  means, device emulation, scheduling) is at EL1 in the `Hypervisor` module
  (section 8); the stub is about 600 lines of assembler and C with no
  allocation, no locks and no calls into the kernel.  This keeps the code that
  can only be debugged with a hardware debugger very small.

### 3.3 The world switch (`VM_ENTER`)

KVM's nVHE sequence, written for our structures.  The vCPU structure
(`vcpu_t`, shared by the stub and the module, in memory the stub maps) holds
the guest's `X0-X30`, `SP_EL0`, `SP_EL1`, `ELR`, `SPSR`, the EL1 system
registers (`SCTLR`, `TTBR0/1`, `TCR`, `MAIR`, `AMAIR`, `VBAR`, `CONTEXTIDR`,
`CPACR`, `TPIDR_EL0/EL1/RO_EL0`, `ESR`, `FAR`, `PAR`, `AFSR0/1`, `CSSELR`,
`SPSR_*` for AArch32), `FPSR/FPCR` and `V0-V31` (loaded lazily: see below),
the virtual timer (`CNTV_CTL`, `CNTV_CVAL`) and the virtual interrupt state.

1. Save the **host's** EL1 context into a per-CPU host area: the same list.  The
   kernel keeps its per-CPU block in `X18` and `TPIDR_EL1`; both are in the
   saved set, and restored, so the host's world is exactly as left.
2. Load the guest's EL1 context.
3. Set `VTTBR_EL2` (stage-2 root and VMID), `VTCR_EL2`, `HCR_EL2`
   (`VM`, `FMO`, `IMO`, `AMO`, `TSC`, `TWI` for halt-on-WFI, `TWE` off,
   `RW` per guest, `TGE` 0), `VPIDR_EL2`/`VMPIDR_EL2` (the vCPU's identity),
   `CNTVOFF_EL2`, `CNTHCTL_EL2` (guest has no physical counter or timer),
   `CPTR_EL2.TFP` (so the first FP/SIMD use traps and loads `V0-V31`, then
   clears the trap for the rest of the entry) and `MDCR_EL2` (guest debug and
   PMU registers trapped or virtualised).
4. Load the virtual-interrupt hardware (GIC `ICH_*`, section 4.3) or set
   `HCR_EL2.VI`/`VF`.
5. `ERET` to the guest.

On any exit (a synchronous exception from the guest, a physical IRQ or FIQ,
a trapped system register or `WFI`), the vector saves the guest's `X0-X30` first,
then reverses 1 to 4 (guest EL1 context saved, host restored, `HCR_EL2` back to
the idle value, `VTTBR_EL2` cleared), and returns from the original `HVC` to
the kernel with the exit reason and syndrome (`ESR_EL2`, `FAR_EL2`,
`HPFAR_EL2`) in the vCPU structure.  A physical IRQ is not handled at EL2:
`HCR_EL2.IMO` makes it exit, and once the host has `PSTATE.I` clear again at
EL1 the interrupt is delivered to the kernel in the usual way.  This is why the
stub needs no interrupt controller code.

The fast path (an exit that the stub can finish without the kernel: a `WFI` that
should block is not one; a stage-2 fault on a page the module has already
mapped is) is left out of the first version: every exit returns to the module.
It is an optimisation to add when the numbers say so.

## 4 Virtual CPUs, timers and interrupts

### 4.1 vCPU threads

A virtual CPU is **a thread of the VMM process**, as in KVM: the VMM (the !VMs
helper, `vmrun`, or any native program) creates one native thread per vCPU
(`OS_Thread`) and each calls `VM_Run(vcpu)` in a loop.  `VM_Run` is a SWI that
enters the stub and returns when the guest exits, with the exit reason in the
`run` block (section 8.3).  The vCPU is scheduled by the ordinary scheduler (it
is an ordinary runnable thread whose time slice is spent in the guest); the
kernel's tick is a physical interrupt, so it takes the vCPU thread out of the
guest at the end of its slice like any IRQ.  Consequences:

* Priority, CPU affinity, `*Threads` and the idle accounting need no change.
* A blocked vCPU (guest executed `WFI`, `HCR_EL2.TWI`) returns to the VMM, which
  sleeps the thread on its wake condition (`OS_Futex`, with the timeout of the
  guest's next virtual timer) until an interrupt is injected.
* A vCPU thread may migrate between physical CPUs between runs; nothing of the
  guest lives in a physical CPU between exits.
* Stopping a VM is setting a flag the thread reads after each exit; to stop a
  vCPU that is inside the guest the module sends an IPI (the kernel's own IPI,
  `HAL_IPISend`), which exits it as an IRQ.

### 4.2 Virtual timers

The guest sees the generic timer's **virtual** timer and counter: `CNTVCT =
CNTPCT - CNTVOFF_EL2`, with `CNTVOFF` set at VM creation so that the guest's
time starts at 0 and (while paused or suspended) is subtracted so it does not
jump.  Four rules:

* The **host's** virtual timer is the kernel's deadline timer (Kernel c.deadline,
  HAL timer 4, `CNTV` on CPU 0).  While a guest runs on a CPU the hardware `CNTV`
  registers are the guest's.  On entry the stub saves the host's `CNTV_CVAL/CTL`
  and, if the host's timer was enabled, programs `CNTHP_CVAL/CTL` (the EL2
  physical timer, an EL2-owned interrupt) with the same absolute deadline.  If
  it fires while the guest runs, the guest exits with reason `HOST_TIMER`,
  and the restore on exit re-arms `CNTV` (which fires at once if it is past).
  So the kernel's deadlines are never later because a guest is running.  The
  kernel's tick uses the physical EL1 timer (`CNTP`), which is untouched by a
  guest and exits it as an IRQ as above.
* The **guest's** `CNTV` runs in hardware while the vCPU is inside the guest.
  Its interrupt (PPI 27; on the Pi the BCM2836's CNTV line) is a physical
  interrupt, so it exits the guest (the kernel turns it on in every CPU for
  this: 12.5); the
  module sees `GUEST_VTIMER`, masks the guest timer, and injects the guest's
  virtual interrupt (the same as KVM's arch timer, with the GIC's "hardware"
  bit on the RK3399 so that the guest's end-of-interrupt deactivates the
  physical one).
* While the vCPU is **not** in the guest (blocked in `WFI`, descheduled) its
  timer is a **software timer** in the module: at each exit `CNTV_CTL/CVAL` are
  saved, and if the timer is enabled and unmasked a deadline (the kernel's
  timer queue, `OS_Clock` timers) is set for `CVAL + CNTVOFF`; at expiry the
  module injects the interrupt and wakes the vCPU thread.
* The guest's **physical** timer (`CNTP`) is trapped (`CNTHCTL_EL2.EL1PCEN =
  0`) and emulated with the same software timer.  This matters: our own guest
  kernel uses `CNTP` for its tick and `CNTV` for its deadlines (HAL_Virt's
  c.timer is HAL_RK3399's), so each guest tick is one exit.  A hundred a second
  is cheap; the cost is measured in Phase 3 and, if it matters, the guest HAL
  moves its tick to `CNTV` when the hypervisor says it is running under one
  (`HAL_BoardInfo` flags).

### 4.3 Interrupts

Two back ends behind one module interface (`vgic_t`): **hardware** and
**software**.  The guest is always presented a GICv3 on the RK3399 and QEMU
`gic-version=3`, and a GICv2-compatible interrupt controller on the Pi.

* **RK3399, GIC-500: hardware.**  The stub's `ICC_SRE_EL2` turns on the
  system-register interface for the guest (`Enable`), and the list registers
  `ICH_LR<n>_EL2` carry the pending virtual interrupts: the module chooses what
  to inject, the stub programs the list registers on entry and writes back
  their state on exit; the guest's acknowledge, priority drop and EOI are all
  hardware (no exit).  The distributor and redistributors the guest sees are
  **emulated** in the module by stage-2 faults on their (unmapped) pages:
  enables, priorities, routing and the SPIs of emulated devices.  Physical
  devices are not passed to guests, so only emulated devices raise SPIs and the
  module simply sets the interrupt pending and, if the vCPU is in the guest,
  kicks it with an IPI (the stub then reloads the list registers: this is the
  one case where the guest exits just to be given an interrupt).
* **Pi 3 (BCM2836): software.**  There is nothing to virtualise, so the guest's
  controller is a **GICv2-style device emulated entirely in the monitor**
  (`vmrun`'s `c.vmm`, not the kernel: 12.5; distributor at `0x08000000`, CPU
  interface at `0x08010000`, the QEMU `virt` layout, so the guest HAL needs one
  more driver: HAL_Virt's GICv2, built, and QEMU's default machine's too).
  `vmrun` chooses it by itself on any host without GICv3 system registers
  (`OS_Hypervisor 0` bit 1 clear), since a guest's `ICC_*` accesses cannot be
  trapped there.  A pending, enabled, highest-priority interrupt
  for a vCPU is delivered by setting `HCR_EL2.VI` (or `VF`), which makes the
  guest take a virtual IRQ at its own vector when it unmasks; the guest's
  acknowledge and EOI are accesses to the emulated CPU interface and therefore
  two exits per interrupt (about a microsecond each on an A53; measured in
  Phase 3).  The guest's own tick is a software timer (4.2).  Everything
  else is common code with the hardware case.
* **IPIs between vCPUs** are SGIs written to the emulated distributor
  (`GICD_SGIR` or `ICC_SGI1R_EL1`, trapped: `ICH_HCR_EL2.TC` or, in software, the
  stage-2 fault); the module marks the target pending and kicks it.

### 4.4 PSCI and system registers

The guest's CPUs are started and stopped by **PSCI** over `HVC` (the DT the
module builds says `method = "hvc"`): `PSCI_VERSION`, `CPU_ON`, `CPU_OFF`,
`SYSTEM_RESET`, `SYSTEM_OFF` are exits the module handles, so HAL_Virt's
`HAL_SMPStartup` is unchanged.  The ID registers a guest reads (`MIDR`,
`MPIDR`, `ID_AA64*`) are the host's, with `MPIDR` set by VM and vCPU number
(`Aff0` = the vCPU).  `TSC` traps `SMC` (a guest that tries it is told "not
implemented").

## 5 Memory

* **Stage 2:** 4 KB granule, 40-bit IPA (two concatenated level-1 tables, the
  start level 1: 16 KB of table for a flat map), VMID 8 bits (16 where
  `ID_AA64MMFR1_EL1` says so); the VMID is allocated per VM and the stage-2 TLB
  for it flushed by `TLB_VMID` when a VMID is recycled.
* **Backing:** guest RAM is host memory: a dynamic area, pinned, in 2 MB
  blocks where the allocator can find them (block mappings at stage 2 cut the
  TLB cost; the kernel's `OS_Memory` allocator already hands out 2 MB blocks
  for the linear map), else 4 KB pages.  `VM_MapMemory(vm, ipa, host_address,
  size, flags)` is the whole interface: the host memory is mapped into the guest at
  `ipa` with the access in `flags` (read, write, execute; normal cached or
  device).  Nothing is demand-faulted from the host's own memory
  management in version 1, since our dynamic areas are pinned; a **memslot** can
  be marked "map on fault" so that a large, sparse guest (a 4 GB address space
  of which 256 MB is used) costs only what it touches.
* **MMIO:** the module leaves emulated devices **unmapped**; an access gives a
  data-abort exit with a decoded syndrome (`HPFAR_EL2` gives the IPA, `ESR_EL2.ISV`
  the register, size and direction), the VMM or module handles it and resumes the
  guest.  Devices with a fast path (a virtio queue doorbell, the GIC's own
  registers) are claimed by the module as **ioeventfd-like** regions so that
  the kernel completes the access without leaving the SWI.
* **Dirty tracking and snapshots:** stage-2 write protection with a per-memslot
  dirty bitmap, for live snapshots and for `VM_SaveState`.
* The kernel's own memory and the HAL's are never mapped in a guest; the stub's
  EL2 mapping covers the stub only.

## 6 Guest types

### 6.1 RiscOS-64 (Phase 1, the guest HAL)

HAL_Virt (`Sources/HAL/HAL_Virt`, built, section 7) is the guest's machine layer:
the same kernel and modules as the board images, with virtio drivers for what
is not a Pi's.  The image is booted by QEMU's `-kernel` (arm64 Image header),
by KVM tools the same way, and by our hypervisor, which loads it at the RAM
base + `0x80000` and passes the device tree.

### 6.2 Linux arm64

Any arm64 Linux with the `virt` device tree and virtio drivers (Debian's kernel
has all of them): the VMM loads the kernel `Image`, an initramfs optionally,
and a device tree it builds (memory, CPUs with `psci`, the GIC, the timer,
PL011, virtio-mmio devices); the guest boots as on QEMU `virt`.  Devices: virtio-blk
(root disc), virtio-net, virtio-console/PL011, virtio-gpu (framebuffer),
virtio-input, virtio-rng, virtio-fs (section 11.5) and vsock (11.4).

### 6.3 RISC OS 5, 32-bit

The 32-bit RISC OS 5 kernel needs a 32-bit HAL for the machine.  **Checked
10/12/2026: ROOL has no QEMU `virt` port.**  The RISC OS Open forum has
discussions ("Time for a Qemu port", "RISC OS on QEMU") that propose exactly
this (a generic Arm platform in QEMU plus virtio) and a patch by Timothy Baldwin
to QEMU for his RISC OS Linux project, but nothing finished.  So we write the
HAL: a small AArch32 `virt` HAL (GICv2 or v3, the architected timer, a PL011,
virtio-mmio), borrowing the structure of HAL_Virt.  The Cortex-A53 and A72 run
AArch32 at EL1 (`HCR_EL2.RW = 0` for that VM), so it runs at full speed, not through the
translator; the 32-bit modules, apps and the RISC OS Open sources stay
unchanged.  Not in QEMU TCG only: the same HAL runs on QEMU's `cortex-a15` AArch32
`virt`, which is how it is proven before the hypervisor exists.  Phase 5.

### 6.4 26-bit (RiscPC, Archimedes): a separate track

These ROMs need a different CPU (26-bit PC, ARM2/3/6/7) that no ARMv8 core has.
They run in **an emulator built on our translator** (the 32-bit translator
already runs 26- and 32-bit applications and modules on the boards), not in a
hypervisor VM: the machine's devices (IOC, MEMC, VIDC, IDE/floppy, keyboard) are
emulated in a native program that shows as a !VMs machine of kind "Old
machine".  Outline only: ROM image folder and installed ROMs in Configure
(section 10), an `ArmEmu` core that interprets or translates 26-bit code,
devices as in RPCEmu's design (not its code), disc images (adf, hdf).  Its own
plan, `Doc/Plans/OldMachines`, to be written when this track starts.

## 7 The `virt` machine and Phase 1 (built)

`Sources/HAL/HAL_Virt` is a clone of HAL_RK3399 with the board's drivers taken
out and the machine described by its device tree.

* **Entry.** The arm64 Image header, `text_offset 0x80000`, so QEMU's
  `-kernel` and any Linux-style loader put the image at the RAM base + 0x80000
  (`0x40080000` on QEMU `virt`); `X0` is the device tree.  EL1 (KVM, QEMU default)
  or EL2 (`virtualization=on`, `drop_to_el1`).
* **Device tree** (`c.fdt`): memory, `/memreserve/`, `/chosen/bootargs`, the CPUs
  and their MPIDR, the PSCI method (HVC or SMC), the GIC (v3: distributor and
  redistributors; v2: distributor and CPU interface), the timer's four PPIs,
  the PL011, fw_cfg and every `virtio,mmio` node.  The peripheral window to map
  is computed from what the tree names; nothing is hard-coded to QEMU's map.
* **GICv3** (`c.gic`): as HAL_RK3399's, plus what TF-A does there and nothing does
  here: wake each redistributor (`GICR_WAKER`), put SGIs, PPIs and SPIs in
  Group 1.  **GICv2 is not built yet** and is needed (4.3, QEMU's default
  machine).
* **Timer** (`c.timer`), **SMP** by PSCI (HVC or SMC from the tree), the
  **PL011** console and `HAL_UART*`, `HAL_Reset`/`HAL_PowerOff` by PSCI,
  `HAL_Random` from `RNDR` where the CPU has it.
* **HAL entry 147, `HAL_VirtDevice`** (Kernel `h.halapi`): the n'th virtio-mmio
  transport or fw_cfg, with its address and interrupt, which the virtio modules
  use; every other HAL answers none.
* **Kernel change** (`c.mmu`): the identity map of devices below RAM (QEMU
  `virt` has them at `0x08000000`, below RAM at `0x40000000`).  Pi and RK3399 map
  nothing there (their RAM starts at 0).
* **Image** `Images/Virt` (`gmake`): `work/Image`.  Run with
  `Tools/qemu/rq --machine virt` (section 12).

### 7.1 Virtio drivers (modules)

One shared transport, `Sources/HWSupport/Virtio` (`c.virtio`, `h.virtio`): the
virtio-mmio registers (legacy v1 and modern v2), the status handshake, feature
negotiation and split virtqueues, with queue memory from the PCI module's
contiguous uncached pool (`PCI_RAMAlloc`, so no cache maintenance).  Each
device is a module that compiles it in, in this order: **VirtioBlk** (block
device `VirtIO0`: FatFS and ADFS mount it), **VirtioNet** (a DCI driver for the
Internet stack, like the other network drivers), **VirtioConsole**, a display
(**VirtioGPU** or ramfb, through GraphicsV), **VirtioInput** (through the path
USB HID uses), **VirtioRNG** (feeds the kernel's pool).  Section 14 says what
works: the display is ramfb in the HAL (RKVideo, the GraphicsV driver the RK3399
uses, sits on it unchanged), the random generator is in the HAL (`HAL_Random`
is needed before any module), and VirtioConsole and VirtioGPU are not built.

## 8 The SWI interface

Like KVM's ioctls and Hypervisor.framework's calls, in the **VM** SWI group
(chunk `&82840`, 64 SWIs, proposed: the next free after `&82800`).  The module
is `Hypervisor`.  **Changed 10/12/2026 (thyp2, 12.3): `&82840` is ToolboxTestSWI's
and the facility is built as one kernel SWI, `OS_Hypervisor` (`&91`), with a
reason per call below; Doc.Interface.Hypervisor is the definition.  The calls
below are its reasons (`VM_Create` is `OS_Hypervisor 1`, and so on), the exits
are as 8.3.**  All are SMP-safe; a handle is a small integer owned by the
creating task (and closed if the task ends: a VM does not outlive the program
that made it unless it is handed to the VM service, below).

### 8.1 Permissions

`VM_Create` (and every call that makes or enters a VM) is allowed for:
the **administrators**, or an account with the **"may run VMs"** right.  The
right is one of the user database's rights (as "may use the audio group" is in
Users2): Configure (section 10) says who has it, the default is administrators.
Everyone may *list* the VMs they own.  A VM is owned by the account that made
it, runs its VMM threads as that account, and its disc images and folders are
under that account's Home or the default VM folder; the guest cannot reach
anything the owner could not (shared folders are the owner's, section 11.5).

### 8.2 Calls

| SWI | In / out | Does |
|---|---|---|
| `VM_Version` | out: version, features | Whether there is EL2, the stub's version, GIC virtualisation, AArch32 at EL1, VMID bits |
| `VM_Create` | in: flags (`VM_F_AARCH32`, `VM_F_SOFT_GIC`...), `ipa_bits` / out: vm | a new VM with no memory, no CPUs |
| `VM_Destroy` | vm | stops its vCPUs, frees stage-2 tables and its memory |
| `VM_MapMemory` | vm, ipa, host address, size, flags | map memory into the guest (RWX, cached or device); size 0 with `VM_UNMAP` removes |
| `VM_SetMemSlot` | vm, slot, ipa, size, flags | declare a region (RAM, "map on fault", dirty-tracked) |
| `VM_AddCPU` | vm, mpidr, entry / out: vcpu | a vCPU with its `run` block (8.3) mapped for the caller |
| `VM_Run` | vcpu | enter the guest; returns on an exit, `run.exit_reason` filled |
| `VM_GetRegs`, `VM_SetRegs` | vcpu, set (core, sysregs, FP), block | read or write the guest's registers |
| `VM_Interrupt` | vm, irq, level, [vcpu] | set an emulated interrupt line (a virtio device's SPI), or inject one |
| `VM_SetDevice` | vm, ipa, size, kind | claim an MMIO region for in-module emulation (the GIC, virtio queue doorbell) |
| `VM_Pause`, `VM_Resume` | vm | stop and start the vCPUs together |
| `VM_SaveState`, `VM_LoadState` | vm, file | the registers, the GIC state and the dirty memory, for snapshots (9.7) |
| `VM_Info` | vm or 0 | state, memory, CPUs, run time (for !VMs and `*VMList`) |
| `VM_Notify` | vm, event mask | register for the VM's events (stopped, crashed, ...) as a Wimp message |

### 8.3 Exits

`run` is a block shared between the module and the caller (not copied).
`run.exit_reason`:

| Reason | Fields | The VMM's job |
|---|---|---|
| `EXIT_MMIO` | ipa, size, is_write, data | emulate the device access, set `data` for a read, run again |
| `EXIT_HVC` | function, args | PSCI is done by the module; others (a paravirtual call) are the VMM's |
| `EXIT_WFI` | timeout | sleep until an interrupt or the timeout, run again |
| `EXIT_IRQ` | none | the vCPU thread was preempted; run again (done in the module unless a reschedule is needed) |
| `EXIT_SYSREG` | encoding, is_write, value | an unknown system-register access (debug, PMU): emulate or give the guest an undefined exception |
| `EXIT_DEBUG` | | breakpoint, for the Debugger's GDB stub (section 12, Phase 4) |
| `EXIT_SHUTDOWN` | kind (off, reset, crash) | `SYSTEM_OFF`/`SYSTEM_RESET` over PSCI, a triple fault of the stage-2 tables |
| `EXIT_FAIL` | syndrome | the guest or the hypervisor failed; the VM is stopped |

Anything the module can finish itself (PSCI, the vGIC's registers, the
timers, an `EXIT_IRQ`) never reaches the caller, so a simple VMM sees only
MMIO and shutdown.

### 8.4 Commands

`*VMList` (VMs, state, memory, CPUs), `*VMStart <name>`, `*VMStop <name> [-force]`
(a clean stop is a PSCI `SYSTEM_OFF` request to the guest's ACPI-like power
button, falling back to force after a timeout), `*VMInfo <name>`.

## 9 !VMs: the desktop app

Mock-ups: `vms-manager.png`, `vms-new-vm-wizard.png`, `vms-settings.png`,
`vms-running-vm.png`.  The look is the Paper theme of the real desktop (white
cards on the light window colour, blue default button, section lists and
segmented controls as the Configure pages and Disc manager use).  The
conventions below are RISC OS's, taken from the Style Guide and the 5.30 apps (the
Filer, Edit, Paint, Draw): there is **no Save As and no Open dialogue** anywhere
in it; saving is the standard save box from a menu leaf; opening is a
double-click or a drag.

### 9.1 The icon bar

* **Select** on the icon opens the **manager window** (9.2).  **Menu** opens
  the icon bar menu: the **quick-start list** (each VM by name, a running one
  marked, choosing one starts it, or shows it if it is running), a separator,
  **New VM...**, **Info** (the standard info box) and **Quit**.  **Adjust does
  nothing** (Andy, 28/11/2026).
* A VM that is running also has its own icon on the bar (its guest's icon), so
  it is one click to its window (Select) and its menu (Menu: Show, Pause,
  Snapshot, Stop...).  Quitting !VMs asks what to do with running VMs (stop
  them, or leave them running in the background: the VM service keeps them).

### 9.2 The manager window

A window whose toolbar is attached below the title bar, as the Disc manager's
is: **New VM...**, **Start**, **Pause**, **Stop**, **Snapshots...**,
**Settings...**, **Delete**.  Below it a list (name and one-line description,
state with a coloured dot, CPUs, memory, disc, display) and a details card for
the selected machine with **Show** and **Console**.  Selecting, Adjust-selecting,
dragging a row to the Pinboard (9.6) and the menu (Menu on a row: Start, Stop,
Settings, Snapshots, Duplicate, Delete, Show in Filer) are the Filer's usual
behaviours.  Delete asks for confirmation and says what is deleted (the VM's
folder; discs it shares are not).

### 9.3 The New VM wizard

In the **first-run wizard's style** (a white rounded card on the desktop
gradient, progress dots, a large heading with a subtitle, Back, Skip and a blue
Continue): seven steps: kind (RiscOS-64, Linux, RISC OS 5, an old Acorn machine:
the card shown in the mock-up), name, memory and CPUs (with what is left of the
Configure limit), disc (a new image of a size, or an existing one; for Linux, an
installer image), network (NAT or bridged), shared folder (none or one),
summary with **Create**.  A disc image **dropped on the wizard** is taken as
the installer or disc for the step it is on.  Escape skips the wizard and
makes the defaults for that kind, as the first-run wizard does.

### 9.4 The settings window

A window with a segmented tab control (General, Hardware, Discs, Network,
Folders, Display), the Configure pattern, and the standard **Default, Cancel,
Set** row: nothing is applied until Set.  Hardware: CPUs and memory sliders
with the cap shown; Discs: a list with **Add...** and **Remove** (a drag of an
image file on the window adds it: no file dialogue); Network: NAT or bridged
with the port forwards list (Add, Edit, Remove, as the Network page's lists);
Folders: shared folders (11.5) as a list; Display: size, scale, a console-only
option.  Settings that need the machine stopped are shaded while it runs.

### 9.5 VM display windows

A running VM has a window **per display**.  The guest's framebuffer is a
window's work area (the virtio-gpu or ramfb surface is composited by the Wimp
the way a video or a Wayland surface is, no copy where the compositor allows).
**Click inside to capture** keyboard and mouse: the pointer is the guest's, shown
by the guest's own cursor, and the title bar says "(captured)"; the **release key
is Ctrl+Alt on the right** (a configurable chord: Escape and Menu are the
guest's while captured, so neither can be the way out), and it is also released
when the window loses the input focus.  A guest with a tablet device (virtio-
input absolute pointer) needs no capture: the pointer moves in and out
seamlessly, as in other hypervisors.  Menu inside a captured window goes to the
guest; Menu on the title bar and the toolbar is the VM menu (Pause, Snapshot,
Send keys (Ctrl+Alt+Del), Reset, Stop, Resize to fit).  The window resizes
the guest display when the guest supports it (virtio-gpu, and the guest's
`wl_output` changes).  A drag of a disc image on the window attaches it (CD for an
iso, disc for img and qcow2, floppy for adf) and says so in the status line.

### 9.6 The VM file type and the Pinboard

A **VM definition** is a file of its own type (`VMachine`, `&xxx`, to allocate)
inside the VM's folder, with the VM's discs and snapshots beside it: double-
clicking it starts the VM (and brings up its window); dragging it to the Pinboard
puts an icon there that starts it; dragging to a Filer window copies the
definition and, with Shift, its folder.  The file is text (key=value lines:
kind, CPUs, memory, discs, network, folders), so it is editable and backed up
as any file.

### 9.7 Console tab, snapshots, shared folders

* **Console tab**: the guest's serial console (the PL011, or virtio-console)
  in a Terminal-style pane in the same window, with scrollback and save-to-file
  by the save box.  A guest with no display (a server) has only this.
* **Snapshots**: **Snapshots...** opens a list (name, date, size) with **Take**,
  **Restore**, **Rename**, **Delete**.  A snapshot is the registers, the GIC
  and timer state, the dirty memory and, for a copy-on-write disc (qcow2), a
  disc snapshot; restoring is "go back to this exact moment".  A snapshot
  taken while the VM runs is live (stage-2 write protection, 5).
* **Shared folders**: any RISC OS folder (on any filing system) can be shared
  with the guest, read-only or read/write, as a **virtio-fs** share (11.5);
  the guest mounts it by its tag.  It is the owner's account that is used
  for the access, always.

### 9.8 The VM service

!VMs is the UI; the machines are run by `vmrun`, a native program per VM (the
VMM: device emulation, the vCPU threads) that !VMs starts and which keeps
running if !VMs quits.  A VM therefore needs the desktop only to be seen.
`*VMStart` starts the same `vmrun`.

## 10 Configure: the "Virtual machines" page

Mock-up `vms-configure.png`.  **Administrators only**, in the **Network page's
pattern**: a section list on the left, the section on the right in cards with the
standard Default, Cancel, Set row.  Nothing in it applies until Set.

| Section | Contents |
|---|---|
| **General** | on or off for virtual machines on this computer; who may run them (Administrators, these users, Everyone) with a Choose... list of accounts; the default VM folder |
| **Resources** | the total memory all VMs together may use (a slider and the figure, with what is installed and what the desktop keeps back), and the CPU cap |
| **Networking** | NAT (the default: the guest gets 10.0.2.x behind the host's address, no setup) or bridged (a choice of the host's adaptors; Wi-Fi cannot bridge, so it is shaded there with the reason), and the **port forwards** list (host port, guest address and port, protocol; Add, Edit, Remove) |
| **Old machines** | the **ROM image folder** and the **installed ROMs**: a list (machine, ROM version, file) with Add... (drop a ROM file), Remove; the Archimedes and RiscPC ROMs are the user's own, never supplied |
| **Linux VM** | section 11.8 |
| **Status** | the running VMs (name, owner, CPUs, memory, run time), with **Stop** (clean) and **Stop now**, for an administrator to see and stop anyone's |

The app's own options (the release key, the default display size) live in
!VMs's Choices, not here (the 05/12/2026 rule: an app's settings are the app's).

## 11 Linux VM compatibility mode

Added 10/12/2026 on Andy's approval.  It sits **alongside** the native
LinuxSubsystem (Doc.Plans.LinuxSubsystem, `Doc.Plans.LinuxBinaries`), which
**stays the default**: it runs Linux programs directly on our kernel with our
GPU, with no second kernel's memory and no boot to wait for.  The Linux VM is
for the programs that need what our kernel does not provide: **Docker** and other
container runtimes, **Flatpak** (bubblewrap, namespaces), **AppImage** (FUSE),
**systemd** services, and **Chromium's own sandbox**.  It is the model of WSL2,
WSLg and ChromeOS's Crostini.

### 11.1 The guest

A minimal **Debian arm64** image (Debian's `debootstrap --variant=minbase`, with
`systemd`, `dbus`, `pipewire`, the Wayland client libraries, `fuse3`, `docker.io`
and `flatpak` on request, as separately installed layers), and a **tuned kernel**
(Debian's with the config cut down to the virtio and container features:
no drivers for hardware a VM does not have, `CONFIG_VIRTIO_*`, `VSOCKETS`,
`FUSE_FS`, `OVERLAY_FS`, `CGROUPS`, namespaces, `ZRAM`; built from source in our
Ports so it is reproducible and licence-checked).  It is a read-only base image
(squashfs) with a writable overlay on a qcow2 disc in the user's Home, so the
base is updated by replacing one file.

* **Started on demand**: opening a guest app (11.6), or Install of a VM app,
  starts it if it is not running; the first window appears when the app does.
  Boot target: the guest's `systemd` to `multi-user` in under 5 seconds on the
  RK3399 (kernel cmdline and unit set trimmed accordingly), measured in Phase 6.
* **Stopped when idle**: a guest with no windows, no containers, no
  running user processes other than systemd for a configurable time (default 10
  minutes) is shut down cleanly; its state is the overlay disc.
* **Memory budget, per board** (Configure, 11.8): ballooning (virtio-balloon) gives memory
  back when the guest is idle.  Defaults: **Pinebook Pro (4 GB): 1 GB
  guest, a 2 GB ceiling; Pi 3 (1 GB): off**, and the page says why ("this
  computer has 1 GB; the Linux VM needs about 512 MB to be useful").  The mode can
  be turned on at 512 MB by an administrator who accepts the squeeze.

### 11.2 Display: forwarding Wayland to our WaylandServer

The guest's Wayland apps must appear as **ordinary windows** of the RiscOS-64
desktop (as our native Linux apps do, through `WaylandServer`).  The options:

| Option | How | For | Against |
|---|---|---|---|
| **sommelier / virtio-wayland (Crostini)** | a Wayland proxy in the guest (sommelier) speaks the Wayland protocol over a virtio channel; the host side presents each surface | per-window integration; shared buffers can avoid copies with virtio-gpu | sommelier is ChromeOS code (BSD) with a ChromeOS-shaped host; needs a host compositor with the `virtio-wl` side, which is not packaged outside ChromeOS |
| **WSLg's RDP route** | Weston in the guest, RDP RAIL to the host's client | proven, the guest can be anything | an RDP stack on both sides and a codec path; every frame is compressed: more CPU and latency than a local copy |
| **waypipe** | a Wayland proxy pair that forwards protocol and shared memory buffers over any stream; compresses damaged regions; ready-made and packaged in Debian | **works over a plain vsock/virtio-console stream**, per-window, no changes to the apps, no compositor-side kernel work; the host end speaks to our own WaylandServer as a normal client | copies (not zero copy); needs the dmabuf support for GPU buffers (waypipe has a dmabuf path that matches 11.3) |

**Decision: waypipe, over vsock.**  Reasons: it is existing, maintained,
open-source (MIT), packaged in the guest by `apt`, per-window (each guest
toplevel is a window on our desktop, with our frame, shown with the "In the
Linux VM" badge), and needs only a byte stream, which vsock gives; the host
end is waypipe as a native client of our WaylandServer (the same one native Linux
apps use), so none of the VM's windows need new host compositor code.  The cost
(frame copies) is real for video, which is the case for the dmabuf path in 11.3.
sommelier is the escape hatch if per-window zero-copy matters more later, since
its virtio channel can ride the same vsock device; WSLg's RDP is rejected
because it puts a video codec in the loop of every window.

### 11.3 GPU

* **Phase 1 of the Linux VM: software rendering** (llvmpipe in the guest's
  Mesa), buffers by shared memory through waypipe.  Correct, no GPU
  dependency, slow for 3D and fine for ordinary apps.
* **Then virtio-gpu with virgl or venus forwarding to our Mesa/Panfrost.**
  *virgl* (OpenGL) and *venus* (Vulkan) put the guest's Mesa driver over the
  virtio-gpu command stream; the host side, `virglrenderer`, executes the commands
  on the host's GL/Vulkan driver, which is our **Mesa with Panfrost** on the
  RK3399 (GL 3.1; Doc.Plans.GPU) and the Pi's V3D.  Costs: `virglrenderer` and a
  host-side renderer process in the VMM (about 40 MB resident, a port to our
  CLib), a virtio-gpu device with **blob resources and dmabuf export** (so a
  guest buffer is a host dma-buf for WaylandServer to composite without a copy),
  the guest kernel's `virtio-gpu` DRM driver, and the cost per frame of the
  command copy; the GPU is shared with the native desktop, so a busy guest can slow
  the Wimp unless the VMM keeps its commands in a lower-priority queue (it does).
  Panfrost's GL 3.1 limits virgl to what that supports (venus needs Vulkan,
  which the T860 does not have: virgl only on the RK3399, venus later on the Pi
  4/5 class if ever).  This is why native LinuxSubsystem stays the default for
  anything graphical.

### 11.4 Audio

**PipeWire** (or PulseAudio, as the app needs, by `pipewire-pulse`) in the guest
sends audio to the host over **vsock** to a small host service that is a client
of **SoundStream**: each guest app's stream is a SoundStream stream (named
"App (Linux VM)"), so the volume, device choice and Notify's volume display
all work as they do for native apps.  No duplicate mixing or resampling: the
guest's PipeWire does *no* mixing beyond its own apps, the output node is a pass-
through "stream per app" sink (the 24/11/2026 rule: Linux audio APIs are thin
front ends on SoundStream).  Capture is the same path in reverse, gated by
the microphone permission of the owner.

### 11.5 Files

* **RISC OS filesystems into the guest: virtio-fs** (preferred) or 9p.  virtio-fs
  is FUSE over virtio with a host daemon (`virtiofsd`-style, written natively on
  our VFS: `OS_Path` and `OS_Descriptor`, the POSIX layer of
  Doc.Plans.UnixEnv); it has real POSIX semantics (inodes, locks, mmap through
  a DAX window later) and is what Docker bind mounts need; 9p is the fallback
  where the guest kernel lacks virtio-fs.  The mount appears at `/mnt/riscos/<tag>`.
* **File types and permissions mapped.** A RISC OS file's type is its extension in
  the guest (`Report,fff` appears as `Report.txt` by the existing MimeMap and the
  extension rules of LinuxBinaries, and the reverse on create); the file's
  RISC OS access bits are the guest's mode through the same mapping
  `OS_Path` uses ("mode and RISC OS access derived, not duplicated"); the owner
  is the share's account, mapped to the guest user with the same uid by a
  fixed convention; nothing else's files are visible.
* **Linux files in the Filer.** The guest's own filesystem (the overlay disc's
  `/home`) is browsable from the Filer as **`LinuxVM::`**, a filing system module
  talking to a small agent in the guest over vsock (read-only at first, then
  read/write with the same mapping), so a person can drag a file out of a
  container's world without a terminal.

### 11.6 Desktop integration

* **Clipboard**, both ways: text and images (and files by path through the
  share) via the Wayland data-device, which waypipe carries; the host side
  connects it to the desktop's clipboard (what the Wimp's global clipboard
  offers; Doc.Plans.Wayland).
* **Drag and drop**, both ways: dragging a file from the Filer onto a guest
  window is the share path plus a drop event; dragging out of a guest window
  saves through the standard save box from the guest's data offer.
* **Launching:** each guest app with a `.desktop` file is listed as an app
  of its own in the App Store and, once installed, gets a **launcher on the
  Apps folder and an optional Pinboard icon**; opening it starts the Linux VM
  if needed (with a "Starting the Linux VM..." progress note, Notify) and runs
  the command in the guest.  A running guest app has a **normal icon bar and
  Task manager entry**.
* **Notifications:** the guest's `org.freedesktop.Notifications` goes over
  vsock to Notify, with the app's name and icon; a click raises the window.
* **Window furniture:** the Linux apps keep the frame policy of
  Doc.Plans.WindowFrames (client-side frames for CSD apps, ours otherwise),
  with the **"In the Linux VM" badge** in the title bar's tooltip and the Task
  manager, not a coloured border.

### 11.7 The App Store

Mock-up `vms-linux-vm.png`.  Every app listing carries a **kind**: **Native** (a
RISC OS app or a native Linux app run by LinuxSubsystem) or **In the Linux VM**
(its package lives in the guest: `apt`, Flatpak or Docker image).  The listing
page shows the badge next to Install, and for a VM app the note "starts the
VM when opened".  Install of a VM app runs the guest's package manager in the
background, with a progress bar in the listing; Remove is the same.  Where
both exist (Firefox native and Firefox in the VM), the native one is the default
button and the VM one is under "Other versions".  **The user double-clicks
either way**: the same app icon on the Apps folder opens it, and the desktop
does the rest.

### 11.8 Configure: the "Linux VM" section

A section of the Virtual machines page (10): **Use the Linux VM** (on or off,
default off on a 1 GB machine and on elsewhere), **Memory** (the guest's
base and ceiling, the board's default shown), **Stop it when idle for** (a list:
never, 5, 10, 30 minutes), **Shared folders** (a list: folder, tag, read-only or
read/write; Home is shared by default, read/write, and the Public folder), **GPU
acceleration** (off, virgl: off until Phase 7), **Update the Linux image**
(button: checks and replaces the base image) and **Reset the Linux VM** (throws
away the overlay disc, with confirmation).  Settings the Linux VM only; the
rest of the page is for all machines.

### 11.9 Phasing of the Linux VM

Each phase ends with something provable (section 12 says on what):

| Phase | Delivers | Proves |
|---|---|---|
| L1 | the guest image builds (kernel config, debootstrap, squashfs), boots under **QEMU** with our VMM-less launch; virtio-blk, net, vsock, console | the image works at all, before our hypervisor is involved |
| L2 | on our hypervisor (Phase 3 and 4): the same image; `vmrun` for it; the Configure section | the hypervisor runs a real Linux; boot time; Docker `hello-world` |
| L3 | **waypipe over vsock**, windows on the desktop; the clipboard; software GL | a guest app is a normal window; the clipboard both ways |
| L4 | **virtio-fs** shares and `LinuxVM::`; file type and permission mapping | files both ways, permissions as designed |
| L5 | audio (vsock to SoundStream), notifications, drag and drop, App Store listings with the badge | a Flatpak app and an AppImage with sound; an app opened from the Apps folder |
| L6 | memory ballooning, start on demand, stop when idle, boot-time work | the 1 GB / 4 GB budgets hold; boot under 5 s |
| L7 | virtio-gpu with virgl to Panfrost, dmabuf export | GL apps at an acceptable frame rate; the cost measured |

## 12 Phases, tests, and what QEMU can and cannot prove

### 12.0 QEMU

QEMU 11.1 emulates EL2 with `-M virt,virtualization=on` (a Cortex-A53 or A72
at EL2 with stage 2 and, with `gic-version=3`, the GIC's virtualisation
extensions; `gic-version=2` gives the GICv2's GICH/GICV).  So the **hypervisor
itself can be built and proven in QEMU**: the stub, stage 2, the world switch, the
exits, the timers and both interrupt back ends (HW with GICv3, software by
refusing to use the list registers and running the GICv2 path as the Pi would).
What QEMU cannot prove: performance (TCG is not the hardware; there is no
useful number for exit costs), the Pi's real EL2 entry state (the VideoCore
firmware's), the BCM2836's interrupts, A72 and A53 microarchitecture, and the board
drivers.  Real-hardware phases are marked **[board]** and need the boards (the
Pinebook is Andy's: scheduled with him).

### 12.1 Phases

| Phase | Work | Tests |
|---|---|---|
| **0 Design** | this document, the mock-ups | Andy's approval |
| **1 `virt` HAL** (built: 12.2) | HAL_Virt, virtio-mmio drivers, Images/Virt, `rq --machine virt` | boot to the `*` prompt, then the desktop, on QEMU `virt` with a disc, network and display; `*SelfTest` clean; the boot time |
| **2 EL2 stub** | the stub in the HAL (3), `STUB_INIT`, `VM_ENTER` for a trivial guest (a few instructions that `HVC` and `WFI`), host-side `VM_Version`, `VM_Create`, `VM_MapMemory`, `VM_AddCPU`, `VM_Run` | in QEMU `virtualization=on`: a bare-metal guest test program (kernel self-tests `TestVM`) runs, exits for MMIO, `HVC`, `WFI`, a stage-2 fault; the host is unharmed (`*SelfTest` before and after); on the boards **[board]**: the same, and the stub inert when no VM runs (no change in a normal boot or the timings) |
| **3 RiscOS-64 guest on our hypervisor** | `vmrun`, a device model (PL011, virtio-blk, virtio-net, virtio-console), the vGIC (both back ends), timers (4.2), PSCI; the VM SWIs and `*VM...` commands | in QEMU: the Phase 1 image boots **inside** our hypervisor, which runs inside QEMU (nested in TCG: slow, correct) to the `*` prompt, on 1 and 4 vCPUs, both GIC back ends; a guest crash is contained; **[board]** the Pinebook (GIC HW back end) and the Pi (software back end): boot, and timings |
| **4 !VMs and Linux arm64** | the app (9), the wizard, settings, display windows, VM file type, snapshots, the Configure page (10); Linux guest (Image + virtio set), virtio-gpu or ramfb, virtio-input | Linux boots on the boards and in QEMU; the app is driven by screenshot and clicks (the project's rule: drive the UI, measure the screen); permissions tested with a non-admin account; **[board]** screenshots of every window and every Configure section |
| **5 RISC OS 5 32-bit** | the AArch32 `virt` HAL (6.3), `VM_F_AARCH32` (`HCR_EL2.RW = 0`) | RISC OS 5.30 boots on QEMU's `-M virt -cpu cortex-a15` first (no hypervisor), then in our VM on a A53/A72 **[board]** |
| **6 Linux VM mode** | L1 to L6 (11.9) | as 11.9 |
| **7 GPU for the Linux VM** | virglrenderer on Panfrost (11.3) | GL apps **[board]**; the cost |
| **Separate: old machines** | the translator-based emulator (6.4) | its own plan |

### 12.2 Phase 1: status (10/12/2026)

Built and working on QEMU; see section 14 for each driver and the boot times.

### 12.3 Phases 2 and 3 as built: the core and its interface (thyp2, 10/12/2026)

Numbering: this table's Phase 2 (EL2 stub) and the core of its Phase 3 (the
VM SWIs, vCPU run, exits, PSCI, interrupt injection) were built together on
branch `thyp2` (from `thyp`), as "Phase 2: the core" and "Phase 3: the
interface".  What stays in this table's Phase 3 is `vmrun`, the device models,
the vGIC and running the Phase 1 image inside a VM.

What was built, and how it differs from 3 to 5 above:

* **Entry (3.1) confirmed from the tree.**  All three HALs (BCM2837, RK3399,
  Virt) keep a `drop_to_el1` that now also installs `hyp_stub_vectors` in
  `VBAR_EL2` on every CPU that leaves EL2 (`Sources/Arch/AArch64/s/hyp`, in
  `libaarch64.a`, linked into the HAL only).  A new HAL entry 148,
  `HAL_Hypervisor`, tells the kernel whether the stub is in place (entered at
  EL2 or EL3) or not (EL1: "not available", logged at boot).  The Pi's
  firmware path and U-Boot's `booti` path both enter at EL2 or EL3 by the code,
  not yet by a board.
* **The stub (3.2)** has two vector tables, as Linux's: `hyp_stub_vectors`
  (installed at boot: HVC answers `STUB_VERSION` and `STUB_INIT` only) and
  `hyp_vectors` (installed by `STUB_INIT`, once per CPU, lazily, by the first
  `Run` on that CPU).  `STUB_INIT` turns the EL2 MMU on with a table the kernel
  builds: **an identity map of RAM in 2 MB blocks** (the kernel's tables, not
  a table in the HAL image: the kernel knows the RAM).  The CPU's area is 8 KB
  from the kernel's page allocator, not a HAL reservation.  `TLB_VMID` and
  `TLB_IPA` are there; `STUB_SHUTDOWN` is not.
* **The world switch (3.3)** saves and restores the host's FP and SIMD state
  as well as the guest's, eagerly (no `CPTR_EL2.TFP` laziness yet); the
  host's `X18` to `X30`, `SP_EL0/EL1`, the EL1 system registers listed in
  3.3, and `CNTV_CTL/CVAL` are saved in the CPU's area.  The guest runs with
  `HCR_EL2` = `RW | VM | SWIO | FMO | IMO | AMO | TWI | TSC` plus `VI`/`VF` from
  its interrupt lines (**not `DC`**: while `HCR_EL2.DC` is 1 the PE behaves as if
  `SCTLR_EL1.M` were 0, so a guest that turns its MMU on gets no stage 1; found
  when the Phase 1 image, run as a guest, jumped to its virtual addresses.  A guest
  with its MMU off gets Device memory, as on a real machine, and the host
  cleans what it writes to the guest and invalidates what it reads;
  `SWIO` makes DC ISW act as DC CISW); `MDCR_EL2` traps its debug and PMU registers; on a CPU
  with the GICv3 system registers `ICH_HCR_EL2` `TALL0 | TALL1 | TC` traps its
  use of `ICC_*` (otherwise a guest could acknowledge the host's interrupts);
  `CNTHCTL_EL2` gives it the counter but not the physical timer (4.2 as
  designed: `CNTP` traps).  `VMPIDR_EL2` is put back to the real `MPIDR_EL1` on
  every exit (EL1 reads it as `MPIDR_EL1`: found while designing, not by a
  bug).  A vCPU that follows another vCPU of its VM on a CPU flushes that
  CPU's stage 1 TLB entries for the VMID.
* **Interrupts (4.3): only the `HCR_EL2.VI`/`VF` route is built** (the one that
  works everywhere, and the Pi's).  The GICv2/GICv3 list-register back end
  and the emulated distributor are not.  **The host's `CNTV` deadline (4.2's
  `CNTHP` trick) is not built**: while a guest runs, the host's `CNTV` state
  is saved and the guest's loaded, so a host deadline set on that CPU waits
  for the tick (at most one tick late).
* **Memory (5)**: stage 2 with 31 to 39 address bits (one root page; 40 bits
  needs the concatenated root, not built), 4 KB granule, 2 MB blocks where
  aligned, VMIDs 1 to 255.  The hypervisor **allocates** a VM's RAM
  (`AllocMemory`: zeroed, contiguous) and copies in and out
  (`WriteMemory`, `ReadMemory`); `MapPhysical` is for modules.  Mapping a
  program's own pages without a copy (pinning), memslots, "map on fault",
  dirty tracking and snapshots are not built.
* **SWI (8)**: `OS_Hypervisor` (`&91`), reasons 0 to 16 (Doc.Interface.
  Hypervisor); `VM_Interrupt` as 0 to 1 line to a vCPU (no `ipa`/`irq` SPI
  routing without a vGIC), no `VM_SetDevice`, `VM_SaveState`, `VM_LoadState`,
  `VM_Notify`, `VM_Pause/Resume` (`Stop` does the pause).  A VM is freed with
  the task that made it.  The permission is `cred_may_run_vms`: root, group
  wheel or group kvm (`CRED_KVM`, gid 104).  **No `*VMList`, `*VMStart`,
  `*VMStop`, `*VMInfo` yet; only `*VMTest`.**
* **Tests**: `*VMTest` (57 checks, kernel `c.testhypervisor`, guest
  `s.testhypguest`: MMIO read and write, HVC, PSCI, a trapped system register,
  WFI, EL1/FP/timer state across exits, `CNTVOFF`, a virtual IRQ taken, PSCI
  `CPU_ON` and a second vCPU on another CPU, `SYSTEM_OFF`, four kinds of
  guest misbehaviour contained, a physical IRQ exit, stop and destroy of a
  running guest, every CPU creating and running guests at once, no page
  leaked); host tests in `Sources/Kernel/hosttest/hyptest.c`.  It runs from the
  `*` prompt and as part of `*SelfTest`; **the boot-time self-test run is not
  usable on the `virt` image** (it stops in `c.testmodules` where the test
  modules are missing: Phase 1's), so `rqv ... --append selftest=off` and
  `*VMTest` is how it is run.

* **The Phase 1 image as a guest (this table's Phase 3, first step) works in QEMU.**
  `*VMBoot <file>` (kernel `c.vmboot`, a test tool: an in-kernel VMM, not
  `vmrun`) runs `Images/Virt` `work/Image` as a guest of the hypervisor on one
  vCPU with 128 MB: it builds a device tree (memory, a CPU with PSCI by HVC, the
  GICv3, the four timer PPIs, a PL011), loads the image at `RAM + 0x80000` with the
  tree in X0, and emulates the PL011 (output to the log as `guest: ...`), the
  GICv3's registers (as registers that read back, with their identification
  words and a redistributor that wakes), the `ICC_*` registers and `CNTP_*` (by
  system register trap) and the timers' interrupts through the virtual IRQ line
  (a one-source GIC: `ICC_IAR1_EL1` gives PPI 27 or 30 when its timer is
  due).  Result, on QEMU 11.1 `-M virt,virtualization=on -cpu cortex-a72`, the
  hypervisor nested in TCG: the guest's HAL prints at once, the kernel starts its
  milestones 4, 5 (interrupts, the tick and preemptive threads, so the timer
  interrupt path works), 6, 8, 9 and the `*` prompt ("Supervisor") after about 25 s
  of the host's time, 510 console lines in 90 s, then idles in `WFI` (177147 `WFI`
  exits, 2394 host interrupts taken while it ran).  Run it with
  `Tools/qemu/hyptest vmboot`.  Not built: more than one vCPU, virtio devices, the
  GIC for any other interrupt, `vmrun`.
* **Found by it**: `HCR_EL2.DC` makes the guest's own stage 1 never come on
  (above); the first debugging hint was the guest's `ESR_EL1` (a data abort
  with `DFSC` 0, address size fault, at a virtual address used as physical).
* **Open**: the boot-time self-test run does not work on the `virt` image (it
  stops in `c.testmodules`, where TestSMP and TestLegacy are not in the image):
  Phase 1's.  The Pi image (QEMU `raspi3b`, EL2 at entry, no GICv3 system
  registers, the BCM2836 local interrupt controller) runs the boot-time pass and
  it passes there too: 57 checks, 0 failed, so the `HCR_EL2.IMO` route works with
  the Pi's controller as QEMU models it (`kernel8.img` from Images/BCM2837, qemu
  `-M raspi3b -kernel kernel8.img`, 70 s in).

What needs a board is in Doc.Interface.Hypervisor.  One correction to 2: the
RK3399's interrupt controller is a GIC-500 (GICv3), which is what 2 says; it
is not a GIC-400, which has the GICv2 `GICH`/`GICV` interface.

### 12.4 Phase 4 as built: vmrun, !VMs and the Configure page (tvms, 10/12/2026)

Branch `tvms` (from `thyp2`); `Sources/Apps/VMs` and `Doc/Interface/VMs` describe it; QEMU only
(`-M virt,virtualization=on`, nested in TCG), no board touched.

* **The monitor** (`c.vmm`, `c.vdev`, `c.vnet`, `c.vmdef`): a user-space VMM on `OS_Hypervisor`, one
  `OS_Thread` per vCPU, in two programs: `vmrun` (headless, `*VMStart`/`*VMList`/`*VMStop`) and `!VMs`.
  It makes the device tree, a GICv3 (distributor, redistributors, ICC_* by trap, priorities, SPI routing,
  SGIs for SMP), the physical timer in software and the virtual one in the CPU, a PL011, fw_cfg with
  ramfb, and virtio-mmio (legacy) blk, net and input; NAT as a user-mode stack over RiscOS-64's sockets
  (ARP, DHCP, ICMP to the gateway, UDP flows, TCP relayed).  Kernel changes it needed: `OS_Hypervisor`
  reason 19, **Counter** (the physical count, its frequency and the machine's CNTVOFF: the guest's
  timers cannot be emulated in a program without it); 4 KB (not 1 KB) copy chunks for
  ReadMemory/WriteMemory; and a **bug fix in `hyp_vcpu_interrupt`/`hyp_vm_stop`/destroy**: they read the
  volatile `on_cpu` three times, and a vCPU leaving the guest set it to -1 in between, so
  `ipi_send` indexed a CPU block with 0xFFFFFFFF and the host faulted in the kernel (found with 4
  vCPUs).
* **Results in QEMU** (nested TCG, 1 to 4 vCPUs): the Phase 1 RiscOS-64 image boots as a guest to its
  desktop and `*` prompt; its framebuffer shows in a Wimp window of `!VMs`; `*Cat` of a FAT disc on
  virtio-blk and `*Type` of a file on it; DHCP (10.0.2.15) and `*Ping 10.0.2.2` from it.  A **Debian 13
  arm64 netboot kernel** (6.12.117, sha256 checked against Debian's SHA256SUMS) with its installer initrd
  boots on 1 and 2 vCPUs to the installer and then a BusyBox shell on the PL011 (PSCI, arch timer,
  ttyAMA0 interrupt, three virtio devices), DHCP, ping, DNS through the NAT and a TCP fetch from
  deb.debian.org (HTTP 200).
* **Found by running Linux:** the guest reads `ICC_CTLR_EL1` through the trap and writes `ICC_AP0R<n>`
  for as many registers as its PRIbits say: with 8 priority bits QEMU's real interface has no
  `ICC_AP0R3` and the guest took an undefined instruction, so the monitor reports 5 (PRIbits 4).
* **!VMs** (`c.vms`, `c.vmlayout`, on Configure's `c.plugin`, `c.uikit`, `c.uipage`): the icon bar (Select
  manager, Menu quick-start list with the running machines ticked, New VM..., Info, Quit; Adjust does
  nothing), the manager (toolbar, list, card with Show and Console), the New VM wizard and the settings
  window (one dialogue made again per step), a display window per machine, a console window, VM files
  (type `&AE9`, double-click starts, the save box from Menu), `*VMStart/*VMStop/*VMList`.  Snapshots
  and shared folders are shaded "later".
* **Configure, Virtual machines** (`VMSetup`, `c.vmsetup`, `c.vmcfglayout`): General, Resources (the
  memory and CPU caps `!VMs`/`vmrun` enforce when they start a machine), Networking, Old machines,
  Linux VM (the last three shown as later) and Status (running machines, each stoppable).
* **Configure's Stop**: with a machine running from !VMs, Configure's Status section listed it and
  its Stop ended it (the manager showed Stopped and the display window closed).  Screenshots are in
  /projects/riscos-64/Backups/hyp-vms-shots.
* **Slow in nested TCG:** the guest's display shows in !VMs' window but a frame can take a minute under
  TCG (a full 1024 x 768 read is 55 ms; the rest is the sprite conversion and the Wimp's scaled plot, not
  profiled); the frame rate is throttled to a fifth of the program's time.  Real hardware is expected to be
  far faster; it is not measured.
* **Not done, or not proved:** the boards (nothing was run on the Pi or the Pinebook; the guest's GICv3
  needs the RK3399's GIC or, on the Pi, the software back end with a GICv2 HAL_Virt); the Modern theme
  (the QEMU host image boots Classic and `*WimpTheme Modern` did not change it, so only Classic was
  seen; the Configure page's icon `co_vms` has no Modern SVG); the pointer capture was driven by
  QEMU's monitor and the guest pointer followed on a slow nested guest only roughly; qcow2, virtio-gpu,
  virtio-console, a disc attached to a running machine, bridged networking and port forwards, snapshots,
  shared folders, RISC OS 5 and the old machines; the Linux guest's display (a `simple-framebuffer`
  node for ramfb is not made, so Linux has the console only).

### 12.5 Interrupts, timers and pinning as built (thyp3, 10/12/2026)

Branch `thyp3` (from `tpbfb`); QEMU only (`-M virt,virtualization=on`, nested in TCG); no board touched.
Doc.Interface.Hypervisor has the calls.

* **GICv3 virtual CPU interface (4.3, hardware back end).**  The stub (`s.hyp`) loads and saves
  `ICH_VMCR_EL2`, `ICH_AP0R/AP1R<n>_EL2` (as many as `ICH_VTR_EL2.PRIbits` has) and the list registers
  (`ListRegs + 1`) with the vCPU, takes `MISR`, `EISR` and `ELRSR` on the way out, and switches the
  interface off for the host.  `hyp_vcpu_t` grew by 208 bytes (`h.hyp`, offsets and static assertions).
  With option 1 the guest's `ICC_*` are the hardware's virtual ones: no `TALL0/TALL1/TC` traps, so
  `ICC_IAR1_EL1`, `ICC_EOIR1_EL1`, `ICC_PMR_EL1` and the rest cause **no exit** (`ICC_SGI1R_EL1` still
  traps, as `HCR_EL2.IMO` makes it).  The kernel keeps what is waiting for a free list register (32,
  highest priority first), refills at every entry, asks for a maintenance interrupt (`UIE`) when it has
  more than the registers hold, drops a list register's stale EOI bit after reporting it (a list register
  that is invalid but has EOI set keeps the maintenance interrupt asserted: found by the first test run,
  which hung), and decides for a WFI whether anything is pending (PMR, group enable, priority) before it
  exits.  The `HW` bit is always cleared: a guest's end of interrupt never deactivates a physical one.
  The maintenance interrupt is PPI 25; the HALs enable it (and PPI 26) in every redistributor.
  The old `HCR_EL2.VI` route is the fallback and is unchanged (no option 1, or a CPU without it).
* **Host deadline on CNTHP (4.2).**  The stub arms `CNTHP_CVAL/CTL_EL2` with the host's saved
  `CNTV_CVAL/CTL` on entry if it is enabled and not masked, and disables it on exit before the
  host's `CNTV` is put back.  `*VMTest` sets kernel timers while a guest spins on CPU 0: 0.3 ms
  mean, 0.4 ms worst in QEMU (unloaded host) where waiting for the tick averages 5 ms.  The check
  is a median because a loaded host delays single samples.  **Pi 3 (11/12/2026):** its `CNTHPIRQ`
  is bit 2 of the BCM2836 local timer interrupt control; HAL_BCM2837's `HAL_Init` sets it on every
  core when EL2 is the stub's, and `HAL_IRQSource` never reports it (the stub stops CNTHP before the
  host runs, so the host cannot see it pending).  QEMU raspi3b: 0.47 ms late in the middle against a
  0.20 ms control.  **GICv2 hosts** (HAL_Virt on `gic-version=2`): PPI 26 is banked in the
  distributor, and was off; now on in each CPU's bank (`v2_banked_init`): 6 to 8 ms late before,
  0.59 ms against a 0.45 ms control after.
* **WFI timer.**  Options 2 and 3: Run waits in the kernel when the guest sleeps in WFI, with a
  `ktimer_t` for the guest's virtual timer as host time, woken by an interrupt, Stop or Destroy
  (futex on a kernel word), and injects vINTID 27 itself when it is due (or returns with cause 1).
  `*VMTest`: 5 ms asked, 5.7 to 6.2 ms taken, the interrupt taken, no exit for the monitor.  vmrun
  still sleeps by its own futex timeout (it also owns the emulated CNTP), so it does not use these.
* **Pinning (5).**  `OS_Hypervisor 24, MapMemory` maps the caller's own pages: touched, held
  (`mmu_space_page_hold`), mapped page by page, held until Unmap, Destroy or the task ends.  `vmrun
  -pintest`: 12 checks, a write by the program is at once visible to the guest and the reverse.
  Not yet used by `vmrun` for guest RAM (its RAM stays `AllocMemory`, contiguous and in 2 MB blocks,
  which the TLB prefers; pinning is for sharing, as virtio-fs DAX will).
* **GICv2.**  HAL_Virt drives a GICv2 as well as a GICv3 (`c.gic`, `s.start`), chosen from the device
  tree: boots on QEMU `gic-version=2` to the `*` prompt on 4 CPUs, every CPU ticking, IPIs, the UART
  and virtio SPIs and IPv6 router advertisements received.  vmrun has a GICv2 for guests (`-gic2`):
  distributor (ITARGETSR, SGIR, banked first words) and CPU interface (IAR, EOIR, PMR, BPR, RPR,
  HPPIR) emulated by MMIO exits, interrupts by `HCR_EL2.VI`: the Pi 3's path.
* **Robustness pass (11/12/2026, thyp3).**  Every host QEMU can give, booted with the self-tests on,
  then `*VMTest` twice at the prompt, all clean: virt `gic-version=3,virtualization=on` (77 checks),
  virt `gic-version=2,virtualization=on` (62: no list registers), raspi3b (62; QEMU enters it at EL2,
  as the Pi's firmware does).  Found and fixed on the way: HAL_Virt's `drop_to_el1` wrote `ICC_SRE_EL2`
  on a CPU without GICv3 system registers, so a GICv2 host with EL2 stopped with nothing on the serial
  line (it now reads `ID_AA64PFR0_EL1.GIC` first); the GICv2 bank had PPI 26 off, so the host's
  deadline waited for the tick there (above); `vmrun` gave a GICv3 to guests of hosts that cannot trap
  one (it now picks the GICv2 itself where `Info` bit 1 is clear: every Pi 3); the kernel's module
  self-test read the word before a module it had not found (Images.Virt has no test modules), a data
  abort that stopped the boot-time self-tests and restarted the machine (fixed, and Images.Virt now
  carries TestLegacy and TestSMP).  `*VMTest` gained a check that runs on every host: option 2 alone
  (guest mode 12 sleeps in WFI until its virtual timer; Run returns cause 1 after 5 to 9 ms).
  **Guests** (the table below): RiscOS-64 to its prompt and Debian's installer to its first screen
  under the virtual CPU interface, the software GICv3 and the GICv2, on GICv3 and GICv2 hosts; and on
  the **raspi3b host (the Pi 3's route: no GIC, vmrun's GICv2, the virtual IRQ line, CNTHP through the
  BCM2836)**: RiscOS-64 to its prompt in about 70 s of guest time (181592 exits, 179579 of them MMIO),
  typed input reaching it through the PL011's interrupt, its tick running in WFI exits; and Debian's
  installer to its first screen (41956 exits, 384 MB).
* **The guest's CNTV on every CPU (4.2, second rule).**  The rule says the guest's timer interrupt is a
  physical one that takes it out; it was, on CPU 0 only, whose CNTV interrupt is on as the kernel's
  deadline timer.  On the other CPUs nothing had turned it on, so a running guest heard its timer at
  the host's next tick.  The kernel now enables each CPU's CNTV device (`hal_timer_device(cpus + n)`)
  when it first prepares that CPU's stub.  `*VMTest` measures it with a guest spinning on CPU 1 (mode 13):
  0.15 to 0.19 ms late on virt, 0.06 to 0.12 ms on raspi3b; with the enable taken out, 6.5 ms (QEMU virt).
  Final counts: 77 checks on a GICv3 host, 62 on a GICv2 host and on raspi3b.  Guests again after it:
  Debian's installer under the virtual CPU interface (44636 exits; 56 s against 178 s before, though
  the host's load differs), and RiscOS-64 on the raspi3b host to its prompt (227399 exits).
* **Stale "running" files.**  `vmrun` refused a machine whose `R_` file a reset had left behind
  ("running already", for ever); `vmrun_list` now removes them when the hypervisor has no machine.
* **Lazy FP: not done.**  The FP and SIMD registers are saved and loaded eagerly on every entry and
  exit.  `CPTR_EL2.TFP` laziness needs a trap handler for the guest and for the host (the host's
  FP state is live in the kernel's threads), and the exit count the guests take, not the register
  copy, is what the numbers say to attack first.

Numbers (QEMU 11.1.2 TCG, nested, host load 20 to 40 from other agents, so wall times mean nothing and
the exit counts are what is repeatable):

Each row is one `Tools/qemu/vmbench` run on a host booted with `selftest=off` (4 CPUs, 2 GB), the guest on
the vCPUs shown, to a marker on the guest's console: RiscOS-64 (Images.Virt, 256 MB, a 1024 x 768 ramfb
display, a virtio-blk disc, NAT) to "the \* prompt follows"; Debian 13's netboot installer (Linux
6.12.117, 512 MB, console only) to its `screen` status line ("1*installer").  The counts are those of the
`-debug` line after the marker (up to 5 s later).  Measured 11/12/2026, host load about 15.

| Guest | Host GIC | Guest's GIC (vmrun) | vCPUs | Exits | MMIO | System register | WFI | Wall clock |
|---|---|---|---|---|---|---|---|---|
| RiscOS-64 | v3 | v3, virtual CPU interface (default) | 1 | 251116 | 242127 | 987 | 0 | 242 s |
| RiscOS-64 | v3 | v3, software (`-sw`) | 1 | 245721 | 234521 | 4038 | 0 | 214 s |
| RiscOS-64 | v3 | v2 (`-gic2`) | 1 | 421535 | 406885 | 1638 | 0 | 572 s |
| RiscOS-64 | v2 | v2 (chosen by vmrun) | 1 | 241694 | 234781 | 938 | 0 | 204 s |
| RiscOS-64 | v3 | v3, virtual CPU interface | 4 | 362336 | 283650 | 5186 | 43581 | 244 s |
| Debian installer | v3 | v3, virtual CPU interface | 1 | 34998 | 18541 | 24 | 0 | 178 s |
| Debian installer | v3 | v2 (`-gic2`) | 1 | 210345 | 167442 | 24 | 0 | 631 s |
| Debian installer | v2 | v2 (chosen by vmrun) | 1 | 201165 | 160367 | 24 | 0 | 599 s |

What they say: the RiscOS-64 guest's exits are MMIO either way (its boot log goes to the PL011, a byte
an exit, and its drivers touch virtio's registers), so the virtual CPU interface only takes its system register
exits from about 4000 to about 1000 (what is left is its CNTP tick, emulated); Linux, which takes many
more interrupts than it prints, makes about six times the exits with the GICv2 (its acknowledge and end
of interrupt are each an MMIO exit) as with the virtual CPU interface.  The GICv2 rows are the Pi 3's
route.  The 4-vCPU guest brought all four CPUs up by PSCI, each taking exits; under nested TCG each took
more than the guest kernel's second to come online, so its boot log says "did not come online within a
second" for each before "online" (a TCG artefact: a vCPU is a host thread competing with QEMU's).

What the QEMU runs cannot show: the cost of an exit (TCG's, not an A53's or an A72's), the Pi's
EL2 entry, the BCM2836, and the GIC-500's behaviour with `ICH_HCR_EL2.En` while a physical interrupt
is pending (QEMU models it, a GIC-500's list registers and maintenance interrupt are the
RK3399's to prove).

TryBoot plan for the Pinebook (not run: the board was another agent's):

1. Take `/projects/riscos-64/boardlock.sh` (read it first); release between steps; never hold 20 minutes.
2. Build the Pinebook image from `thyp3` merged with `tpbfb` (the merge is the coordinator's; `thyp3` only
   touches `Sources.Arch.AArch64 s.hyp h.hyp`, `Sources.HAL.HAL_RK3399 c.gic` (PPI 25 and 26 on),
   HAL_Virt (`s.start`, `c.gic`), HAL_BCM2837 (`c.init`, `c.irq`, `h.bcm2837`: CNTHPIRQ), the kernel's
   hypervisor files and `c.testmodules`, `Images.Virt`, and `Sources.Apps.VMs c.vmm c.vmrun h.vmint h.vmm`).
3. `Tools/pi/rd kernel` is not allowed; use TryBoot with that image (Backups/scripts, memory
   notes), serial at `/dev/ttyUSB0` 1500000 baud as the first thing to watch.
4. On the serial log: "hypervisor: the GICv3 virtual CPU interface has N list registers" (the GIC-500's is 4,
   priority bits 5), then `*VMTest`: 77 checks; the CNTHP check is the one to read (0.3 ms
   mean in QEMU; on the A53s and the A72s alike, and with the vCPU moved between the clusters).
5. `*Run <vmrun> Test` with the RiscOS-64 guest on one vCPU, then Debian's netboot kernel: look for
   `vgic-hw` in the `-debug` line (`vmrun <machine> -debug`), `sysreg` near zero, and the guest reaching its
   prompt.  `-sw` for the same machine is the comparison.  If the board hangs on the first run, boot
   again and run with `-sw` first: that isolates the list registers from the rest.
6. Things to watch for on the real GIC-500: the guest taking a maintenance interrupt storm (a stale list
   register: `*VMTest` would hang there), PPI 25/26 priority and group (the HAL gives them its one
   priority and Group 1), `ICC_SRE_EL2.Enable` (the HAL's `drop_to_el1` sets it), and TF-A's view of
   `ICH_*` (it does not trap them).
7. `*VMTest` twice more, then leave the board booted on its installed kernel.

TryBoot plan for the Pi 3 (not run: boards offline 11/12/2026): the same steps with the Pi's image, `rd`
at 172.16.10.76, and these to read: "HAL: HAL_Init: CNTHPIRQ enabled on every core" and "hypervisor:
available ... GICv3 system registers absent"; `*VMTest` 62 checks with the deadline and guest timer checks under 1 ms
(it was up to a tick before CNTHPIRQ); then vmrun with the RiscOS-64 guest (`gicv2-sw` in the `-debug`
line, chosen by vmrun) to its prompt, and typing at it.  A hang at the first guest entry would point at
the firmware's EL2 state (`HCR_EL2`, `CNTHCTL_EL2`) rather than at the GIC, which is not involved.

## 13 Open points

1. **GICv2 in HAL_Virt**: done in thyp3 (12.5); the Pi's own back end (a guest GICv2 from vmrun on a
   Pi 3) is built and proved in QEMU raspi3b only (11/12/2026: *VMTest and a RiscOS-64 guest to its
   prompt).  The Pi 3 has no GIC at all: its guests' GICv2 is wholly vmrun's, two MMIO exits for each
   interrupt, and that is the honest ceiling of a Pi guest (no list registers, no direct timer
   interrupt: the guest's CNTV firing is a physical interrupt that takes the vCPU out, and vmrun latches
   it).
2. **EL2 on the Pi** is assumed from the HAL's `drop_to_el1` which handles EL3 and
   EL2; QEMU raspi3b enters at EL2 and the stub works there; the real firmware's entry (armstub8) is to be
   confirmed on the board (the boot line "hypervisor: available"), with the BCM2836's CNTHPIRQ and
   `HCR_EL2.IMO` behaviour (physical IRQs to EL2 while a guest runs).
3. **Number allocations**: the SWI is `OS_Hypervisor` `&91` (12.3; `&82840` was
   taken by ToolboxTestSWI) and the file type for VM definitions is ours
   until ROOL's list is asked (Doc.Plans.Allocations).
4. **qcow2** for guest discs: a reader and writer for qcow2 (backing files,
   snapshots) is a module of its own; Phase 4 starts with raw images and adds it.
5. **Security**: a guest can use a stage-2 mapping error, a vGIC bug or a device model bug
   to attack the host: the device models run in `vmrun` (a user-level program
   as the VM owner), not in the kernel, which is why only the vGIC's hot
   paths and the timers are in the module.  A fuzzing pass over the MMIO exit
   path is part of Phase 3's exit.

## 14 Phase 1 status and measurements (10/12/2026, branch thyp)

All on QEMU 11.1.2, `-M virt,gic-version=3`, `-cpu cortex-a72`, no real board
touched.  `Tools/qemu/rqv` starts and drives instances (`--machine-opts
virtualization=on` gives EL2; `--display` adds ramfb and virtio-keyboard and
-mouse; `--disc FILE` virtio-blk; `--smp`, `-m`).

| Part | State | Evidence |
|---|---|---|
| HAL_Virt boot, device tree, GICv3, timers, PL011, PSCI SMP, `HAL_Reset`/`HAL_PowerOff` | done | `*` prompt at 0.6 to 1.7 s of guest time on 1, 4 and 8 CPUs, 512 MB to 4 GB; `*CPUs` shows ticks, switches and IPIs on every CPU; typed input echoes |
| Entry at EL2 (`virtualization=on`) | done | HAL logs "entered at EL2, running at EL1"; PSCI by SMC then, HVC at EL1, both from the tree |
| `*SelfTest` | done | boot-time and `*` prompt self-tests, 0 failed, at 54 s under TCG with the tests on |
| virtio-blk (VirtioBlk) | done | `*Devices` shows `VirtIO0`; `FatFS::VIRTDISK.$` catalogued and a file read; legacy transport (QEMU's default); the modern transport is coded and not exercised |
| virtio-net (VirtioNet) | done | DCI driver `vn0`; IPv6 router advertisement and addresses by SLAAC; `Ping 10.0.2.2` 4/4 at 0 ms; interrupt driven (device 79 counts) |
| virtio-console | **not built** | PL011 is the console; needed for guests without one (the hypervisor's device model, Phase 3) |
| display | done as **ramfb** in the HAL (`HAL_VideoInfo`/`SetMode`, fw_cfg DMA); virtio-gpu not built | desktop on screen: Pinboard icons, icon bar, Filer window opened by a click (screendumps, 640 x 480 default mode) |
| virtio-input (VirtioInput) | mouse done; keyboard attached, **typed characters not yet confirmed**, no key repeat | pointer moves and clicks drive the desktop; the keyboard driver reuses USB's `keymap` and `inputmerge`; check with a real keystroke test next |
| virtio-rng | done in the HAL (`HAL_Random` falls back to it when the CPU has no `RNDR`) | "Random: virtio-rng ... is the hardware generator" in the boot log |
| GICv2 | **not built** | needed by Phase 3's Pi back end and for QEMU's default `gic-version` |
| `Images/Virt`, `Tools/qemu/rqv` | done | `gmake -C Images/Virt` makes `work/Image` (13 MB with the desktop); `rqv start 1 --display --wait` |

Kernel changes: the identity map covers devices below RAM, and no longer
underflows when RAM reaches past 4 GB (`c.mmu`); `h.halapi` gains entry 147
(`HAL_VirtDevice`), and the Pi and RK3399 HALs' tables grew by one stub entry.

Boot times (host load about 5 to 15 from other agents; QEMU TCG, 4 to 8 host
threads busy; wall clock from QEMU start; screendump polled each second):

| Machine | To the `*` prompt | To the icon bar on screen |
|---|---|---|
| raspi3b (`rq`, 09/12/2026, Doc.Testing.QEMU) | 93 s | 117 s |
| virt, 1 CPU, 512 MB | 2.2 s wall (0.7 s guest) | 2.5 s |
| virt, 4 CPUs, 2 GB | 3.3 s wall (1.7 s guest) | 5 to 7 s |
| virt, 8 CPUs, 4 GB | 1.6 s wall (1.0 s guest) | 4.8 s |

About 20 times faster than raspi3b: no SD card or USB bus to enumerate, no
firmware mailbox, and virtio completes at once.  More CPUs did **not** help
under TCG on this loaded host (each vCPU is a host thread competing with the
other agents' QEMUs); on KVM they would.  The numbers are for comparing
machines, not a promise (QEMU's timing is not the board's).

### 14.1 What the next agents need to know

* HAL_Virt supports GICv3 and (thyp3) GICv2, with or without EL2
  (`gic-version=3` is rqv's default).
* Stub installation (Phase 2) goes in `Sources/HAL/HAL_Virt/s/start`
  `drop_to_el1` (and the board HALs'), after the point it reads
  `CurrentEL`; today it enters EL1 and abandons EL2.
* Virtio modules compile `Sources/HWSupport/Virtio/c/virtio` in; queue memory
  is `PCI_RAMAlloc` (the PCI module is in `Images/Virt`).
* After claiming a device vector a driver must enable it with `OS_Hardware`
  entry 1 (`HAL_IRQEnable`): the kernel's `OS_ClaimDeviceVector` does not.
* `rqv type` sends a character at a time: the kernel's console loses bytes
  in a burst longer than the PL011's FIFO when it is busy.
