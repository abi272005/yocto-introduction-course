# Homework 02 — U-Boot Bring-Up on Raspberry Pi 4 Model B

## Task Answers

### Task 1.1: Full Clone vs. Shallow Clone Trade-Offs
A **shallow clone** (like `--depth=1 --branch v2024.10`) pulls only the tip/snapshot of that specific version instead of walking back through years of commits. That makes it way faster and much lighter on disk, which is great when you just need a working `v2024.10` tree to build and test. The trade-off is that you lose local git history—things like `git log`, `git bisect`, or `git blame` across older releases won't work locally without fetching more history.

A **full clone** pulls the entire repository history, branches, and tags. It takes noticeably longer and eats a lot more disk space, especially on a big codebase like U-Boot, but you get offline history inspection, easy bisection for regressions, and full context when contributing patches upstream.

### Task 1.2: Board Documentation & Configuration
- **Target board / SoC:** Raspberry Pi 4 Model B (Broadcom BCM2711)
- **Architecture:** 64-bit (`arm64`)
- **Defconfig:** `rpi_arm64_defconfig`
- **Boot handoff:** GPU firmware (`start4.elf` / `fixup4.dat`) initializes SDRAM/hardware and loads `u-boot.bin` as the kernel, which then hands off to the Linux kernel.

---

## What I Actually Did (Step by Step)

### 1. Host Setup & Building U-Boot (`v2024.10`)
- Worked on my Ubuntu host (`MrRyzen`) with the `aarch64-linux-gnu` cross-compiler and built out-of-tree (`O=build`) from `/home/dracarys/IOMICO_YOCTO/U-boot/u-boot`.
- Exported `ARCH=arm64` and `CROSS_COMPILE=aarch64-linux-gnu-`, then ran `make O=build -j$(nproc)`.
- Hit a host-side build error on `tools/mkeficapsule.c` (`fatal error: gnutls/gnutls.h: No such file or directory`). Since that's a `HOSTCC` tool rather than target code, I installed `libgnutls28-dev` and resumed the build so it reused the object files already compiled.
- Copied `u-boot.bin` and `bcm2711-rpi-4-b.dtb` into my working folder (`/home/dracarys/IOMICO_YOCTO/U-boot/rpi_u-boot`).

### 2. Firmware Blobs & `config.txt`
- Shallow-cloned `raspberrypi/firmware` and copied only the Pi 4 files into `rpi_u-boot`:
  - `start4.elf` and `fixup4.dat` (skipped `bootcode.bin` since Pi 4's initial bootloader lives in SPI EEPROM)
  - `overlays/disable-bt.dtbo` (to free the primary UART from Bluetooth)
- Added `config.txt` with `enable_uart=1`, `kernel=u-boot.bin`, `arm_64bit=1`, and `dtoverlay=disable-bt`.

### 3. SD Card Partitioning & Flashing
- Checked `lsblk` and `dmesg` to confirm the SD card was `/dev/sda` (58.2 GiB card reader) and stayed clear of `nvme0n1`.
- Partitioned `/dev/sda` with MBR (`msdos`) + a single FAT32 partition aligned at `1MiB`, formatted it with `mkfs.vfat -F 32 /dev/sda1`, copied the boot files and `overlays/` to `/mnt/boot`, ran `sync`, and unmounted cleanly.

### 4. UART Wiring & `U-Boot>` Bring-Up
- Connected a 3.3V USB-to-TTL adapter (`GND` -> Pin 6, adapter `RXD` -> Pin 8 / GPIO 14, adapter `TXD` -> Pin 10 / GPIO 15) and opened `picocom -b 115200 /dev/ttyUSB0` while logging to `uboot-boot.log`.
- Powered on the Pi 4 and reached the interactive prompt:
  - Banner: `U-Boot 2024.10 (Dec 17 2026 - 18:21:26 +0530)` on `RPI 4 Model B (0xc03112)` with `DRAM: 948 MiB (effective 3.9 GiB)` and `devicetree: board`.
  - Autoboot showed expected fallback noise with no kernel/EFI image or Ethernet link yet (`Card did not respond to voltage select! : -110`, EFI messages, and `bcmgenet` PHY timeout).

### 5. Serial Inspection Notes
- `bdinfo` confirmed a 64-bit build relocated to `0x3b34a000`, two DRAM banks (`0x0–0x3b3fffff` and `0x40000000–0xfbffffff`), and `fdt_blob = 0x3af3c720`.
- `mmc info` and `fatls mmc 0:1` returned `-110` (`-ETIMEDOUT`) during U-Boot's voltage-select re-probe even though the GPU firmware had already read the card to load U-Boot.
- `fdt addr ${fdtcontroladdr}; fdt print /model` returned `FDT_ERR_NOTFOUND` because `/model` wasn't a top-level path in that control FDT.
