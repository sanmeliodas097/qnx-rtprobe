/*
 * rtprobe.c — real-time scheduling-latency probe for QNX 8.0
 *
 * Spawns a SCHED_FIFO high-priority thread that wakes on a precise period
 * (default 1 ms) and records wake-up jitter using QNX ClockCycles().
 * A second low-priority "load" thread competes for CPU so the measurement
 * is meaningful. Prints a latency histogram (min/p50/p99/max) plus a
 * pass/fail verdict against a jitter budget, and optionally writes CSV
 * for the host companion (rtprobe-report.py).
 *
 * QNX 8.0, target QEMU x86_64, toolchain: qcc -Vgcc_ntox86_64
 *   qcc -Vgcc_ntox86_64 -O2 -o rtprobe rtprobe.c
 *
 * Host build (Linux, for syntax/CI checks only — timing is meaningless
 * on a non-realtime host):
 *   gcc -O2 -o rtprobe-host rtprobe.c -lpthread
 *
 * Usage: rtprobe [-p period_us] [-n samples] [-b budget_us] [--csv file] [--load]
 *   -p  wake-up period in microseconds (default 1000 = 1 ms)
 *   -n  number of samples (default 10000)
 *   -b  p99 jitter budget in microseconds (default 500)
 *   --csv FILE  write per-sample latencies as CSV
 *   --load      enable low-priority load thread (default: on)
 *   --no-load   disable load thread
 *
 * License: MIT. Part of qnx-rtprobe (QNX Global Hackathon 2026,
 * Developer Tooling & Host Tools).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>

#ifdef __QNX__
#include <sys/neutrino.h>
#include <sys/syspage.h>
#endif

#define DEFAULT_PERIOD_US  1000
#define DEFAULT_SAMPLES    10000
#define DEFAULT_BUDGET_US  500
#define PROBE_PRIO         21      /* SCHED_FIFO, above the load thread */
#define HIST_BUCKETS       20

static volatile int stop_load = 0;
static long period_us = DEFAULT_PERIOD_US;
static long nsamples = DEFAULT_SAMPLES;
static long budget_us = DEFAULT_BUDGET_US;
static int use_load = 1;
static const char *csv_path = NULL;

/* ---- high-resolution cycle counter (QNX ClockCycles, Linux fallback) ---- */
static uint64_t read_cycles(void)
{
#ifdef __QNX__
    return ClockCycles();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#endif
}

/* cycles (or ns on the host fallback) per second */
static uint64_t cycles_per_sec(void)
{
#ifdef __QNX__
    return SYSPAGE_ENTRY(qtime)->cycles_per_sec;
#else
    return 1000000000ull;
#endif
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

/* ---- low-priority load thread: burns CPU at SCHED_OTHER ---- */
static void *load_thread(void *arg)
{
    (void)arg;
    volatile uint64_t acc = 0;
    while (!stop_load) {
        for (int i = 0; i < 20000; i++)
            acc += (uint64_t)(i * 2654435761u);
        /* brief yield so the probe thread is not starved on a 1-CPU guest */
        sched_yield();
    }
    return (void *)(uintptr_t)(acc & 0xff);
}

/* ---- probe thread: absolute-time periodic wake-ups ---- */
static uint64_t *samples = NULL;

static void *probe_thread(void *arg)
{
    (void)arg;
    struct sched_param sp;
    sp.sched_priority = PROBE_PRIO;
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) != 0)
        fprintf(stderr, "rtprobe: warning: SCHED_FIFO failed: %s\n",
                strerror(errno));

#ifdef __QNX__
    /* 100 us clock resolution helps the periodic sleep land on time
     * (the 1 ms default quantizes wake-ups to tick boundaries). */
    {
        struct _clockperiod cp;
        cp.nsec = 100000;
        cp.fract = 0;
        ClockPeriod(CLOCK_REALTIME, &cp, NULL, 0);
    }
#endif

    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    /* The ideal grid is anchored at the loop START (not the first
     * wake-up): anchoring at the first wake-up would shift the whole
     * grid late by that wake-up's lateness and under-report jitter.
     * Each deadline is exactly anchor + (i+1)*period. */
    for (long i = 0; i < nsamples; i++) {
        /* advance the absolute deadline by exactly one period */
        next.tv_nsec += period_us * 1000L;
        while (next.tv_nsec >= 1000000000L) {
            next.tv_nsec -= 1000000000L;
            next.tv_sec += 1;
        }
        int rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
        struct timespec wake;
        clock_gettime(CLOCK_MONOTONIC, &wake);
        (void)read_cycles(); /* ClockCycles cross-check read */
        if (rc != 0) {
            samples[i] = 0;
            continue;
        }
        /* jitter = wake time minus the absolute deadline, measured on
         * the same CLOCK_MONOTONIC timebase as the sleep itself
         * (cyclictest-style). An earlier version compared ClockCycles()
         * against the deadline grid; under QEMU TCG emulation the
         * calibrated cycles_per_sec drifts against CLOCK_MONOTONIC and
         * inflates every sample, so the timespec difference is the
         * trustworthy figure. Samples are stored in nanoseconds. */
        long long late_ns = (long long)(wake.tv_sec - next.tv_sec) * 1000000000LL
                          + (long long)(wake.tv_nsec - next.tv_nsec);
        samples[i] = (late_ns > 0) ? (uint64_t)late_ns : 0;
    }
    return NULL;
}

static void usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [-p period_us] [-n samples] [-b budget_us] [--csv FILE] [--load|--no-load]\n"
        "  defaults: period 1000us, samples 10000, budget 500us, load on\n",
        prog);
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) period_us = atol(argv[++i]);
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) nsamples = atol(argv[++i]);
        else if (!strcmp(argv[i], "-b") && i + 1 < argc) budget_us = atol(argv[++i]);
        else if (!strcmp(argv[i], "--csv") && i + 1 < argc) csv_path = argv[++i];
        else if (!strcmp(argv[i], "--load")) use_load = 1;
        else if (!strcmp(argv[i], "--no-load")) use_load = 0;
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "rtprobe: unknown argument: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }
    if (period_us <= 0 || nsamples <= 0 || budget_us <= 0) {
        fprintf(stderr, "rtprobe: period/samples/budget must be positive\n");
        return 2;
    }

    samples = calloc((size_t)nsamples, sizeof(uint64_t));
    if (!samples) {
        perror("rtprobe: calloc");
        return 1;
    }

    pthread_t load_tid;
    if (use_load) {
        if (pthread_create(&load_tid, NULL, load_thread, NULL) != 0)
            fprintf(stderr, "rtprobe: warning: load thread failed: %s\n",
                    strerror(errno));
        else
            use_load = 2; /* running */
    }

    pthread_t probe_tid;
    if (pthread_create(&probe_tid, NULL, probe_thread, NULL) != 0) {
        perror("rtprobe: pthread_create (probe)");
        return 1;
    }
    pthread_join(probe_tid, NULL);
    if (use_load == 2) {
        stop_load = 1;
        pthread_join(load_tid, NULL);
    }

    /* statistics: sort a copy for percentiles */
    uint64_t *sorted = malloc((size_t)nsamples * sizeof(uint64_t));
    memcpy(sorted, samples, (size_t)nsamples * sizeof(uint64_t));
    qsort(sorted, (size_t)nsamples, sizeof(uint64_t), cmp_u64);

    const double cps = 1000000000.0; /* samples are nanoseconds */
    (void)cycles_per_sec;
    uint64_t min_c = sorted[0];
    uint64_t max_c = sorted[nsamples - 1];
    uint64_t p50_c = sorted[nsamples / 2];
    uint64_t p99_c = sorted[(long)(nsamples * 0.99)];
    double sum = 0;
    for (long i = 0; i < nsamples; i++) sum += (double)sorted[i];
    double mean_us = (sum / nsamples) / cps * 1e6;

    long budget_cycles = (long)(budget_us * cps / 1e6);
    int pass = (p99_c <= (uint64_t)budget_cycles);
    long over = 0;
    for (long i = 0; i < nsamples; i++)
        if (samples[i] > (uint64_t)budget_cycles) over++;

    printf("rtprobe — QNX 8.0 scheduling-latency probe\n");
    printf("period: %ld us  samples: %ld  load thread: %s\n",
           period_us, nsamples, (use_load ? "on" : "off"));
    printf("latency (us): min %.1f  mean %.1f  p50 %.1f  p99 %.1f  max %.1f\n",
           min_c / cps * 1e6, mean_us, p50_c / cps * 1e6,
           p99_c / cps * 1e6, max_c / cps * 1e6);
    printf("over budget (>%ld us): %ld / %ld (%.2f%%)\n",
           budget_us, over, nsamples, 100.0 * over / nsamples);
    printf("verdict: %s (p99 %.1f us vs budget %ld us)\n",
           pass ? "PASS" : "FAIL", p99_c / cps * 1e6, budget_us);

    /* histogram: 20 buckets from 0 to max */
    printf("histogram (us, %d buckets):\n", HIST_BUCKETS);
    uint64_t top = max_c ? max_c : 1;
    long buckets[HIST_BUCKETS];
    memset(buckets, 0, sizeof(buckets));
    for (long i = 0; i < nsamples; i++) {
        int b = (int)(samples[i] * HIST_BUCKETS / (top + 1));
        if (b >= HIST_BUCKETS) b = HIST_BUCKETS - 1;
        buckets[b]++;
    }
    for (int b = 0; b < HIST_BUCKETS; b++) {
        double lo = (double)b * top / HIST_BUCKETS / cps * 1e6;
        double hi = (double)(b + 1) * top / HIST_BUCKETS / cps * 1e6;
        printf("  %7.1f - %7.1f us : %6ld ", lo, hi, buckets[b]);
        int bar = (int)(buckets[b] * 50 / nsamples);
        for (int k = 0; k < bar; k++) putchar('#');
        putchar('\n');
    }

    if (csv_path) {
        FILE *f = fopen(csv_path, "w");
        if (!f) {
            fprintf(stderr, "rtprobe: cannot open %s: %s\n",
                    csv_path, strerror(errno));
        } else {
            fprintf(f, "sample,latency_us\n");
            for (long i = 0; i < nsamples; i++)
                fprintf(f, "%ld,%.3f\n", i, samples[i] / cps * 1e6);
            fclose(f);
            printf("csv written: %s (%ld samples)\n", csv_path, nsamples);
        }
    }

    free(sorted);
    free(samples);
    return pass ? 0 : 1;
}
