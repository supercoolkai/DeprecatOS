Hello!! this is my current passion project, DeprecatOS. 

Any documentation about any specific features are in docs/ (index at `docs/README.md`)

All `#define` macros are shown in `docs/definedTerms.md`

## overview

### boot & core
- x86-32 kernel, boot via GRUB multiboot from an ISO. runs on QEMU and on real hardware (see "how to run on real hardware" below).
- exception handling with kernel panic

### memory management
- physical frame allocator
- paging / virtual memory
- kernel heap allocator
- memory map parsing (bootloader)
- PAE support
- Clear memory boundaries

### processes & userland
- ring 3 userland with TSS setup
- round-robin scheduler with a pqueue
- syscall interface
- Processes with their own memory tree

### filesystem
- RW ext2 support
- Mountable filesystems
- Automatic skeleton creation (auto-creates necessary dirs)

### drivers
- ATA disk driver (PIO for now, DMA soon trust me)
- framebuffer text output (8x16 font)
- PIT timer (ticks)
- PS/2 keyboard driver
- serial port driver

### interrupts
- IDT management 

### shell
- standalone shell with crt0 and syscall stubs (for full command list see docs/userland/user/app/depsh.md)

### util (see docs/etc/kernel/README.md and docs/etc/lib/README.md)
- ring buffer
- hex printer
- kprintf

## **warnings:**
the *cat/ls/cd* shell command may throw off the timer by a few milliseconds.

*mkdisk.sh* destroys disk.img, so whenever u run it it wipes all your changes from inside the OS 

this is a **hobby OS**, expect crashes, incomplete features, and broken changes w/o notice

## dependencies (for running on emulators):

- gcc -m32 (no cross-compiler)
- cmake
- grub-mkrescue
- xorriso
- qemu-system-x86_64
- e2fsprogs (with mke2fs -d support)

## how to setup filesystem on a VM
run:  `./rebuild.sh` and `./mkdisk.sh` (optionally). you can also compile the files manually into an ISO image and that'd be good enough.

then, run the built ISO image on a VM of your choice (but when creating the disk, you should follow the instructions from the first paragraph of *how to run on real hardware*), or just use `./run.sh`

## how to run on real hardware
create an ext2 filesystem on any partition and label it "deprecatOS". it is case sensitive so be careful. `dir_index` must be disabled, and make the block size 4 KiB. Also partition type has to be 0x83 in an MBR table

run `./rebuild.sh` or compile the files manually into an ISO image

then, boot from the iso on legacy or whatever 

u also have to use ATA/IDE mode on BIOS disk options

no, AHCI and RAID don't work

## btw:
`firmware/` contains OVMF UEFI firmware from [TianoCore EDK2](https://github.com/tianocore/edk2), licensed under BSD-2-Clause-Patent.
