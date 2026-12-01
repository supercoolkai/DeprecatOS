# Boundaries

## region_row struct format:
src `kernel/memory/boundaries/boundaries.h`

| offset | field | type |
| --- | --- | --- |
| 0 | `addr_lo` | `uint64_t` |
| 8 | `addr_hi` | `uint64_t` |
| 16 | `flags` | `uint32_t` |

## overview
externs/creates/defines all globals/structs/macros which relate to memory boundaries, like `KERNEL_END`, `USER_END`, `kernel_ceiling`, etc. Also has a few utilities relating to memory boundaries as well

## function analysis

### `bool check_in_bounds(struct region_row *rows, uint64_t base, uint64_t length)`
checks through all the `rows` and sees whether there exists a row which the memory range `[base, base+length]` fits exclusively inside of that row. if that such row exists, return `true`, otherwise return `false`
