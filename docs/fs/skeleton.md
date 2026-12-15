# skeleton creator

## global variables
#### `static const char *skeleton_dirs[]`:
an array of all the directories to be created in `skeleton_init()`

#### `static const uint32_t skeleton_dirs_length`:
just the length of `skeleton_dirs`

## overview
creates all necessary directories, like `/bin`, `/etc` and more

## function analysis

### `static bool make_path(char *path)`
recursively calls `make_dir` until the given `path` is created.

### `void skeleton_init(void)`
creates all the directories (using `make_path()`) in `skeleton_dirs` if they don't exist yet.
