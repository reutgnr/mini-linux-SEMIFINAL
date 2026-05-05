#pragma once
#include <stdint.h>

extern "C" {
    extern uint8_t FILESTORAGE_BASE[];
    extern uint8_t FILESTORAGE_TOP[];
}

#define NUM_FILES 1024
#define MAX_FD 16
#define INVALID_INODE NUM_FILES


#define STDIO_INODE 0
#define ROOT_INODE 1

#define MAJOR_UART 1 
// all uart ports have major number 1.
// minor numbers denote INSTANCES, but in my simplified OS they are one-to-one to the inodes themselves. therefore, i dont keep a minor number in the inodes.