# toa: URI handler + OnlineAccounts (20/12/2026)

## Done
- Worktree /projects/riscos-64/RiscOS-64-toa, branch toa from main f79d4ec1b.
- Doc/Plans/OnlineAccounts written and committed (design; some parts outline).
- Survey: no URI module in tree; 32-bit AcornURI 0.27 read (RiscOS Sources/Networking/URI);
  RO10 notes read for comparison (handles checked, buffer terminator bug).
  Callers (VMs c/vms 2098, CrashRep App c/main 1202, Pinboard c/panels 1212) use it correctly.
- Secret Service already exists: Ports/recipes/keyringd (no Recipe yet). Session bus: Ports/apps/UnixGUI/launch session_bus().
- Secrets today: !AcctSetup keeps CloudFS secrets in Choices Network.Secrets (KernelLib h.drives), not the Keyring module.

- Libraries built in the worktree (CLib SDK, KernelLib, mbedTLS, Tools).
- Sources/Networking/URI: AcornURI module (c/module: SWIs, chain in RMA, Service_URI, handlers
  table Choices:URI.Handlers, *URIinfo/*URIdispatch/*URIHandlers) and its task (c/task, program
  in ResourceFS Resources.URI.URITask: MProcess unicast->broadcast, fallbacks table ->
  Alias$Open_URI_ -> Alias$URLOpen_, ReturnResult, &F91 files). BUILDS (gmake in URI); NOT RUN YET.

## In progress
- STOPPED 20/12 ~06:30 (battery). URI module never run: QEMU 44 booted (RQ_HOME=/projects/riscos-64/qemu-toa) then stopped untested. Private SWI URI_Task &4E3BF between module and task.

## Next
1. QEMU-test URI: rd put work/URI, RMLoad, *Desktop_AcornURI, *URIHandlers Set https riscos <cmd>, *URIdispatch.
   Add to Images/BCM2837 ROM module list once proven.
2. Configure !URISetup "Default apps".
3. QEMU: RQ_HOME=/projects/riscos-64/qemu-toa, base -> qemu-tkbd/base.qcow2 + its rd.key + kernel8.img; instance 44 only.
4. OnlineAccounts module (chunk 0x835C0 provisional; Service 0x81C60), move CloudFS c/signin + c/oauthmsg.
