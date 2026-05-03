#pragma once
#include <stdint.h>

extern "C" {
    extern uint8_t FILESTORAGE_BASE[];
    extern uint8_t FILESTORAGE_TOP[];
}
#define MAX_NAME 32     //max file name.
#define MAX_PATH 256

#define NUM_FILES 1024
#define MAX_FD 16

#define INVALID_INODE -1
#define SYS_FAIL -1


#define STDIO_INODE 0
#define ROOT_INODE 1

#define MAJOR_UART 1 // all uart ports have major number 1. in our case we have only one uart port so only one instance (=minor number)