#include "Inode.h"

void Inode::setNewFile(mode_t type, int major) {
    this->refcount = 1; // Mark as used
    this->type = type;
    this->fileSize = 0;
    this->major = major;
}

uint8_t* Inode::getFileStart(){
    return fileStart;
}