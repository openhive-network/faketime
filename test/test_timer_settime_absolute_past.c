/*
 * Test for timer_settime() ABSOLUTE time mode with past time values.
 *
 * This test verifies the fix for a bug where timer_settime() with TIMER_ABSTIME
 * and a time value less than current time would incorrectly recalculate to a
 * far future time when libfaketime speedup was enabled, causing the timer to
 * hang instead of firing immediately.
 *
 * According to POSIX, when timer_settime() is called with TIMER_ABSTIME and
 * a time value less than or equal to the current time, the timer should expire
 * immediately.
 *
 * Bug report: The original issue was discovered when using boost::asio::deadline_timer
 * with libfaketime speedup, causing hangs.
 *
 * Fix by: Bartek Wrona <wrona@syncad.com>
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

#define TEST_TIMEOUT_SEC 5  /* Max time to wait for timer - should be instant */

static volatile int timer_fired = 0;

static void timer_handler(int sig, siginfo_t *si, void *uc)
{
    (void)sig;
    (void)si;
    (void)uc;
    timer_fired = 1;
}

int main(int argc, char *argv[])
{
    struct sigevent sev;
    struct itimerspec its;
    struct timespec cur_time, past_time;
    timer_t timerid;
    struct sigaction sa;
    sigset_t mask;
    int verbose = (argc > 1 && strcmp(argv[1], "-v") == 0);

    /* Set up signal handler for timer */
    sa.sa_flags = SA_SIGINFO;
    sa.sa_sigaction = timer_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGUSR1, &sa, NULL) == -1)
    {
        perror("sigaction");
        return 1;
    }

    /* Block the signal temporarily */
    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);
    if (sigprocmask(SIG_SETMASK, &mask, NULL) == -1)
    {
        perror("sigprocmask");
        return 1;
    }

    /* Create timer */
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = SIGUSR1;
    sev.sigev_value.sival_ptr = &timerid;
    if (timer_create(CLOCK_REALTIME, &sev, &timerid) == -1)
    {
        perror("timer_create");
        return 1;
    }

    /* Get current time */
    if (clock_gettime(CLOCK_REALTIME, &cur_time) == -1)
    {
        perror("clock_gettime");
        return 1;
    }

    if (verbose)
    {
        printf("Current time: tv_sec=%ld, tv_nsec=%ld\n",
               (long)cur_time.tv_sec, cur_time.tv_nsec);
    }

    /*
     * Set timer to fire at a time in the PAST (1 nanosecond after epoch).
     * This is the exact scenario that triggered the original bug.
     * With TIMER_ABSTIME, this should cause immediate expiration.
     */
    past_time.tv_sec = 0;
    past_time.tv_nsec = 1;

    its.it_value = past_time;
    its.it_interval.tv_sec = 0;
    its.it_interval.tv_nsec = 0;

    if (verbose)
    {
        printf("Setting timer with TIMER_ABSTIME to past time: tv_sec=%ld, tv_nsec=%ld\n",
               (long)its.it_value.tv_sec, its.it_value.tv_nsec);
    }

    if (timer_settime(timerid, TIMER_ABSTIME, &its, NULL) == -1)
    {
        perror("timer_settime");
        return 1;
    }

    /* Unblock signal to allow timer to fire */
    if (sigprocmask(SIG_UNBLOCK, &mask, NULL) == -1)
    {
        perror("sigprocmask unblock");
        return 1;
    }

    /*
     * Wait for timer to fire. Since we set an absolute time in the past,
     * it should fire immediately. If it doesn't fire within TEST_TIMEOUT_SEC,
     * the bug is present (timer was recalculated to far future).
     */
    int waited = 0;
    while (!timer_fired && waited < TEST_TIMEOUT_SEC)
    {
        usleep(100000);  /* 100ms */
        waited++;
        if (waited % 10 == 0 && verbose)
        {
            printf("Waiting... %d seconds\n", waited / 10);
        }
    }

    timer_delete(timerid);

    if (timer_fired)
    {
        if (verbose)
        {
            printf("SUCCESS: Timer fired as expected (past absolute time triggered immediate expiration)\n");
        }
        return 0;
    }
    else
    {
        fprintf(stderr, "FAILURE: Timer did not fire within %d seconds!\n", TEST_TIMEOUT_SEC);
        fprintf(stderr, "This indicates the timer_settime ABSOLUTE past-time bug is present.\n");
        return 1;
    }
}
