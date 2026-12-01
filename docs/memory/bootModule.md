# boot module

## module_entry struct format
src: `kernel/memory/bootModule/bootModule.h`

| offset | field | type |
| --- | --- | --- |
| 0 | `start` | `uint32_t` |
| 4 | `end` | `uint32_t` |
| 8 | `string_addr` | `uint32_t` |
| 12 | `reserved` | `uint32_t` |

## global variables
#### `static uint32_t scratch_page_virt`:
a storage of what the scratch page's virt is at.

## overview
protects the memory which the boot module installer touches and also reserves a page for it to use.

## function analysis

### `void modules_init(void)`
sets up `scratch_page_virt` and also lowers `kernel_ceiling` to not touch it.

### `void protect_boot_modules(MBIInfo *info)`
marks the regions where the boot modules touch as used.

### `void map_module_scratch_page(uint32_t phys)`
maps a new page with tree `kernel_tree`, virt `scratch_page_virt`, phys `phys` (casted to a `phys_addr_t` and rounded down by a page)

### `void unmap_module_scratch_page(void)`
unmaps the currently mapped scratch page using `scratch_page_virt` as the virt and `kernel_tree` as the tree.

### `void release_boot_modules(MBIInfo *info)`
marks the regions where the boot modules touch as unused. (used after `protect_boot_modules()`)


