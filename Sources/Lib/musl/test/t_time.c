/* time: the clocks, sleeping, the calendar, CPU time, an interval timer
 * and its signal, and a handler for a signal raised. */
#include "common.h"
#include <signal.h>
#include <time.h>
#include <sys/time.h>

static volatile sig_atomic_t alarms, usr1;
static void on_alarm(int s) { (void)s; alarms++; }
static void on_usr1(int s) { (void)s; usr1++; }

static long ms_between(struct timespec a, struct timespec b)
{
	return (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
}

int main(int argc, char **argv)
{
	struct timespec a, b, res;
	struct tm tm;
	char text[64];
	time_t t = 1700000000;
	long ms;

	test_start(argc, argv);
	CHECK(clock_gettime(CLOCK_MONOTONIC, &a) == 0);
	CHECK(clock_getres(CLOCK_MONOTONIC, &res) == 0 && res.tv_sec == 0 && res.tv_nsec > 0);
	CHECK(nanosleep(&(struct timespec){ 0, 100000000 }, NULL) == 0);
	CHECK(clock_gettime(CLOCK_MONOTONIC, &b) == 0);
	ms = ms_between(a, b);
	printf("nanosleep 100 ms: %s\n", ms >= 100 && ms < 130 ? "100 to 130 ms" : "out of range");
	if (!(ms >= 100 && ms < 130)) printf("  took %ld ms\n", ms);
	CHECK(clock_gettime(CLOCK_REALTIME, &a) == 0 && a.tv_sec >= 0);
	CHECK(time(NULL) >= 0);
	CHECK(gmtime_r(&t, &tm) != NULL);
	strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S %A %j", &tm);
	printf("gmtime %s\n", text);
	t = timegm(&tm);
	printf("timegm %lld\n", (long long)t);
	CHECK(localtime_r(&t, &tm) != NULL);
	printf("localtime hour %d (TZ unset is UTC)\n", tm.tm_hour);
	{
		volatile double x = 0;
		clock_t c0 = clock();
		for (long i = 0; i < 20000000; i++) x += 1e-9;
		CHECK(x > 0.01);
		printf("clock advanced: %s\n", clock() > c0 ? "yes" : "no");
	}
	signal(SIGUSR1, on_usr1);
	raise(SIGUSR1);
	printf("SIGUSR1 handled %d time\n", usr1);
	signal(SIGALRM, on_alarm);
	{
		struct itimerval it = { { 0, 20000 }, { 0, 20000 } };
		sigset_t none;
		sigemptyset(&none);
		CHECK(setitimer(ITIMER_REAL, &it, NULL) == 0);
		while (alarms < 3) sigsuspend(&none);
		it = (struct itimerval){ { 0, 0 }, { 0, 0 } };
		CHECK(setitimer(ITIMER_REAL, &it, NULL) == 0);
		printf("SIGALRM at least %d times\n", alarms >= 3 ? 3 : (int)alarms);
	}
	return test_end("t_time");
}
