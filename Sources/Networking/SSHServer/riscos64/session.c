/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* session.c: the RISC OS side of the SSH session task (Doc.Plans.SSH 2).
 *
 * The SSHServer module takes a connection and starts this program as
 *
 *     Resources:$.Resources.SSHServer.dropbear <socket handle> -i -w ...
 *
 * main attaches the Internet module's socket as descriptors 0 and 1
 * (OS_Descriptor 25, source &41200, as CLib's socket() does), puts
 * standard error out of the way, and runs dropbear's own main in inetd
 * mode with the rest of the arguments.  The rest of this file is what
 * the riscos64 patch to dropbear calls instead of the Unix calls it made:
 * log lines and authentication outcomes to the module (SSHServer_Event),
 * passwords to the Users module (Users_Authenticate), pseudo-terminals
 * from the kernel (OS_Descriptor 18), the controlling terminal as
 * TaskWindow makes it (OS_Process 9 and 10), and the person's shell
 * (Choices:TaskWindow's Shell, Doc.Plans.TaskWindow 3), with the RISC OS
 * * prompt as one of the choices. */

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "filenames.h"
#include "kernel.h"
#include "swis.h"

#include "riscos64.h"

#define SSHServer_Event     0x81E40          /* Doc.Plans.Allocations */
#define Users_Authenticate  0x81E00
#define INET_SOURCE         0x41200          /* the Internet module's descriptors */

#define EVENT_LOG       0
#define EVENT_FAILED    1
#define EVENT_SUCCEEDED 2

#define D_ATTACH     25L                     /* OS_Descriptor reasons */
#define D_PTY_CREATE 18L
#define P_SETSID      9L                     /* OS_Process reasons */
#define P_TCSETPGRP  10L

int main(int argc, char **argv)
{
  char *end = NULL;
  long  handle, fd = -1;
  int   null;

  if (argc < 3 || (handle = strtol(argv[1], &end, 10)) < 0 || end == argv[1] || *end != 0) {
    fprintf(stderr, "dropbear: started by the SSHServer module only "
                    "(*SSHServer Start), as <socket> -i ...\n");
    return 1;
  }
  if (_swix(OS_Descriptor, _INR(0, 3) | _OUT(0), D_ATTACH, (long)INET_SOURCE, handle, 0L,
            &fd) != NULL || fd < 0)
    return 1;
  if (fd != 0)
    (void)dup2((int)fd, 0);
  if (fd != 1)
    (void)dup2((int)fd, 1);
  if (fd > 1)
    (void)close((int)fd);
  /* dropbear writes nothing to standard error once its log goes to the
   * module; what a library might print must not reach the socket. */
  if ((null = open("/dev/null", O_WRONLY)) >= 0 && null != 2) {
    (void)dup2(null, 2);
    (void)close(null);
  }
  argv[1] = argv[0];
  return dropbear_main(argc - 1, argv + 1, NULL);
}

