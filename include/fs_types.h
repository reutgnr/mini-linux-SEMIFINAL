#pragma once

#define MAX_NAME 32
#define MAX_PATH 256
#define SYS_FAIL -1
#define SYS_SUCCESS 0

struct dirent {
    char name[MAX_NAME];
    int inodeId;
};