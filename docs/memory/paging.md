# Paging

## data structure tables / related information
src: `kernel/memory/paging/paging.h`, `kernel/memory/heap/kernelHeap.c`, `kernel/userland/userland.h`

### flag bits:
**page-entry flag bits** (passed to `map_kernel_page`):

| macro | bit | meaning |
|---|---|---|
| `PAGE_PRESENT` | `0x1` | entry is valid |
| `PAGE_RW` | `0x2` | writable |
| `PAGE_USER` | `0x4` | ring-3 accessible |
| `PAGE_GROWABLE` | `0x200` | OS-defined (but here it means its growable upon demand)|
| `PAGE_NX` | `0x400` | OS-defined (but here it means non executable) |

### PDE (page descriptor entry) format:

| bits | field |
|---|---|
| 0 | present |
| 1 | read/write |
| 2 | user/supervisor |
| 3 | write-through |
| 4 | cache-disable |
| 5 | accessed |
| 6 | dirty (PTE) |
| 7 | page-size (PDE) / PAT (PTE) |
| 8 | global |
| 9–11 | available for OS |
| 12–31 | physical frame address (4 KiB-aligned) |

### 32-bit virt address format:

| bits | field | width meaning |
| --- | --- | --- |
| 31 -> 22 | page directory index | 1024 entries per dir |
| 21 -> 12 | page table index | 1024 entries per table |
| 11 -> 0 | offset inside the page | 4 KiB page |

## global variables
#### `static uint32_t ram_top`:
the address of the end of ram, given by `MBIInfo *info` in `paging_init()`

#### `static bool window_usable = false`:
the bool describing whether the window is usable or not. initialized to `false`, and once `paging_init()` runs successfully (creating the window), it gets turned to `true`

#### `extern uint32_t kernel_tree`:
the tree address belonging to the kernel

## overview
manages permissions for memory. essentially attaches permissions to frames. initial `kernel_dir` ends at `0x08000000`, but extends up to `0x10000000`

## function analysis
`static void track_ram_top(uint32_t base, uint32_t len, uint32_t type)`
a function for `mmap_walk()`, updates `ram_top` with the given `base + len` if necessary. clamped to be less than or equal to `HEAP_START`

### `static void map_page(uint32_t *dir, uint32_t virt, phys_addr_t phys, uint32_t flags)`
first checks whether `dir[di]` is present (`di` being `virt >> 22`), if not then allocate a new frame for it and add it to `dir` with flags `PRESENT | RW`. then, adds `phys` to `table`'s entry at `virt >> 12`'s last 10 digits (`table` being `dir[di]` rounded to the nearest frame). fails if memory extends into `kernelHeap`'s domain

### `static void map_pae_page(uint64_t *pdpt, uint32_t virt, phys_addr_t phys, uint32_t flags)`
first finds what entry from the given `pdpt` the `virt` is in, being: `virt > PDPT_ENTRY_OFFSET`. if it isn't present, allocate a frame for it and fill out the table like `map_page()` does. that is the `dir`, and basically repeat the same process as `map_page()` for this `dir`, but you shift `(virt >> 21) & 0x1FF` to get the `di`, and shift `(virt >> 21) * 0x1000` for the table address. also the masks are either in long form or adjusted (for example `(virt >> 12) & 0x3FF` turns into `(virt >> 12) & 0x1FF`) 

### `void map_kernel_page(uint32_t tree_addr, uint32_t virt, uint32_t phys, uint32_t flags)`
now its just a public wrapper of `map_page()` and `map_pae_page()`, depending whether `pae_on` or not

### `static phys_addr_t unmap_page(uint32_t *dir, uint32_t virt)`
with the given `virt`, deduce the `di` and, if present, clear the table entry (using the window if the window is usable). then run `invlpg (%0)` with `virt` as `r` in order to clear any cached address from the cpu

### `static phys_addr_t unmap_pae_page(uint64_t *dir, uint32_t virt)`
deduces the `pdpt_entry` of the `dir` `virt` is in, and if it isn't present just return `0` (wrapped into a `phys_addr_t`) right there. then do basically the same process as `unmap_page()` with `dir` but with the differences mentioned in the section about `map_pae_page()`

### `uint32_t unmap_kernel_page(uint32_t tree_addr, uint32_t virt)`
now its just a public wrapper of `unmap_page()` and `unmap_pae_page()`, depending whether `pae_on` or not

### `void paging_init(MBIInfo *info)`
first, sets write protection using `set_wp()` (defined in `boot.S`). calls `alloc_frame()` to setup `kernel_tree`, which depends on whether `pae_on` is set or not. if it is, use a PDPT format, if not use a regular dir format. calls `mmap_walk()` with `info` and `track_ram_top()` as the params to update `ram_top`, and from memory address `0x1000` to `ram_top` map a page for the kernel tree with flags `PAGE_PRESENT | PAGE_RW`, THEN makes a self pointer (or, as the code describes, a "window") in the form of a `window_dir` or an entry in the `kernel_dir`, depending on whether `pae_on`. finally (this same process is done in both paths) enables paging using `paging_enable()` , passing in the `dir` or `pdpt` created, and set `window_usable` to true. finally sets `kernel_tree` to the address of the created `dir` or `pdpt`
