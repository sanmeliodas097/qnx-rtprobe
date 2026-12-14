# Devpost draft — qnx-rtprobe (siap tempel, BELUM submit)

**Project name:** qnx-rtprobe — Real-Time Scheduling Latency Probe for QNX 8.0
**Category:** Developer Tooling & Host Tools
**Repo:** https://github.com/sanmeliodas097/qnx-rtprobe (MIT)

## Inspiration
QNX is chosen for hard real-time systems, but newcomers have no small,
self-contained way to *see* scheduling latency on a QNX target. rtprobe is a
single-file C probe that makes jitter visible in one run.

## What it does
- Spawns a SCHED_FIFO thread waking on a precise period (default 1 ms,
  absolute `clock_nanosleep`) and records wake-up jitter with QNX
  `ClockCycles()` (host fallback `clock_gettime`).
- A low-priority load thread competes for CPU so the measurement is meaningful.
- Prints a 20-bucket latency histogram (min/mean/p50/p99/max) plus a
  PASS/FAIL verdict against a configurable p99 jitter budget (default 500 µs).
- Optional CSV output; companion `rtprobe-report.py` (stdlib only) renders a
  text + HTML report on the host.

## How we built it
C11, QNX SDP 8.0 toolchain (`qcc -Vgcc_ntox86_64`, also builds for
`gcc_ntoaarch64le`), target QEMU x86_64. Ideal wake grid anchored at loop
start so jitter is not under-reported; jitter is wake time minus the
absolute deadline on the same `CLOCK_MONOTONIC` timebase as the sleep
(cyclictest-style), with the QNX clock period tightened to 100 µs.
Host build with gcc for CI/syntax checks only (200-sample smoke on
non-RT Linux: min 69.8 / mean 83.4 / p50 78.1 / p99 140.4 / max 219.0 µs
— indicative host numbers, not QNX).

## Measured on QNX 8.0 (QEMU TCG, no KVM)
Built with qcc, baked into a `mkqnximage` QEMU image, run at boot with
output on the serial console (14 Dec 2026). Representative run,
1 ms period, 2,000 samples, no load thread:
**min 54.7 / mean 390.5 / p50 346.7 / p99 1,502.4 / max 3,460.9 µs**
(7.0% of samples over a 500 µs budget → verdict FAIL vs that budget).
10 ms period runs: no-load p50 449.5–721.2 µs, p99 3.1–3.7 ms; with the
competing load thread p99 rose to 15.2–25.5 ms.
Honest caveat: these numbers are dominated by QEMU TCG emulation on a
shared, CPU-throttled host (no KVM), not by QNX scheduling itself — the
same probe on real hardware is expected to land far lower. What this
proves end-to-end: SDP 8.0 build → image → boot → SCHED_FIFO probe
measuring and reporting on target.

## Challenges
SDP install + QEMU TCG (no KVM) within a small VM; keeping the probe
dependency-free so it drops into any QNX image. Two measurement traps
found and fixed on target: the 1 ms default clock period quantizes
wake-ups, and comparing `ClockCycles()` against the deadline grid
inflates samples under TCG because calibrated cycles/sec drifts
against `CLOCK_MONOTONIC` — hence the same-timebase measurement.

## What's next
Multi-period sweep, SMP core-pinning comparison, JSON output for CI gating.
