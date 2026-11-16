/* pgprobe: what a test run by posixrun sees of its process group. */
#include <stdio.h>
#include <unistd.h>
int main(void)
{
	printf("pid %d ppid %d pgrp %d sid %d\n", (int)getpid(), (int)getppid(), (int)getpgrp(), (int)getsid(0));
	return 0;
}
