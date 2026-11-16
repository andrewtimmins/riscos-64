---
name: modules-carry-own-resources
description: 27/09/2026: every module carries its own ResourceFS files (Messages etc) and registers them itself; no central Messages module, no ROM/standalone split
metadata:
  type: project
---

Every RiscOS-64 module carries its own files (Resources/UK/Messages and later templates, sprites) via Tools.resgen and Tools/mk/resources.mk, and registers them with ResourceFS itself: in init, on Service_ResourceFSStarting, deregister in final (RISCOS library resourcefiles.h). This is 32-bit RISC OS's standalone-module pattern, used for every build.

**Why:** Andy, 27/09/2026, rejected a central Messages module (Sources/Internat/Messages, which 32-bit ROM builds use): "scrap this internat module as its wrong", wanting each module to register its own files. Research showed 32-bit ROM builds do use a central Messages module; Andy approved the per-module design anyway.

**How to apply:** New modules put their files in Resources/UK and set RES_NAME/RES_FILES in their makefile; never add a central resource collector. Files are read through MessageTrans (to be built). See [[storage-linux-style-vfs]].
