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

#define STDIN_ID NUM_FILES + 0
#define STDOUT_ID NUM_FILES + 1
#define STDERR_ID NUM_FILES + 2