# qnx-rtprobe

Real-time scheduling latency probe for QNX 8.0. A single-file C tool
(`rtprobe.c`) that measures wake-up jitter of a `SCHED_FIFO` thread waking
on a precise period (default 1 ms, absolute `clock_nanosleep`), with an
optional low-priority load thread competing for CPU. It prints a 20-bucket
latency histogram (min/mean/p50/p99/max) plus a PASS/FAIL verdict against a
configurable p99 jitter budget (default 500 µs), and can emit CSV.
`rtprobe-report.py` (Python stdlib only) renders a text + HTML report from
that CSV on the host.

## Measured on QNX 8.0 (QEMU TCG, no KVM)

Built with `qcc`, baked into a `mkqnximage` QEMU image, run at boot with
output on the serial console (14 Dec 2026; see
`qemu-serial-2026-12-14.log`). Representative run, 1 ms period, 2,000
samples, no load thread:

**min 54.7 / mean 390.5 / p50 346.7 / p99 1,502.4 / max 3,460.9 µs**
(7.0% of samples over a 500 µs budget → verdict FAIL vs that budget).

10 ms period runs: no-load p50 449.5–721.2 µs, p99 3.1–3.7 ms; with the
competing load thread p99 rose to 15.2–25.5 ms.

> **Caveat:** these numbers are dominated by QEMU TCG emulation on a
> shared, CPU-throttled host (no KVM), not by QNX scheduling itself. On
> real hardware the same probe is expected to land far lower. The run
> proves the end-to-end path: SDP 8.0 build → image → boot → SCHED_FIFO
> probe measuring and reporting on target.

## Build & run

Requires QNX SDP 8.0 (QNX Software Center) for the target build; a host
`gcc` build works for syntax checks only.

```sh
# Target build (x86_64; use gcc_ntoaarch64le for aarch64le)
source ~/qnx800/qnxsdp-env.sh
qcc -Vgcc_ntox86_64 -O2 -Wall -Wextra -o rtprobe rtprobe.c

# Host smoke build
gcc -O2 -Wall -Wextra -o rtprobe rtprobe.c
./rtprobe [-p period_us] [-n samples] [-b budget_us] [--csv FILE] [--load|--no-load]
python3 rtprobe-report.py <csv>   # text + HTML report
```

To run on target under QEMU: build a minimal image with `mkqnximage`,
include the `rtprobe` binary (e.g. run it at boot via `post_start.custom`
with output to the serial console), then boot the image with
`qemu-system-x86_64` (ide disk + virtio-net user + virtio-rng,
`-serial file:...` to capture output). Measurement notes: the QNX clock
period is tightened to 100 µs, and jitter is wake time minus the absolute
deadline on the same `CLOCK_MONOTONIC` timebase as the sleep
(cyclictest-style), with the ideal wake grid anchored at loop start so
jitter is not under-reported.

## Files

- `rtprobe.c` — the probe (C11, no dependencies)
- `rtprobe-report.py` — CSV → text/HTML report
- `qemu-serial-2026-12-14.log` — serial console log of the QNX 8.0 run
- `DEVPOST-DRAFT.md` — hackathon submission draft with full results
- `PROGRESS.md` — build/boot progress log

MIT License.
