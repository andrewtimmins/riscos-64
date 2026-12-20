# toa: URI handler + OnlineAccounts (20/12/2026)

## Done
- Worktree /projects/riscos-64/RiscOS-64-toa, branch toa from main f79d4ec1b.
- Doc/Plans/OnlineAccounts written and committed (design; some parts outline).
- Survey: no URI module in tree; 32-bit AcornURI 0.27 read (RiscOS Sources/Networking/URI);
  RO10 notes read for comparison (handles checked, buffer terminator bug).
  Callers (VMs c/vms 2098, CrashRep App c/main 1202, Pinboard c/panels 1212) use it correctly.
- Secret Service already exists: Ports/recipes/keyringd (no Recipe yet). Session bus: Ports/apps/UnixGUI/launch session_bus().
- Secrets today: !AcctSetup keeps CloudFS secrets in Choices Network.Secrets (KernelLib h.drives), not the Keyring module.

## In progress
- Building CLib SDK, KernelLib, mbedTLS, Tools in the worktree (background).

## Next
1. Sources/Networking/URI module (cmhg chunk 0x4E380, title AcornURI), task program in ResourceFS (WiFi pattern, h.desktopoffer).
2. Configure !URISetup "Default apps".
3. QEMU: RQ_HOME=/projects/riscos-64/qemu-toa, base -> qemu-tkbd/base.qcow2 + its rd.key + kernel8.img; instance 44 only.
4. OnlineAccounts module (chunk 0x835C0 provisional; Service 0x81C60), move CloudFS c/signin + c/oauthmsg.
