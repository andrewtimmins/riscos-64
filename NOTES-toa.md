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

## State 22/12 (commits ed9dc7bb8 786d8ab2a 1c1b447b3 ece550f7f 054ef37dd 86e9442ec, not pushed)
- Allocations: OnlineAccounts &835C0 (errors &835C0-CE, Message &835C0), Service &81C60; AcornURI &4E380 noted.
- Sources/Networking/OnlineAccounts built (host test 39/39); CloudFS on it (host test 196); AcctSetup URI_Dispatch.
- Doc/Interface/OnlineAccounts; OSLib riscos64/swi/OnlineAccounts.swi -> oslib/onlineaccounts.h; Images/Common.mk
  COMMON_LATE: URI, OnlineAccounts before CloudFS (ROM not rebuilt: disc 2.5 GB).

## Proven in QEMU 44 (RMLoaded from FatFS::HardDisc.$.Scratch, mock = CloudFS test/mockcloud.py on host 8655)
- start + SMP-safe line; Providers; Autoconfig gmail; device-code sign-in (Microsoft) -> account 1 with id_token address;
  consent refusal (&835C3), Allow/Deny/Consent, Token refresh (mock renewals); browser + riscos64.oauth: flow:
  SignIn -NoWait -> curl authorize -> URIdispatch Location -> "AcornURI: dispatch" -> "OnlineAccounts: riscos64.oauth:/callback
  brought a code" -> account 2, mock pkce_ok 1; OIDC Discover of mock + sign-in + Remove (revoked 1).
- test/c/oaswis (CLib program, gmake oaswis): 13 SWI checks incl. Add password/GetPassword/Consent/SASL XOAUTH2, 0 failed.
- CloudFS: Cloud Mount -Secret oa;1 refused before consent, mounted after; Cat + Type Hello/txt; after /mock/expire
  a 401 now renews (GetToken bit 1, found here) and reads Two/txt; *Cloud SignIn -> OnlineAccounts account 3;
  v1;rt= secret imported -> "CloudFS: a OneDrive secret moved to OnlineAccounts (account 4)".

## QEMU recipe and traps
- Test account: SMB TestAccount oatest oapass -NoSMB (uid 1000). Keyring cannot save on FatFS home: machine RAM disc
  RAMDiscAdd OAHome -limit 16M -machine; Su oatest -c "CDir RAM::OAHome.$.oatest" (+ .Choices, .Choices.Keyring);
  SetEval UnixFS$/home "RAM::OAHome.$" (*Set via rd leaves a trailing space -> "keyring file is damaged");
  Su oatest -c "KeyringUnlock oapass".
- *Su -c keeps only 4 words of the command (Users c/module words(tail, w, 4)): longer commands go in an Obey file
  (scratchpad qt/as helper). Users bug, not fixed here.
- QEMU's Keyring is a rebuilt one with a DEBUG line (QEMU only; source reverted).

## Not done / waits
- Andy: client IDs (Microsoft Entra, Google + CASA, Dropbox, pCloud, Box); OK on scheme name riscos64.oauth.
- Consent box (GetToken refuses with &835C3 meanwhile); Message_OnlineAccounts (no task); Configure-only checks on
  Add/Consent; SRV autoconfig; Choices:OnlineAccounts.Clients read at start; Default apps page; GNOME bridge;
  !AcctSetup Online Accounts page still uses CloudFS_Client 7-9 (works, through OnlineAccounts); ROM build + board.
