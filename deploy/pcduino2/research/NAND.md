# Historical NAND investigation

This records the original paths/commands from the investigation. Maintained
module sources are now in `../host/nand-module/`; experimental U-Boot inputs
are in `nand-boot/`. The working frame boots from SD, and deployment does not
flash the experimental NAND loader.

# pcDuino2 NAND work — 24 December 2026

The board remains on Debian's `6.1.0-59-armmp` kernel (6.1.195-1).
Only `sunxi_nand.ko` is replaced. The root filesystem remains on SD.

## Chip and module

The physical marking is H27UBG8T2BTR; the module confirms the full ID
`ad d7 94 da 74 c3`. Geometry is 4 GiB MLC, 8 KiB pages, 640-byte OOB,
256 pages / 2 MiB physical eraseblock, BCH40 per 1 KiB for normal I/O.

The [Hynix datasheet](https://www.olimex.com/Products/Components/IC/H27UBG8T2BTR/resources/H27UBG8T2BTR.pdf)
revision 0.7, section 6.1, page 56 specifies this part's pairing scheme.
It differs from the mainline `dist3` scheme. `module/h27ubg8t2btr.h`
implements the table, including its different first/last pairs.

`module/sunxi_nand.c` is from Linux v6.1.195, with the small change in
`sunxi_nand-6.1.195.patch`. It assigns the scheme only for this exact
six-byte ID and geometry, and disables subpage writes. The MTD core's
existing SLC emulation does the address translation; UBI and UBIFS are
unmodified. The chip stays in its ordinary command mode. Upper pages
are left unprogrammed in the SLC partition.

The patched module was built natively on the board:

```sh
sudo apt-get install --no-install-recommends build-essential linux-headers-$(uname -r)
cd /home/chris/nand-work/module
make -j2
sudo install -D -m 644 sunxi_nand.ko /lib/modules/$(uname -r)/updates/sunxi_nand.ko
sudo depmod -a
```

Rebuild for each new kernel before booting it. This is not a DKMS package.
The module is unsigned and the kernel reports the usual out-of-tree taint.
The original Debian module remains in its packaged location.

`check-pairing.c` exercises the actual mapping code against all 128
datasheet pairs and checks all 256 reverse mappings:

```sh
cc -Wall -Wextra -Werror module/check-pairing.c -o /tmp/check-pairing
/tmp/check-pairing
```

## Layout and filesystem

The top-level `nand.dtso` now creates these partitions. Numbers below
are the observed numbers; scripts should resolve them by name.

| Name | Physical range | Exposed size | Current node |
| --- | --- | --- | --- |
| boot-raw | 0–16 MiB | 16 MiB MLC | /dev/mtd1 |
| data-slc | 16 MiB–4 GiB | 2040 MiB SLC | /dev/mtd0 |

The raw boot area uses 2 MiB eraseblocks. SLC emulation exposes 1 MiB
eraseblocks, using the lower 128 pages of each physical block. UBI has
1008 KiB logical eraseblocks after its two 8 KiB headers.

The data partition was erased (skipping existing bad-block markings),
formatted with `ubiformat`, attached, and given a dynamic `data` volume:

```sh
sudo ubiattach /dev/ubi_ctrl -m 0 -b 240
sudo ubimkvol /dev/ubi0 -N data -m
sudo mount -t ubifs ubi0:data /mnt/nand
```

917 old bad-block markings are still excluded, giving 1123 usable
physical eraseblocks. Their physical health remains unproven; the old
vendor format may account for some markings. No attempt was made to
erase or reclaim those marked blocks. `-b 240` accounts for that existing
count and reserves another 43 eraseblocks for bad-block replacement.
The filesystem reports about 985 MiB total, 950 MiB free with the test
data present. Do not attach with the default bad-block allowance: it
would reserve no replacement blocks with this unusually high count.

Installed `nand-data.service` enables `/mnt/nand` at boot and unmounts it
on shutdown. Its helper is `/usr/local/sbin/mount-nand-data`. Local copies
are in this directory. Start/stop it with `sudo systemctl start/stop
nand-data`. The module was reboot-tested with the partition overlay.

Validation so far: a deterministic 32 MiB file plus 256 small files
survived unmount/remount and exact content checks. Test data remains in
`/mnt/nand`; the large file's SHA-256 is
`99c6fc6f56e421e979cbdf74b426ef7ad01a25a30e0b61b2e05c7c8a19211663`.
This is a functional test, not a power-loss or retention qualification.

## A10 boot-ROM test

Built mainline U-Boot v2026.01, commit
`127a42c7257a6ffbbd1575ed1cbaa8f5408a44b3`, from
`https://github.com/u-boot/u-boot.git`. Start with the
`Linksprite_pcDuino_defconfig`, then use `uboot-nand-test.config`.
`uboot-changes.patch` adds a fixed HDMI mode; copy the separate
`sun4i-a10-pcduino2-u-boot.dtsi` into `u-boot/arch/arm/dts/` to enable NAND.
The test ignores saved environments, prints an HDMI success message,
and loops without starting Linux.

```sh
cp uboot-nand-test.config uboot-build/.config
make -C u-boot O=../uboot-build CROSS_COMPILE=arm-linux-gnueabihf- olddefconfig
make -C u-boot O=../uboot-build CROSS_COMPILE=arm-linux-gnueabihf- -j8
```

U-Boot's own `board/sunxi/README.nand` and
`scripts/Makefile.xpl` describe the format. The generated
`spl/sunxi-spl-with-ecc.bin` uses the eGON SPL header, BCH64/1024,
boot-ROM randomization seed 0x4a80, and only 1024 usable bytes per 8192-byte
physical page. ECC and user bytes are packed inline, so ordinary
hardware-ECC `nandwrite` must not be used for this image.

The reserved boot area now contains:

| Physical offset | Contents | Write mode |
| --- | --- | --- |
| 0 | 24-page SPL image | raw, including OOB |
| 4 MiB | second SPL copy | raw, including OOB |
| 8 MiB | `u-boot.img` | normal BCH40, padded to whole pages |

Use the legacy-header `u-boot.img` for this build's SPL loader. Its
configured payload offset is 0x800000. These boot images use raw MLC;
they are not UBIFS files and are independent of SLC address translation.

The board copies of the artifacts are in `/home/chris/nand-work/boot-test/`.
U-Boot's ECC-corrected readback matches exactly. Raw SPL comparisons
found at most two bit differences per BCH64-protected block; raw reads
do not correct those bits. Most differences are in unused padding.
An SD-free power-cycle test produced no visible HDMI output. It is not
known whether that failed in BROM, SPL, U-Boot, or display setup. The
user chose to stop NAND boot work and retain the SD-based system. The
test image remains in the raw boot area; no system installation to
NAND is planned. NAND is retained as experimental data storage.

The intended test output was `PCDUINO2 NAND BOOT SUCCESS` at 800×600 on HDMI.
To return to Debian, disconnect power, reinsert the SD, and reconnect
power. A10 tries SD before NAND. If this investigation is resumed, UART0
at 115200 baud would distinguish early boot failure from display failure.

Booting a complete SD-free Debian installation is not implemented here.
That would need a NAND-resident kernel/initramfs/DTB and a root filesystem,
with the patched module available before attaching the SLC root volume.
