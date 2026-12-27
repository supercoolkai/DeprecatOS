#ifndef ERRORS_H
#define ERRORS_H

#include <stdint.h>

// userland stuff
#define SYSCALL_ERROR 0xFFFFFFFF

//general stuff
#define GENERAL_ERROR 0xFFFFFFFF
#define GENERAL_SUCCESS 0xDEBEBABA

// FS stuff
#define BLOCK_ERROR 0
#define INODE_ERROR 1 // ahahaha get it because inodes start at 1
// NOTE: i know this says errors.h but idk where else 
// to put this lol
#define INODE_WRITE_SUCCESS 0x11111111
#define EMPTY_BLOCK 0x22222222

// exec thingy
#define EXEC_EPIC_FAIL 0x8484FA32

// for example nothing
#define NOTHING_READ 0x01114444

// kprintf thing
#define IDX_LAPPED 0x24252026 // it's christmas eve!!

// ps2 thing
#define PS2_IDENTIFY_FAILED 0x02 // just because uh its not a valid response value

// ELF stuff
#define ELF_NO_FILE_ERROR 2
#define ELF_ENTRY_SIZE_TOO_LOW 32 //ahaha because entry size is 32 get it
#define ELF_PROGRAM_HEADERS_NOT_IN_FILE 0x10101010
#define ELF_KMALLOC_FAILED 4

#define ELF_OUTSIDE_IMAGE_RANGE 0xF9F9F9F9
#define ELF_ADDR_WRAPS 0xFAFAFAFA
#define ELF_FILE_BYTES_NOT_IN_FILE 0xFBFBFBFB
#define ELF_TOO_MANY_LOAD_SEGMENTS 0xFCFCFCFC
#define ELF_SEGMENTS_OVERLAP 0xFDFDFDFD
#define ELF_FILE_SIZE_OVER_MEM_SIZE 0xFEFEFEFE

#define ELF_GENERAL_SUCCESS 0xABACADAB//ra

#endif
