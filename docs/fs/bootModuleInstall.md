# boot module installer

## overview
installs all boot modules provided by GRUB, given they don't exist in `/bin` already.

## function analysis

### `static bool split_parent_leaf(char *abs_path, char **leaf_out)`
basically a clone of `depshCommon.c`'s function, splitting a path into a parent and its leaf.

### `void install_modules(MBIInfo *info)`
looks through all the module entries in `info` (if it has any), and installs them into `/bin` (if it exists). the file name in `/bin` is exactly the same as the module name
