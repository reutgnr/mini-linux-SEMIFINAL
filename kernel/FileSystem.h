#pragma once

#include "Constants.h"
#include "OpenFile.h"
#include "Inode.h"

extern Inode inodeTable[NUM_FILES]; 
extern OpenFile openFiles[MAX_FD];
extern unsigned int FILE_MAXSIZE;

void init_filesystem();

struct dirent
{
    int inodeId;
    char name[MAX_NAME];
};
