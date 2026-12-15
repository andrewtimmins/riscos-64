/* Copyright 2026 RISC OS Developments Ltd. Licensed under the Apache License, Version 2.0.
 * A Windows ARM64 test program for WindowsSubsystem (Doc.Plans.WindowsSubsystem). */
#include <stdio.h>
#include <windows.h>
int main(int argc, char **argv)
{
  SYSTEM_INFO si;
  GetNativeSystemInfo(&si);
  printf("Hello from Windows ARM64 on RiscOS-64 (arch %u, %lu CPUs, page %lu)\n",
         si.wProcessorArchitecture, si.dwNumberOfProcessors, si.dwPageSize);
  for (int i = 1; i < argc; i++) printf("arg %d: %s\n", i, argv[i]);
  return 0;
}
