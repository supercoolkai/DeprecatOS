# Memory Management

## key addresses / layout:

| symbol | value | meaning |
|---|---|---|
| `KERNEL_END` | `0x40000000` | top of kernel identity region (1 GiB) |
| heap_start | `0x400000` | kernel heap base (grows up toward ceiling) |
| heap_end (init) | `0x401000` | one page; doubles on growth |
| `CODE_ADDR` | `KERNEL_CEILING` | user code load address |
| `MISC_PAGE_CNT` | `3` | user misc pages between code and stack |
| `STACK_ADDR` | `KERNEL_CEILING + 0x1000*(MISC_PAGE_CNT+1)` | user stack top |
| `USER_SPACE_END` | `KERNEL_CEILING + 0x1000*(MISC_PAGE_CNT+2)` | end of user window; every user-pointer check bounds against this |

---

## structs

### `MBIInfo` in `kernel/memory/mmap/memoryMap.h`
contains overall info for the mmap, such as:
 - `uint32_t flags`: permissions and misc info about the mmap 
 - `uint32_t mmap_addr`: address of where the mmap is located
 - `uint32_t mmap_size`: size of the mmap in bytes

additionally contains framebuffer information like:
 - `uint32_t framebuffer_addrLo`: the low 4 bytes of the framebuffer address
 - `uint32_t framebuffer_addrHi`: the high 4 bytes of the framebuffer address
 - `uint32_t framebuffer_width`: the width of the framebuffer in bits or "pixels"
 - `uint32_t framebuffer_height`: the height of the framebuffer in bits or "pixels"

### `MemoryMapEntry` in `kernel/memory/mmap/memoryMap.h`
a basic entry for the mmap, used in `mmap_walk()` to represent a piece of memory representing a uint32_t, char, etc.

### `BlockHeader` in `kernel/memory/heap/kernelHeap.c`
a header representing a block (a dynamic amount of allocated memory), the fields being:
 - `uint32_t size`: the size of allocated memory (excluding the BlockHeader struct size)
 - `uint32_t is_free`: a "bool" representing whether or not it is free. 1 = free, 0 = used

### `phys_addr_t` in `kernel/memory/structs/physAddr.h`
a wrapper of a `uint64_t` representing a physical address in order to prevent accidentally truncating or extending physical addresses. fields being:
 - `uint64_t addr`: the address stored in the wrapper

### `region_row` in `kernel/memory/boundaries/boundaries.h`
a struct basically attaching flags to a reserved region of memory, fields being:
 - `uint64_t addr_lo`: the low address of the region (inclusive)
 - `uint64_t addr_hi`: the high address of the region (exclusive)
 - `uint32_t flags`: the flags of the region, using the flags defined in `paging.h`

### `module_entry` in `kernel/memory/bootModule/bootModule.h`
a struct describing a GRUB module entry, fields being (all the addresses are physical btw):
 - `uint32_t start`: the start of the entry's data (inclusive)
 - `uint32_t end`: the end of the entry's data (exclusive) 
 - `uint32_t string_addr`: the address of the entry's string that's attached to it
 - `uint32_t reserved`: reserved field, unused

## overview
contains all things to do with memory management in the kernel.

### `memoryMap`:
manages the memory map, currently only used in the `frameAllocator` to mark everything as free in `frame_alloc_init`

### `frameAllocator`:
manages the frame allocation, allowing any other function to allocate a frame of memory (4096 bytes) out of all 1,048,576 frames (32 bit words, 32,768 words in bitmap). currently does not support allocating frames at arbitrary numbers.

### `paging`:
manages paging, currently only allows mapping kernel pages. takes a virtual memory address and a physical memory address, alongside flags which contain information about the page being mapped

### `heap`:
KERRently only supports kmallocs (as it's called the `kernelHeap`, after all). overall attempts to find the first available BlockHeader which is large enough for that size and splits it into only as much memory as required (in order to prevent unused space)

### `bootModule`:
has two jobs: protects/releases the memory regions where the boot modules are stored, and also maps/unmaps a scratch page for installing the modules at a given physical address.

### `boundaries`:
defines the boundaries of the kernel, like `kernel_ceiling` (being `KERNEL_END` but excluding reserved areas at the top of the kernel-GB). also can check whether a given `base`/`len` pair is in bounds of a given `region_row`
