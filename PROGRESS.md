# qnx-rtprobe — Progress Log

Repo target: public GitHub `sanmeliodas097/qnx-rtprobe` (MIT), kategori Devpost:
Developer Tooling & Host Tools. Deadline 16 Des 2026 02:00 WIB, target submit
15 Des 12:00 WIB. Detail/gate/kill criteria: `~/workspace/bugbounty/drakenkun81-batch-6/qnx/REPORT.md`.

## 11 Des 2026 00:16–00:35 WIB (H0–1)

### Gate 1 — myQNX account + license: MENUNGGU PARENT (browser)
- Belum ada akun myQNX. Langkah browser dipegang agen utama.

### Gate 2 — SDP download: BLOCKED, butuh login myQNX
- QSC group page reachable: `https://www.qnx.com/download/group.html?programid=29178` (HTTP 200).
- Direct link ada: `/download/download/79441/qnx-setup-2.0.4-202501021438-linux.run`
- **Percobaan download langsung (curl, tanpa login): GAGAL.** Hanya 28.680 byte
  diterima — isinya halaman HTML (login wall), bukan installer ~100 MB.
  File palsu sudah dihapus. Kesimpulan: download QSC HANYA diizinkan setelah
  lisensi di-deploy ke akun myQNX (sesuai tutorial LeDenti + qnx.com).
- **Yang dibutuhkan dari parent:** akun myQNX + lisensi free di-accept + deploy,
  lalu file installer `qnx-setup-2.0.4-*-linux.run` (±100 MB) yang di-download
  via browser. Catatan: install SDP 8.0 (±6,4 GB) via QSC CLI nanti butuh
  sign-in myQNX di dalam QSC — parent yang atur jalur amannya.
- Data kecepatan sandbox: Ubuntu archive 53,7 MB dalam 47 dtk ≈ **1.140 kB/s**.
  Bila qnx.com secepat itu, SDP ±3,5 GB ≈ 50 menit — di dalam batas kill 8 jam.
  (Belum terverifikasi untuk qnx.com; ukur ulang saat download SDP jalan.)

### Gate 3a — QEMU: DONE ✅ (lebih cepat dari perkiraan)
- `apt-get update` BERHASIL kali ini (dulu lists kosong): 53,7 MB / 47 dtk, exit 0,
  75 entri di /var/lib/apt/lists.
- `apt-get install -y qemu-system-x86` → **exit 0**. QEMU 8.2.2 terpasang:
  `/usr/bin/qemu-system-x86_64`, mesin `pc`/`q35` tersedia.
- Konfirmasi: `/dev/kvm` TIDAK ada, CPU tanpa vmx/svm → **TCG saja**.

### Gate 3b — guest boot + hello-world via qcc: PENDING (butuh SDP)
- `mkqnximage` + `qcc` baru ada setelah SDP terpasang. Target: image minimal
  console ±170 MB, VM 512 MB, serial console. Deadline checkpoint jam ~16:00 WIB
  11 Des; bila guest tidak boot → pivot fallback host-tool (Python CLI
  validasi/generate buildfile + inspeksi IFS).

### Peringatan RAM
- RAM available saat ini hanya **±402 MB** (REPORT.md mencatat 1,25 GB).
  Guest 512 MB akan sangat ketat; host harus dijaga ringan saat guest jalan.
  Swap 1 GB (324 MB terpakai).

### Prep yang sudah selesai sambil menunggu myQNX
- `rtprobe.c` (~300 baris): thread SCHED_FIFO 1 ms via clock_nanosleep absolut,
  jitter diukur dengan QNX `ClockCycles()` (fallback `clock_gettime` di host),
  load thread low-priority, histogram 20 bucket, CSV out, verdict p99 vs budget.
  Perbaikan penting: grid ideal di-anchor di START loop (bukan wake-up pertama)
  agar jitter tidak under-report.
- `rtprobe-report.py`: parse CSV → laporan teks + HTML (tanpa dependensi).
- Host check: `gcc -O2 -Wall -Wextra` bersih; smoke run 200 sampel OK
  (host Linux, indikatif saja: min 57,3µs / mean 65,2µs / p50 63,5µs /
  p99 110,3µs / max 116,4µs, verdict PASS vs budget 500µs).
  SCHED_FIFO gagal di host tanpa privilege (warning, lanjut normal — di QNX
  sebagai root akan berhasil).
- `qemu-system-x86_64 --version` OK; mesin pc tersedia.

## Berikutnya
1. Parent: myQNX account + license deploy + file `.run` → VM.
2. Saya: jalankan installer QSC → install SDP 8.0 via QSC CLI → ukur kecepatan
   download 10 menit pertama, proyeksi total (KILL bila >8 jam / gagal 3x).
3. `mkqnximage` → boot QEMU TCG → hello-world via `qcc` (Gate 3b, ≤16:00 WIB).

## 13 Des 2026 14:42 WIB — installer QSC terdownload, install BLOCKED (execution-risk)
- Installer QNX Software Center 2.0.4 Linux (±99,9 MB) sudah terdownload via
  browser ke `~/workspace/browser_downloads/sess-1273516829/` (file
  `...-qnx-setup-2.0.4-202501021438-linux.run`).
- Saat disiapkan untuk install, tooling menandai file ini **gagal
  execution-risk check**: menjalankan/menginstall isinya bisa mengeksekusi
  kode, dan tidak boleh dilanjutkan tanpa persetujuan eksplisit user.
- Akibatnya: QSC belum terinstall, sign-in myQNX / aktivasi lisensi /
  install SDP 8.0 / build qcc / boot QEMU semuanya belum bisa jalan.
- Bahan lain siap: `rtprobe.c`, `rtprobe-report.py`, `DEVPOST-DRAFT.md`.
- **Keputusan yang dibutuhkan user:** izinkan menjalankan installer QSC
  resmi dari qnx.com ini (mode unattended, install ke ~/qnx), atau tidak.
  Bila diizinkan, langkah berikutnya: install QSC → sign-in/aktivasi
  (password myQNX via jalur aman parent, serial tidak ditampilkan) →
  install SDP 8.0 → build rtprobe dengan qcc → boot QEMU → angka jitter
  QNX masuk DEVPOST-DRAFT → submit sebelum 16 Des 02:00 WIB.

## 13 Des 2026 14:45 WIB — izin user "lakukan saja", QSC TERINSTALL, SDP BLOCKED otorisasi myQNX
- User memberi izin eksplisit menjalankan installer di VM (bukan PC user).
- QNX Software Center 2.0.4 terinstall unattended ke `~/qnx/qnxsoftwarecenter`
  (start.sh -y -t ~/qnx -d). CLI: `qnxsoftwarecenter_clt`, `-testConnections` Pass.
- `-addLicenseKey <serial>`: DITOLAK "Invalid License Key" — serial lisensi
  ter-deploy ke akun myQNX bukan key aktivasi lokal; sync lisensi
  (`-syncLicenseKeys`) butuh kredensial myQNX.
- `-mirrorBaseline com.qnx.sdp/8.0`: GAGAL "Request requires authorization"
  dari https://www.qnx.com/swcenter — metadata paket SDP hanya untuk akun
  terautentikasi. `-installBaseline` tanpa mirror: local repository kosong.
- **Blocker persis:** QSC CLI butuh `-myqnx.user` + `-myqnx.password`.
  Password myQNX ada di Secure Vault (login qnx.com tersimpan 12 Des) —
  parent/user yang atur jalur aman memasukkannya; jangan tebak, jangan
  tampilkan. Setelah otorisasi: mirrorBaseline → installBaseline
  com.qnx.sdp/8.0 ke ~/qnx800 (±6,4 GB) → qcc build rtprobe → mkqnximage
  → boot QEMU TCG → angka jitter masuk DEVPOST-DRAFT.
- QEMU: hilang (VM replacement), apt-get update+install qemu-system-x86
  dijalankan ulang 13 Des sore (lambat).

## 14 Des 2026 08:33–09:07 WIB — SDP terinstall, build qcc OK, boot QEMU OK, jitter asli terukur
- SDP 8.0 terinstall di ~/qnx800 (lisensi Activated, file lisensi disalin ke
  ~/.qnx/license/licenses; qcc bekerja). Password myQNX tidak diperlukan lagi.
- Build: `qcc -Vgcc_ntox86_64 -O2 -Wall -static` OK (rtprobe-x86_64 1.16 MB),
  `qcc -Vgcc_ntoaarch64le` OK (rtprobe-aarch64le). Host gcc smoke 200 sampel:
  min 69.8/mean 83.4/p50 78.1/p99 140.4/max 219.0 us (indikatif Linux non-RT).
- QEMU 8.2.2 diinstall via apt (lists lambat ~9,5 mnt). Image mkqnximage
  --type=qemu --arch=x86_64 --ram=512M di qnx-image/; rtprobe masuk IFS via
  local/snippets/ifs_files.custom (bin/rtprobe -> /proc/boot/bin/rtprobe),
  dijalankan saat boot via post_start.custom ke serial (devc-ser8250 /dev/ser1).
- Boot yang bekerja: qemu-system-x86_64 -cpu max -m 512 -kernel output/ifs.bin
  -drive disk-qemu.vmdk,if=ide + virtio-net user + virtio-rng, -serial file:.
  Boot dari disk IDE saja macet di "QNX Boot Loader: qnx_sdp.ifs ..." (>3 mnt);
  -kernel ifs.bin adalah jalur resmi runimage mkqnximage.
- Perbaikan pengukuran (rtprobe.c): ClockPeriod 1ms -> 100us; jitter kini
  wake-minus-deadline pada timebase CLOCK_MONOTONIC yang sama (gaya cyclictest).
  Versi lama membandingkan ClockCycles() vs grid deadline: di bawah TCG
  cycles_per_sec terkalibrasi drift vs CLOCK_MONOTONIC, semua sampel
  terinflasi (p99 216 ms pada run 10k pertama — artefak, bukan jitter asli).
- Angka QNX asli (QEMU TCG tanpa KVM, host CPU-throttled; dominasi emulasi,
  BUKAN batas QNX di hardware):
  - 1ms n=2000 no-load: min 54.7 mean 390.5 p50 346.7 p99 1502.4 max 3460.9 us,
    over-budget 500us 7.0%, verdict FAIL.
  - 10ms n=1000 no-load: p50 449.5 p99 3060.2 max 29739 us.
  - 10ms n=500 load: p50 697.6 p99 15184.2 max 35151.2 us.
  Log serial: qemu-serial-2026-12-14.log.
- DEVPOST-DRAFT.md diperbarui dengan angka di atas + caveat TCG.
- Repo lokal git TIDAK ada di folder ini (bukan git repo) -> tidak ada
  commit/push; push ke sanmeliodas097/qnx-rtprobe perlu clone/init terpisah.
- BELUM submit Devpost (langkah terpisah, target 15 Des 12:00 WIB).
