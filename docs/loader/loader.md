# elf loader

## overview
basically just loads a given elf at a given path

## function analysis

### `uint32_t load_elf(const char *path, uint32_t tree_addr, struct region_row *rows_out, uint32_t *entry_addr_out)`
loads the given elf by allocating frames and mapping pages for the entry, and also reads each segment into its reserved spot
