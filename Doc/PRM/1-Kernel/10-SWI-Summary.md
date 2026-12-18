# 10. SWI summary

## Introduction

This chapter lists every kernel SWI number: the 21 RiscOS-64 adds, the RISC OS ones it
keeps (marked changed or as RISC OS 5.30), and the 13 it withdraws. It is made from
`Sources/Kernel/SWIs`, the definitions the kernel's SWI table is built from (166
SWIs defined, none planned), and checked against the handlers' files.

- **new**: RiscOS-64's own; full entry in [chapter 11](11-SWIs-New.md).
- **changed**: a RISC OS SWI whose RiscOS-64 behaviour differs from RISC OS 5.30 in a
  way its definition states; entry in [chapter 12](12-SWIs-Existing.md).
- **same**: as RISC OS 5.30 apart from the 64-bit register rules of chapter 2; see the
  RISC OS 5.30 PRM. Its RiscOS-64 definition is still in chapter 12, for its register
  widths and safety level.
- **Safety** and **Interrupts** are the SWI's own (a SWI with reasons may set them per
  reason; see its entry). Below SAFE, the dispatcher holds the RISC OS lock (chapter 5).
- **Source** is the file in `Sources/Kernel/` holding the handler.

Every SWI from &200 up belongs to a module (by its 64-SWI chunk) and is described in the
volume for that module.

## New SWIs

| SWI | Name | Status | Safety | Interrupts | Source |
|---|---|---|---|---|---|
| &80 | [OS_VFS](11-SWIs-New.md#os_vfs-swi-80) | new | SAFE | on | c/osvfs |
| &81 | [OS_Process](11-SWIs-New.md#os_process-swi-81) | new | SAFE | on | c/osprocess |
| &82 | [OS_Thread](11-SWIs-New.md#os_thread-swi-82) | new | SAFE | on | c/osthread |
| &83 | [OS_Futex](11-SWIs-New.md#os_futex-swi-83) | new | SAFE | on | c/futex |
| &84 | [OS_Signal](11-SWIs-New.md#os_signal-swi-84) | new | SAFE | on | c/ossignal |
| &85 | [OS_Clock](11-SWIs-New.md#os_clock-swi-85) | new | SAFE | on | c/osclock |
| &86 | [OS_VM](11-SWIs-New.md#os_vm-swi-86) | new | SAFE | on | c/osvm |
| &87 | [OS_Descriptor](11-SWIs-New.md#os_descriptor-swi-87) | new | SAFE | on | c/osdescriptor |
| &88 | [OS_Path](11-SWIs-New.md#os_path-swi-88) | new | SAFE | on | c/ospath |
| &89 | [OS_Debug](11-SWIs-New.md#os_debug-swi-89) | new | SAFE | on | c/osdebug |
| &8A | [OS_Terminal](11-SWIs-New.md#os_terminal-swi-8a) | new | SAFE | on | c/terminal |
| &8B | [OS_Screen](11-SWIs-New.md#os_screen-swi-8b) | new | SAFE | on | c/screen |
| &8C | [OS_Module32](11-SWIs-New.md#os_module32-swi-8c) | new | UNSAFE | on | c/module |
| &8D | [OS_Worker](11-SWIs-New.md#os_worker-swi-8d) | new | SAFE | on | c/worker |
| &8E | [OS_MessageQueue](11-SWIs-New.md#os_messagequeue-swi-8e) | new | SAFE | on | c/mqueue |
| &8F | [OS_Subsystem](11-SWIs-New.md#os_subsystem-swi-8f) | new | SAFE | on | c/subsystem |
| &90 | [OS_SIMD](11-SWIs-New.md#os_simd-swi-90) | new | SAFE | caller | c/simd |
| &91 | [OS_Hypervisor](11-SWIs-New.md#os_hypervisor-swi-91) | new | SAFE | caller | c/oshypervisor |
| &92 | [OS_Seat](11-SWIs-New.md#os_seat-swi-92) | new | SAFE | caller | c/seat |
| &93 | [OS_BootOrder](11-SWIs-New.md#os_bootorder-swi-93) | new | SAFE | caller | c/bootorder |
| &94 | [OS_Security](11-SWIs-New.md#os_security-swi-94) | new | SAFE | caller | c/security |
| &95 | [OS_Interrupts](11-SWIs-New.md#os_interrupts-swi-95) | new | SAFE | caller | c/irq |
| &96 | [OS_CrashLog](11-SWIs-New.md#os_crashlog-swi-96) | new | SAFE | on | c/crashlog |

## Changed SWIs

| SWI | Name | Status | Safety | Interrupts | Source |
|---|---|---|---|---|---|
| &04 | [OS_ReadC](12-SWIs-Existing.md#os_readc-swi-04) | changed | SAFE | caller | c/input |
| &05 | [OS_CLI](12-SWIs-Existing.md#os_cli-swi-05) | changed | SAFE | on | c/cli |
| &06 | [OS_Byte](12-SWIs-Existing.md#os_byte-swi-06) | changed | SAFE | off | c/osbyte |
| &07 | [OS_Word](12-SWIs-Existing.md#os_word-swi-07) | changed | SAFE | on | c/vdu |
| &08 | [OS_File](12-SWIs-Existing.md#os_file-swi-08) | changed | SAFE | on | c/filing |
| &09 | [OS_Args](12-SWIs-Existing.md#os_args-swi-09) | changed | SAFE | on | c/filing |
| &0A | [OS_BGet](12-SWIs-Existing.md#os_bget-swi-0a) | changed | SAFE | on | c/filing |
| &0B | [OS_BPut](12-SWIs-Existing.md#os_bput-swi-0b) | changed | SAFE | on | c/filing |
| &0C | [OS_GBPB](12-SWIs-Existing.md#os_gbpb-swi-0c) | changed | SAFE | on | c/filing |
| &0D | [OS_Find](12-SWIs-Existing.md#os_find-swi-0d) | changed | SAFE | on | c/filing |
| &0F | [OS_Control](12-SWIs-Existing.md#os_control-swi-0f) | changed | SAFE | off | c/environment |
| &11 | [OS_Exit](12-SWIs-Existing.md#os_exit-swi-11) | changed | SAFE | off | c/environment |
| &13 | [OS_IntOn](12-SWIs-Existing.md#os_inton-swi-13) | changed | SAFE | caller | c/riscoslock |
| &14 | [OS_IntOff](12-SWIs-Existing.md#os_intoff-swi-14) | changed | SAFE | caller | c/riscoslock |
| &16 | [OS_EnterOS](12-SWIs-Existing.md#os_enteros-swi-16) | changed | SAFE | off | c/environment |
| &17 | [OS_BreakPt](12-SWIs-Existing.md#os_breakpt-swi-17) | changed | SAFE | off | c/environment |
| &1A | [OS_UpdateMEMC](12-SWIs-Existing.md#os_updatememc-swi-1a) | changed | SAFE | on | c/screen |
| &1C | [OS_Mouse](12-SWIs-Existing.md#os_mouse-swi-1c) | changed | SAFE | on | c/mouse |
| &1D | [OS_Heap](12-SWIs-Existing.md#os_heap-swi-1d) | changed | PER-RESOURCE | off | c/heap |
| &1E | [OS_Module](12-SWIs-Existing.md#os_module-swi-1e) | changed | UNSAFE | on | c/module |
| &1F | [OS_Claim](12-SWIs-Existing.md#os_claim-swi-1f) | changed | UNSAFE | on | c/vectors |
| &21 | [OS_ReadUnsigned](12-SWIs-Existing.md#os_readunsigned-swi-21) | changed | SAFE | on | c/convert |
| &22 | [OS_GenerateEvent](12-SWIs-Existing.md#os_generateevent-swi-22) | changed | SAFE | off | c/events |
| &24 | [OS_SetVarVal](12-SWIs-Existing.md#os_setvarval-swi-24) | changed | SAFE | on | c/sysvars |
| &25 | [OS_GSInit](12-SWIs-Existing.md#os_gsinit-swi-25) | changed | SAFE | on | c/gstrans |
| &29 | [OS_FSControl](12-SWIs-Existing.md#os_fscontrol-swi-29) | changed | SAFE | on | c/filing |
| &2A | [OS_ChangeDynamicArea](12-SWIs-Existing.md#os_changedynamicarea-swi-2a) | changed | UNSAFE | on | c/dynamicarea |
| &2C | [OS_ReadEscapeState](12-SWIs-Existing.md#os_readescapestate-swi-2c) | changed | SAFE | off | c/input |
| &2E | [OS_SpriteOp](12-SWIs-Existing.md#os_spriteop-swi-2e) | changed | SAFE | on | c/vdu |
| &2F | [OS_ReadPalette](12-SWIs-Existing.md#os_readpalette-swi-2f) | changed | SAFE | on | c/vdu |
| &31 | [OS_ReadVduVariables](12-SWIs-Existing.md#os_readvduvariables-swi-31) | changed | SAFE | on | c/vdu |
| &32 | [OS_ReadPoint](12-SWIs-Existing.md#os_readpoint-swi-32) | changed | SAFE | on | c/vdu |
| &33 | [OS_UpCall](12-SWIs-Existing.md#os_upcall-swi-33) | changed | SAFE | on | c/upcall |
| &34 | [OS_CallAVector](12-SWIs-Existing.md#os_callavector-swi-34) | changed | SAFE | caller | c/vectors |
| &35 | [OS_ReadModeVariable](12-SWIs-Existing.md#os_readmodevariable-swi-35) | changed | SAFE | on | c/vdu |
| &36 | [OS_RemoveCursors](12-SWIs-Existing.md#os_removecursors-swi-36) | changed | SAFE | on | c/vdu |
| &37 | [OS_RestoreCursors](12-SWIs-Existing.md#os_restorecursors-swi-37) | changed | SAFE | on | c/vdu |
| &38 | [OS_SWINumberToString](12-SWIs-Existing.md#os_swinumbertostring-swi-38) | changed | SAFE | on | c/swiname |
| &3A | [OS_ValidateAddress](12-SWIs-Existing.md#os_validateaddress-swi-3a) | changed | SAFE | on | c/memcheck |
| &3B | [OS_CallAfter](12-SWIs-Existing.md#os_callafter-swi-3b) | changed | SAFE | on | c/ticker |
| &3E | [OS_InstallKeyHandler](12-SWIs-Existing.md#os_installkeyhandler-swi-3e) | changed | SAFE | off | c/input |
| &3F | [OS_CheckModeValid](12-SWIs-Existing.md#os_checkmodevalid-swi-3f) | changed | SAFE | on | c/vdu |
| &41 | [OS_ClaimScreenMemory](12-SWIs-Existing.md#os_claimscreenmemory-swi-41) | changed | SAFE | on | c/vdu |
| &44 | [OS_PrettyPrint](12-SWIs-Existing.md#os_prettyprint-swi-44) | changed | SAFE | on | c/prettyprint |
| &45 | [OS_Plot](12-SWIs-Existing.md#os_plot-swi-45) | changed | SAFE | on | c/vdu |
| &49 | [OS_ReadArgs](12-SWIs-Existing.md#os_readargs-swi-49) | changed | SAFE | on | c/readargs |
| &4B | [OS_ClaimDeviceVector](12-SWIs-Existing.md#os_claimdevicevector-swi-4b) | changed | UNSAFE | off | c/devices |
| &4C | [OS_ReleaseDeviceVector](12-SWIs-Existing.md#os_releasedevicevector-swi-4c) | changed | UNSAFE | off | c/devices |
| &4D | [OS_DelinkApplication](12-SWIs-Existing.md#os_delinkapplication-swi-4d) | changed | SAFE | off | c/vectors |
| &4F | [OS_HeapSort](12-SWIs-Existing.md#os_heapsort-swi-4f) | changed | SAFE | on | c/heapsort |
| &51 | [OS_ReadMemMapInfo](12-SWIs-Existing.md#os_readmemmapinfo-swi-51) | changed | SAFE | on | c/memory |
| &54 | [OS_AddCallBack](12-SWIs-Existing.md#os_addcallback-swi-54) | changed | SAFE | off | c/callback |
| &56 | [OS_SetECFOrigin](12-SWIs-Existing.md#os_setecforigin-swi-56) | changed | SAFE | on | c/vdu |
| &57 | [OS_SerialOp](12-SWIs-Existing.md#os_serialop-swi-57) | changed | SAFE | caller | c/vdu |
| &58 | [OS_ReadSysInfo](12-SWIs-Existing.md#os_readsysinfo-swi-58) | changed | SAFE | caller | c/sysinfo |
| &59 | [OS_Confirm](12-SWIs-Existing.md#os_confirm-swi-59) | changed | SAFE | on | c/confirm |
| &5A | [OS_ChangedBox](12-SWIs-Existing.md#os_changedbox-swi-5a) | changed | SAFE | on | c/vdu |
| &5C | [OS_ReadDynamicArea](12-SWIs-Existing.md#os_readdynamicarea-swi-5c) | changed | UNSAFE | on | c/dynamicarea |
| &5D | [OS_PrintChar](12-SWIs-Existing.md#os_printchar-swi-5d) | changed | SAFE | off | c/printer |
| &5E | [OS_ChangeRedirection](12-SWIs-Existing.md#os_changeredirection-swi-5e) | changed | SAFE | off | c/output |
| &5F | [OS_RemoveCallBack](12-SWIs-Existing.md#os_removecallback-swi-5f) | changed | SAFE | off | c/callback |
| &61 | [OS_SetColour](12-SWIs-Existing.md#os_setcolour-swi-61) | changed | SAFE | on | c/vdu |
| &64 | [OS_Pointer](12-SWIs-Existing.md#os_pointer-swi-64) | changed | SAFE | on | c/vdu |
| &65 | [OS_ScreenMode](12-SWIs-Existing.md#os_screenmode-swi-65) | changed | SAFE | on | c/vdu |
| &66 | [OS_DynamicArea](12-SWIs-Existing.md#os_dynamicarea-swi-66) | changed | UNSAFE | on | c/dynamicarea |
| &67 | [OS_AbortTrap](12-SWIs-Existing.md#os_aborttrap-swi-67) | changed | SAFE | off | c/aborttrap |
| &68 | [OS_Memory](12-SWIs-Existing.md#os_memory-swi-68) | changed | SAFE | on | c/memory |
| &6A | [OS_Reset](12-SWIs-Existing.md#os_reset-swi-6a) | changed | UNSAFE | off | c/hal |
| &6B | [OS_MMUControl](12-SWIs-Existing.md#os_mmucontrol-swi-6b) | changed | UNSAFE | off | c/mmu |
| &6C | [OS_ResyncTime](12-SWIs-Existing.md#os_resynctime-swi-6c) | changed | SAFE | on | c/clock |
| &6D | [OS_PlatformFeatures](12-SWIs-Existing.md#os_platformfeatures-swi-6d) | changed | SAFE | caller | c/sysinfo |
| &6E | [OS_SynchroniseCodeAreas](12-SWIs-Existing.md#os_synchronisecodeareas-swi-6e) | changed | SAFE | on | c/swiname |
| &76 | [OS_NVMemory](12-SWIs-Existing.md#os_nvmemory-swi-76) | changed | SAFE | on | c/cmos |
| &7A | [OS_Hardware](12-SWIs-Existing.md#os_hardware-swi-7a) | changed | UNSAFE | off | c/hal |
| &7B | [OS_IICOp](12-SWIs-Existing.md#os_iicop-swi-7b) | changed | SAFE | caller | c/hal |
| &7C | [OS_LeaveOS](12-SWIs-Existing.md#os_leaveos-swi-7c) | changed | SAFE | caller | c/environment |
| &7D | [OS_ReadLine32](12-SWIs-Existing.md#os_readline32-swi-7d) | changed | SAFE | caller | c/input |
| &7F | [OS_HeapSort32](12-SWIs-Existing.md#os_heapsort32-swi-7f) | changed | SAFE | on | c/heapsort |
| &D0 | [OS_ConvertHex1](12-SWIs-Existing.md#os_converthex1-swi-d0) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D1 | [OS_ConvertHex2](12-SWIs-Existing.md#os_converthex2-swi-d1) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D2 | [OS_ConvertHex4](12-SWIs-Existing.md#os_converthex4-swi-d2) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D3 | [OS_ConvertHex6](12-SWIs-Existing.md#os_converthex6-swi-d3) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D4 | [OS_ConvertHex8](12-SWIs-Existing.md#os_converthex8-swi-d4) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D5 | [OS_ConvertCardinal1](12-SWIs-Existing.md#os_convertcardinal1-swi-d5) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D6 | [OS_ConvertCardinal2](12-SWIs-Existing.md#os_convertcardinal2-swi-d6) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D7 | [OS_ConvertCardinal3](12-SWIs-Existing.md#os_convertcardinal3-swi-d7) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D8 | [OS_ConvertCardinal4](12-SWIs-Existing.md#os_convertcardinal4-swi-d8) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &D9 | [OS_ConvertInteger1](12-SWIs-Existing.md#os_convertinteger1-swi-d9) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DA | [OS_ConvertInteger2](12-SWIs-Existing.md#os_convertinteger2-swi-da) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DB | [OS_ConvertInteger3](12-SWIs-Existing.md#os_convertinteger3-swi-db) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DC | [OS_ConvertInteger4](12-SWIs-Existing.md#os_convertinteger4-swi-dc) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DD | [OS_ConvertBinary1](12-SWIs-Existing.md#os_convertbinary1-swi-dd) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DE | [OS_ConvertBinary2](12-SWIs-Existing.md#os_convertbinary2-swi-de) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &DF | [OS_ConvertBinary3](12-SWIs-Existing.md#os_convertbinary3-swi-df) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E0 | [OS_ConvertBinary4](12-SWIs-Existing.md#os_convertbinary4-swi-e0) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E1 | [OS_ConvertSpacedCardinal1](12-SWIs-Existing.md#os_convertspacedcardinal1-swi-e1) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E2 | [OS_ConvertSpacedCardinal2](12-SWIs-Existing.md#os_convertspacedcardinal2-swi-e2) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E3 | [OS_ConvertSpacedCardinal3](12-SWIs-Existing.md#os_convertspacedcardinal3-swi-e3) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E4 | [OS_ConvertSpacedCardinal4](12-SWIs-Existing.md#os_convertspacedcardinal4-swi-e4) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E5 | [OS_ConvertSpacedInteger1](12-SWIs-Existing.md#os_convertspacedinteger1-swi-e5) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E6 | [OS_ConvertSpacedInteger2](12-SWIs-Existing.md#os_convertspacedinteger2-swi-e6) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E7 | [OS_ConvertSpacedInteger3](12-SWIs-Existing.md#os_convertspacedinteger3-swi-e7) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |
| &E8 | [OS_ConvertSpacedInteger4](12-SWIs-Existing.md#os_convertspacedinteger4-swi-e8) | changed | SAFE | on | c/convert (one routine and a table, made by a macro) |

## SWIs as RISC OS 5.30

| SWI | Name | Status | Safety | Interrupts | Source |
|---|---|---|---|---|---|
| &00 | [OS_WriteC](12-SWIs-Existing.md#os_writec-swi-00) | same | SAFE | off | c/output |
| &01 | [OS_WriteS](12-SWIs-Existing.md#os_writes-swi-01) | same | SAFE | off | c/output |
| &02 | [OS_Write0](12-SWIs-Existing.md#os_write0-swi-02) | same | SAFE | off | c/output |
| &03 | [OS_NewLine](12-SWIs-Existing.md#os_newline-swi-03) | same | SAFE | off | c/output |
| &0E | [OS_ReadLine](12-SWIs-Existing.md#os_readline-swi-0e) | same | SAFE | caller | c/input |
| &10 | [OS_GetEnv](12-SWIs-Existing.md#os_getenv-swi-10) | same | SAFE | off | c/environment |
| &12 | [OS_SetEnv](12-SWIs-Existing.md#os_setenv-swi-12) | same | SAFE | off | c/environment |
| &15 | [OS_CallBack](12-SWIs-Existing.md#os_callback-swi-15) | same | SAFE | off | c/environment |
| &18 | [OS_BreakCtrl](12-SWIs-Existing.md#os_breakctrl-swi-18) | same | SAFE | off | c/environment |
| &19 | [OS_UnusedSWI](12-SWIs-Existing.md#os_unusedswi-swi-19) | same | SAFE | off | c/environment |
| &1B | [OS_SetCallBack](12-SWIs-Existing.md#os_setcallback-swi-1b) | same | SAFE | off | c/environment |
| &20 | [OS_Release](12-SWIs-Existing.md#os_release-swi-20) | same | UNSAFE | on | c/vectors |
| &23 | [OS_ReadVarVal](12-SWIs-Existing.md#os_readvarval-swi-23) | same | SAFE | on | c/sysvars |
| &26 | [OS_GSRead](12-SWIs-Existing.md#os_gsread-swi-26) | same | SAFE | on | c/gstrans |
| &27 | [OS_GSTrans](12-SWIs-Existing.md#os_gstrans-swi-27) | same | SAFE | on | c/gstrans |
| &28 | [OS_BinaryToDecimal](12-SWIs-Existing.md#os_binarytodecimal-swi-28) | same | SAFE | on | c/convert |
| &2B | [OS_GenerateError](12-SWIs-Existing.md#os_generateerror-swi-2b) | same | SAFE | off | c/oserror |
| &2D | [OS_EvaluateExpression](12-SWIs-Existing.md#os_evaluateexpression-swi-2d) | same | SAFE | on | c/evaluate |
| &30 | [OS_ServiceCall](12-SWIs-Existing.md#os_servicecall-swi-30) | same | UNSAFE | caller | c/module |
| &39 | [OS_SWINumberFromString](12-SWIs-Existing.md#os_swinumberfromstring-swi-39) | same | SAFE | on | c/swiname |
| &3C | [OS_CallEvery](12-SWIs-Existing.md#os_callevery-swi-3c) | same | SAFE | on | c/ticker |
| &3D | [OS_RemoveTickerEvent](12-SWIs-Existing.md#os_removetickerevent-swi-3d) | same | SAFE | on | c/ticker |
| &40 | [OS_ChangeEnvironment](12-SWIs-Existing.md#os_changeenvironment-swi-40) | same | SAFE | off | c/environment |
| &42 | [OS_ReadMonotonicTime](12-SWIs-Existing.md#os_readmonotonictime-swi-42) | same | SAFE | off | c/clock |
| &43 | [OS_SubstituteArgs](12-SWIs-Existing.md#os_substituteargs-swi-43) | same | SAFE | on | c/substargs |
| &46 | [OS_WriteN](12-SWIs-Existing.md#os_writen-swi-46) | same | SAFE | off | c/output |
| &47 | [OS_AddToVector](12-SWIs-Existing.md#os_addtovector-swi-47) | same | UNSAFE | on | c/vectors |
| &48 | [OS_WriteEnv](12-SWIs-Existing.md#os_writeenv-swi-48) | same | SAFE | off | c/environment |
| &4E | [OS_RelinkApplication](12-SWIs-Existing.md#os_relinkapplication-swi-4e) | same | SAFE | off | c/vectors |
| &50 | [OS_ExitAndDie](12-SWIs-Existing.md#os_exitanddie-swi-50) | same | SAFE | off | c/environment |
| &55 | [OS_ReadDefaultHandler](12-SWIs-Existing.md#os_readdefaulthandler-swi-55) | same | SAFE | off | c/environment |
| &5B | [OS_CRC](12-SWIs-Existing.md#os_crc-swi-5b) | same | SAFE | on | c/convert |
| &71 | [OS_CallASWIR12](12-SWIs-Existing.md#os_callaswir12-swi-71) | same |  |  | c/swi (the dispatcher's own) |
| &7E | [OS_SubstituteArgs32](12-SWIs-Existing.md#os_substituteargs32-swi-7e) | same | SAFE | on | c/substargs |
| &C0 | [OS_ConvertStandardDateAndTime](12-SWIs-Existing.md#os_convertstandarddateandtime-swi-c0) | same | SAFE | on | c/datetime |
| &C1 | [OS_ConvertDateAndTime](12-SWIs-Existing.md#os_convertdateandtime-swi-c1) | same | SAFE | on | c/datetime |
| &E9 | [OS_ConvertFixedNetStation](12-SWIs-Existing.md#os_convertfixednetstation-swi-e9) | same | SAFE | on | c/convert |
| &EA | [OS_ConvertNetStation](12-SWIs-Existing.md#os_convertnetstation-swi-ea) | same | SAFE | on | c/convert |
| &EB | [OS_ConvertFixedFileSize](12-SWIs-Existing.md#os_convertfixedfilesize-swi-eb) | same | SAFE | on | c/convert |
| &EC | [OS_ConvertFileSize](12-SWIs-Existing.md#os_convertfilesize-swi-ec) | same | SAFE | on | c/convert |
| &ED | [OS_ConvertVariform](12-SWIs-Existing.md#os_convertvariform-swi-ed) | same | SAFE | on | c/convert |
| &100-&1FF | [OS_WriteI](12-SWIs-Existing.md#os_writei-swi-100-to-1ff) | same | SAFE | off | c/output |

## Withdrawn SWIs

A withdrawn SWI keeps its number defined, and calling it gives &1E6 "SWI &n not known". The reasons are the definitions' own.

| SWI | Name | Why |
|---|---|---|
| &4A | OS_ReadRAMFsLimits | it reports the start and end of the RAM disc's dynamic area (s.MoreSWIs, ReadRAMFSLimits_Code, which is OS_ReadDynamicArea on ChangeDyn_RamFS); the RAM disc here is not an area of memory with two ends, it is files in the module area that grow and shrink as they are written (FileSys.RAMFS c.module), so there is no pair of addresses to give. How much room it has is OS_FSControl 49 on RAM:, like any other filing system. |
| &52 | OS_ReadMemMapEntries | it reads CAM entries, each saying where one physical page is mapped and with what access; here a page may be mapped in the shared space, in a dynamic area and in any number of tasks at once, which one entry for each page cannot say. OS_Memory 0, 64 and 65 convert between page numbers, logical and physical addresses. |
| &53 | OS_SetMemMapEntries | it writes CAM entries, which is to say it maps and unmaps any page of memory at will; that would let a module undo the protections of an address space it does not own, and this kernel does not offer it. Memory is claimed and mapped through OS_DynamicArea, OS_Module or OS_VM, each of which knows whose the memory is. |
| &60 | OS_FindMemMapEntries | it fills in CAM entries from the logical addresses in them, and there is no CAM map here (see OS_ReadMemMapEntries); OS_Memory 0, 64 and 65 do the conversions it was used for. |
| &62 | OS_ClaimSWI | it would let a module take over another module's SWI chunk; RISC OS 5's own kernel does not provide it either, and says why in its SWI table: "added these to get round OS_ClaimSWI and OS_ReleaseSWI (should not have been allocated here)" (Kernel s.Kernel, JTABLE). |
| &63 | OS_ReleaseSWI | the other half of OS_ClaimSWI, and withdrawn for the same reason. |
| &69 | OS_ClaimProcessorVector | it replaces an entry in the processor's own exception vector table, which the 32-bit kernel keeps as a table of addresses in zero page (s.ExtraSWIs, ClaimProcVecSWI). Here the vector table is AArch64's, at EL1, shared by every CPU and entered with the stack and the address space of whatever was interrupted; handing one entry to a module would give it the exception path with no way back. What it is used for is offered in other shapes: a device's interrupt through OS_ClaimDeviceVector, an exception a debugger wants to see through OS_Debug, and a fault in a range of memory through OS_AbortTrap. |
| &6F | OS_CallASWI | it took the SWI to call in R10, which is where every SWI number now goes (Doc.Interface.ABI, "SWIs"); OS_CallASWIR12 remains. |
| &70 | OS_AMBControl | it manages application memory blocks, the pages the 32-bit Wimp swaps in and out of the one application slot that every task shares; here each task has an address space of its own and nothing is swapped (Doc.Interface.Programs). |
| &72 | OS_SpecialControl | it reached processor-specific control registers on the ARM3; RISC OS 5's own kernel answers "SWI not known" for it (Kernel s.Kernel, JTABLE: "The following SWIs are not available in this kernel"). |
| &73 | OS_EnterUSR32 | it put the caller into the ARM's 32-bit user mode; a program here runs at EL0 and a module at EL1, and there are no other modes to enter. |
| &74 | OS_EnterUSR26 | it put the caller into the ARM's 26-bit user mode, which AArch64 does not have at all. |
| &75 | OS_VIDCDivider | it set the VIDC video controller's clock divider, which was Acorn hardware of the 1980s and 1990s. |

## Numbers not used

Within &00 to &1FF, a number with neither a definition nor a withdrawal (for example
&77 to &79, &95 to &BF and &EE to &FF) is not in the kernel's table and gives
"SWI not known" (`Sources/Kernel/c/swi`).

## Related

- [Chapter 11: new SWIs](11-SWIs-New.md), [chapter 12: existing SWIs](12-SWIs-Existing.md).
- `Doc/Reference/OS`, the plain-text reference `Tools/swigen` writes from the same file.
- `Doc/Plans/Allocations`, the register of RiscOS-64's own numbers.

