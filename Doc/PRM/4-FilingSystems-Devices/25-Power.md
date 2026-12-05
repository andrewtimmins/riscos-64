# Power: CPUPerf, power modes and Portable (battery, sleep)

## CPUPerf (New)

| | |
|---|---|
| Module | CPUPerf |
| Chunk | &81FC0 |
| HAL | `HAL_CPUPerf` (entry 143) |
| Source | `Sources/HWSupport/CPUPerf/c/module`, `c/governor`, `c/settings` |

CPUPerf chooses each cluster's operating point by load and caps it by
temperature:

- A ticker every 2 cs wakes a worker.
- The worker reads every CPU's busy and idle time (`OS_Process 16`)
  every 20 ms, and the temperatures every 250 ms.
- It asks the HAL for a new point when the governor moves. The PLL and
  regulator work runs under the I2C bus lock, never the RISC OS lock.
- Above a sensor's critical trip the machine switches off
  (`OS_Reset "&OFF"`) and logs why.
- At `Service_Portable` freeze (sleep), CPUPerf drops to its slowest
  point.

### Power modes

| Mode | Value | Meaning |
|---|---|---|
| Auto | 0 | By load (default) |
| Performance | 1 | As fast as temperature allows |
| Powersave | 2 | Slowest |
| Custom | 3 | Each cluster within a min/max range |

There are two settings:

- The **system** mode is for administrators only (root or group wheel,
  gid 10).
- Any user may set a **session** mode (Auto, Performance or Powersave).
  It is never saved, and ends at log-off (`Service_UserLoggedOff`)
  or restart.

### CPUPerf_Read (&81FC0)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 0 |
| On exit | X1 | first cluster's clock in MHz (0 if none) |
| | X2 | second cluster's clock in MHz (0 if none) |
| | X3 | the fastest any cluster may run, in MHz |
| | X4 | first sensor's temperature in m°C (0 if unknown) |
| | X5 | its throttling trip in m°C |

### CPUPerf_Settings (&81FC1)

X0 is the reason.

| R0 | Entry | Exit |
|---|---|---|
| 0 read | | R1 system mode, R2 clusters, R3 mode in force, R4 session mode or -1 |
| 1 write system mode | R1 mode (administrator) | |
| 2 read cluster | R1 cluster | R2 Custom min, R3 Custom max in MHz (0 no limit), R4 clock now, R5 load (% of busiest CPU), R6 heat cap in MHz |
| 3 write cluster's Custom range | R1 cluster, R2 min, R3 max (administrator) | |
| 4 cluster's points | R1 cluster, R2 block of 4 + 4×16 + 24 bytes | +0 count, +4 each point's kHz, +68 name |
| 5 read sensor | R1 sensor | R2 m°C (-1000000000 if unreadable), R3 throttle trip, R4 hard trip, R5 switch-off trip, R6 name, R7 number of sensors |
| 6 write session mode | R1 0, 1, 2, or -1 for the system's | Custom is refused |

`*CPUSpeed [Auto|Performance|Powersave|Custom ...]` (**New**). Configure's
Processor page (`Sources/SystemRes/DesktopBoot/Configure/c/cpusetup`)
uses these SWIs.

Services: `Service_Portable` (&8A) and `Service_UserLoggedOff` (&81C44).

## Portable (Changed from 5.30 PortableHAL)

| | |
|---|---|
| Chunk | &42FC0, **5.30**'s PortableHAL SWIs in order and number |
| HAL | `HAL_BMU` (137), `HAL_Backlight` (139), `HAL_PowerOff` (140) |
| Source | `Sources/HWSupport/Portable/c/module`, `c/bmu`, `c/sleep` |

### Kept from PortableHAL

- The SWIs, and which of them give "SWI not known": Speed with no CPU
  clock device, Control, Stop and others, as `s.StPortable`.
- The errors from &B40.
- `EnumerateBMU`'s numbering (BMU 0 is the system's).
- `ReadBMUVariable`'s -1 for an unknown value.

So BatMgr and other 5.30 software see the battery's charge, voltage,
time left and charger.

### RiscOS-64 additions

- **Power off.** `CommandBMU` RemovePower switches the machine off
  through the HAL.
- **Power key.** The key is read every 0.1 s and starts a shutdown
  (`TaskManager_Shutdown` in the desktop) from a callback.
- **Sleep.** Closing the lid, or `Portable_Stop`, blanks the screen
  (ScreenBlanker, backlight off) and sends `Service_Portable`
  FreezeRequest and Freeze, so drivers quiesce. Opening the lid, the
  power key, a key press, mouse movement (with the lid open) or
  `*Wake` sends Unfreeze. Nothing is powered off, so waking cannot
  fail.
- **Pi.** HAL_BMU reports no battery, so the BMU SWIs give "No battery
  management on this machine". Sleep still works:
  - `ReadFeatures` offers Stop.
  - A key press or mouse movement wakes the machine.
  - The CPUs are parked by the kernel (`Sources/Kernel/c/hotplug`),
    because spin-table CPUs cannot be powered off.
  - With `Portable$SleepPanel On`, the HDMI output is switched off.
- `Portable_Idle` does nothing (it is not offered). The kernel idles
  the CPUs.
- `Portable_SleepTime`, `WakeTime`, `EnumerateBMU`, `ReadBMUVariables`
  and `ReadSensor` occupy &42FCC-&42FD2. Their registers follow the
  RISC OS 5.30 PortableHAL documentation as far as the code was
  checked. Read `c/module` before relying on anything beyond that.

### * Commands (all New)

- `*BatteryInfo`
- `*Desktop_Power` (starts !Power: the battery status item, Modern
  look)
- `*Brightness [<level>]`
- `*Sleep [-Blank] [-Wake <seconds>]`
- `*Wake`
- `*LidSwitch Closed|Open|Real`
- `*LidAction [Sleep|Blank|Nothing]`. The choice is kept in `Choices:Boot.PreDesk.LidAction`.
- `*LidHibernate [<minutes>|Never]`: hibernates (the kernel's `*Hibernate`) after the lid has been closed that long
- `*PanelTest [<count>]`, `*PanelSource [Big|Little]` (RK3399 VOP) and `*SuspendTest`: test commands
- `*SleepInfo`
- `*LowHibernate [On|Off]`

Services handled (cmhg): &7E, &60, &49, &4A, &53, &27, &7A, &7B.

## Related

[The HAL interface](10-HAL.md), [Sound](20-Sound.md) (the speaker
amplifier).
