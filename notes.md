# Kernel Bring-Up Notes — Raspberry Pi 4 (`6.18.70-v8-ABISHEK_IOMICO+`)

## 1. Source tree (Checkpoint 1)
I used the **vendor/downstream Raspberry Pi Linux tree** (`rpi-6.18.y` / `6.18.70-v8-ABISHEK_IOMICO+`) rather than mainline. On RPi 4 (`bcm2711`), vendor branches carry the board-specific clock, mailbox, firmware, pinctrl, and peripheral support that makes booting and debugging predictable. The official Raspberry Pi kernel building docs were the main reference for layout and flags.

## 2. Config & marker (Checkpoints 2 & 3)
- **Defconfig:** `arch/arm64/configs/bcm2711_defconfig` (`make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- bcm2711_defconfig` generates `.config`).
- **Verifying config before building:** Check `.config` with `grep` for the options I care about (`CONFIG_LOCALVERSION`, UART/MMC drivers) so a `menuconfig` or `defconfig` regeneration didn't silently drop them.
- **Personal marker:** `CONFIG_LOCALVERSION` *replaces* rather than appends, so I kept `-v8` and set `-v8-ABISHEK_IOMICO+`. On the booted Pi, `uname -r` / `uname -a` confirmed `6.18.70-v8-ABISHEK_IOMICO+`.

## 3. Cross-compile (Checkpoint 4)
- **Make variables:** `ARCH=arm64` and `CROSS_COMPILE=aarch64-linux-gnu-` (built on `MrRyzen`, x86_64 Ubuntu 22.04, with `aarch64-linux-gnu-gcc 11.4.0`).
- **Three deliverables:**
  1. Kernel image: `arch/arm64/boot/Image` (SHA-256: `9482413bbc0fdcf7b12c9a6c55826e7158e14951ffe87943d25485c4062b5145`)
  2. Device tree blobs: `arch/arm64/boot/dts/broadcom/bcm2711-rpi-4-b.dtb` (and overlays)
  3. Kernel modules: staged via `make ... INSTALL_MOD_PATH=<dir> modules_install` and archived as `rpi4-modules-6.18.70-v8-ABISHEK_IOMICO+.tar.gz`
- **Verify without booting:** `file arch/arm64/boot/Image` (or `readelf`/`aarch64-linux-gnu-objdump` on built objects) to confirm arm64 rather than x86.

## 4. Deploying to the SD card (Checkpoint 5)
- **MBR `sda1` (FAT32, boot):** GPU firmware files (`start4.elf`, `fixup4.dat`, `config.txt`, `overlays/`), U-Boot, `Image`, and `bcm2711-rpi-4-b.dtb`. FAT is required because the VideoCore GPU ROM/firmware reads FAT before the ARM cores even run Linux.
- **MBR `sda2` (ext4, rootfs):** `sdv-image-minimal-qemuarm64.rootfs.ext4` with `rpi4-modules-6.18.70-v8-ABISHEK_IOMICO+.tar.gz` extracted into `/lib/modules/6.18.70-v8-ABISHEK_IOMICO+` so module versions match the running kernel.

## 5. Booting, errors, power issues & debugging timeline (Checkpoint 6)
Getting a working interactive shell took **multiple boot/flash/wire cycles** (exact sub-retries weren't all counter-logged, so treat counts as approximate):

1. **SD partitioning & U-Boot handoff (several retries):** Repartitioned from single FAT32 to MBR `sda1`/`sda2`. Hit `Card did not respond to voltage select! : -110` on `mmc@7e340000` intermittently and needed `fatload` retries/power cycles.
2. **Bad `booti` order & U-Boot vs Linux commands (2+ attempts):** Hit `Bad Linux ARM64 Image magic!` when invoking `booti` before `fatload mmc 0:1 ${kernel_addr_r} Image`, and got `Unknown command 'mount'` from trying Linux `mount` at `U-Boot>`.
3. **Host serial drops & `picocom` state (multiple retries):** PL2303 shifted between `/dev/ttyUSB0` and `/dev/ttyUSB1`; cleared stale locks and used `--flow n`. Verified the adapter/cable/host path with a loopback test (`weerrddggvv` echoed back).
4. **Power dip / 5-second red-LED drop (1+ observed event):** Saw a red-LED drop/brownout behavior during testing; isolated non-essential USB loads, kept UART strictly 3.3 V with shared `GND` (no 5 V back-powering), and verified `sda1`/`sda2` health.
5. **One-way UART RX deafness & `ttyAMA1` vs `ttyAMA0` (many attempts across boots):** Early boots with `${fdt_addr_r}` and `console=ttyAMA1` printed logs fine, reached `~ #` with `/bin/sh: can't access tty; job control turned off` (expected for `init=/bin/sh`, not the RX block), yet accepted zero typing. Switching to U-Boot's `${fdt_addr}` and `console=ttyAMA0,115200` (matching `serial0` -> `/soc/serial@7e201000`) got interactive input working.
6. **Missing `/proc/cmdline` at `~ #` (1st capture attempt):** Mounted `/proc` and `/sys` manually (`mount -t proc proc /proc`, `mount -t sysfs sys /sys`) before reading `/proc/cmdline`.
7. **Log overwrite mistake (1 incident):** Ran `tee ~/IOMICO_YOCTO/kernel/rpi4-final-shell.log` without `-a` during the `9600` test, overwriting the `115200` log; separated the `9600` capture as `rpi4-baud9600-mismatch.log` and restored the `115200` transcript.

### Verified outputs
- `uname -a`: `Linux (none) 6.18.70-v8-ABISHEK_IOMICO+ #2 SMP PREEMPT Wed Dec 23 14:05:08 IST 2026 aarch64 GNU/Linux`
- `/proc/version`: `Linux version 6.18.70-v8-ABISHEK_IOMICO+ (dracarys@MrRyzen) (aarch64-linux-gnu-gcc (Ubuntu 11.4.0-1ubuntu1~22.04.3) 11.4.0, GNU ld (GNU Binutils for Ubuntu) 2.38) #2 SMP PREEMPT Wed Dec 23 14:05:08 IST 2026`
- `/proc/cmdline`: `earlycon=pl011,mmio32,0xfe201000 console=ttyAMA0,115200 root=/dev/mmcblk0p2 rootwait rw init=/bin/sh`

## 6. Stretch goal: `9600` vs `115200` baud
- **What I actually observed:** Opening `picocom` at `9600` while the board stayed at `115200` produced garbage (`q` + replacement chars) and ended with `FATAL: read zero bytes from port` on disconnect. I did **not** complete a timed full-boot comparison with both kernel cmdline and terminal switched to `9600`, so I'm not claiming a measured slowdown number.
- **Why console speed slows boot:** Synchronous console printing (`earlycon` / `printk`) serializes characters at ~960 B/s at `9600` vs ~11.5 KB/s at `115200`, stalling CPUs/buffers on chatty boots.
- **Production approach:** Keep higher baud where wired, reduce `loglevel` / use `quiet`, rely on ring buffers or persistent/network logging (`journald`/remote syslog/`pstore`), and avoid blocking serial consoles on hot paths.
