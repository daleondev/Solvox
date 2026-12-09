# Jetson Nano (`P3448-0000`) NVMe Boot & PCIe Bring-Up Reference

This document distills the verified hardware bring-up findings for booting the Solvox Jetson Nano module directly from an M.2 NVMe SSD without a functional microSD slot.

## 1. Verified Hardware & Boot Chain

| Component | Verified Details |
| :--- | :--- |
| **Compute Module** | NVIDIA Jetson Nano `P3448-0000` (`BoardID = 3448`, `SKU = 0x0`, `pm board id = 3448-0000-400`, `A02 Bootrom Patch rev = 1023`; SD-card variant with defective microSD slot) |
| **QSPI NOR Flash** | Macronix `mx25u3235f` (4 MiB) |
| **Bootloader Chain** | TegraBoot (`00.00.2018.01-l4t-b1625959`) -> CBoot -> `U-Boot 2020.04-g904285e3a7` (Nov 04 2024, matching `nvidia-l4t-bootloader 32.7.6-20241104234540`) |
| **OS Tested** | Stock L4T R32.7.6 (Ubuntu 18.04.6 LTS, Linux `4.9.337`) |
| **NVMe SSD Tested** | Samsung 960 EVO 250 GB (FW `2B7QCXE7`), single `ext4` root partition (`nvme0n1p1`) |

## 2. U-Boot, `extlinux.conf`, and DTB Findings

* **Automatic NVMe Distro-Boot:** Even with the default U-Boot environment (`bad CRC, using default environment`), U-Boot automatically scans and boots NVMe via distro-boot:
  `Scanning nvme 0:1...` -> `/boot/extlinux/extlinux.conf` -> `/boot/initrd` + `/boot/Image`.
* **Rootfs Kernel Command-Line Override:** Setting
  `APPEND ${cbootargs} quiet root=/dev/nvme0n1p1 rw rootwait rootfstype=ext4 ...`
  in `/boot/extlinux/extlinux.conf` overrides CBoot's earlier `root=/dev/mmcblk0p1` argument.
* **Critical DTB Behavior:** Without an explicit `FDT` line in `extlinux.conf`, U-Boot passes the DTB loaded by CBoot from internal QSPI (`fdt blob at 0x83100000`). Consequently, custom pinmux/DTS changes (Milestones 9 and 10 in docs/PROJECT_SPEC.md §7) **must** either be flashed into the QSPI DTB partition or explicitly referenced via `FDT` in `extlinux.conf`.
* **Serial Console Ports:** Early bootloader output (TegraBoot, CBoot, U-Boot) is emitted on `ttyS0` (`UART2` on SO-DIMM pins 236 `TXD` / 238 `RXD`), whereas the Turing Pi 2 BMC routes `ttyTHS1`.

## 3. PCIe Signal Integrity Results (Carrier Design Implications)

| Test Carrier / Topology | Negotiated Link | AER Error Result | Notes |
| :--- | :--- | :--- | :--- |
| **Jetson Nano DevKit + DELOCK 64215 M.2 Key A+E -> Key M riser (20 cm cable)** | Gen2 x1 | Repeated corrected AER errors (`Receiver Error`, `Bad TLP`/`Bad DLLP`, `Replay Timer Timeout`); 0 uncorrected / I/O errors | Disabling ASPM did not eliminate corrected errors. |
| **Turing Pi 2 v2.4 (direct M.2 Key M slot, Node 1 `T1`)** | **Gen2 x4 (5 GT/s x4)** | **0 corrected and 0 uncorrected AER errors** over a 300 s / 3.75 GiB sequential read test | Input supply steady at `5.12 V`. |

### Takeaway for Milestone 10 (Custom 4-Layer Carrier PCB)

* Direct, impedance-controlled `PCIE0` x4 routing from the SO-DIMM connector to an onboard M.2 Key-M slot (**no riser cable**) operates at **Gen2 x4 error-free** on `P3448-0000`.
* Note that L4T Kernel 4.9 `pci-tegra.c` forces Gen2 link speed at startup.

## 4. Open Verification Items

* [ ] Clean QSPI NOR flash via `USB0` Force Recovery (`flash.sh` / `l4t_initrd_flash` / `meta-tegra` `tegraflash`) (Milestone 1, P3449 DevKit).
* [ ] Repeated cold-boot and extended soak verification on a direct M.2 carrier, including full `ttyS0` bootloader log capture (Milestone 1 on the P3449 DevKit; repeated on the custom carrier in Milestone 10).
* [ ] Yocto Kirkstone + `meta-tegra` NVMe boot verification via U-Boot distro-boot with pinned QSPI DTB or explicit `FDT` in `extlinux.conf` (Milestone 9).
