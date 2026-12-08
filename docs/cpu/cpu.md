# CPU handler thing

## global variables

#### `bool pae_on`:
a bool representing whether or not the PAE bit is able to be turned on

#### `bool nx_on`:
a bool representing whether or not the NX bit is supported

## overview
Handles most of the important stuff to do with the CPU (most notably efer RW, and also cpuid reading)

## function analysis

### `static void cpuid(uint32_t leaf_n, uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx)`:
a wrapper of the ASM instruction `cpuid`, inputting `leaf_n` and outputting their respective registers to `*eax`, `*ebx`, `*ecx`, and `*edx` 

### `static void read_efer(uint32_t *eax, uint32_t *edx)`
a wrapper of the ASM instruction `rdmsr`, outputting their respective registers to `*eax` and `*edx`

### `static void write_efer(uint32_t eax, uint32_t edx)`
a wrapper of the ASM instruction `wrmsr`, inputting `eax` and `edx`.

### `void cpu_init(void)`
first sets `pae_on` based off of the return values of `cpuid()`, then, if the `cpuid()` value supports it, turns on `nx_on` and writes it to the efer.
