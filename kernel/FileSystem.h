#pragma once

#include "Constants.h"
#include "FileDescriptorInfo.h"
#include "Inode.h"

extern Inode inodeTable[NUM_FILES]; 
extern FileDescriptorInfo openFiles[MAX_FD];
extern unsigned int FILE_MAXSIZE;

void init_filesystem();