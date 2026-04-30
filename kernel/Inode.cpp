#include "Inode.h"

void Inode::setNewFile(mode_t type) {
    this->refcount = 0;
    this->type = type;
    this->fileSize = 0;
}
//should i make it like void Inode::setNewFile(const char* name, mode_t type, int major=0, int minor=0?)
//but then someone could initializa a device and not notice they forgot the major+minor.
//so i need a different function to initialize devices vs non-devices????????????????
//first think of when you will CALL this func...
//also on another note think where you should put devsw[MAX_MAJORS].

uint8_t* Inode::getFileStart(){
    return fileStart;
}


//IM ONLY GONNA IMPLEMENT SLOW SOFLINKS BITCH, BC I LITERALLY HAVE ONE "filestart" POINTER, OFC I CANT PUT A WHOLE PATH THERE BITCH
//AN THAT PATH IS GONNA LEAD TO A DIRECTORY, LIKE WE SAID DIRECTORIES ARE THE ONES KEEPIN THEM INODE ADDRESSES SO WE GET THAT FROM THERE.


//and get rid of that fuckass openfiles[0]=inode0,openfiles[1]=inode1 ITS NOT CORRECT, 
//U NEED ONE INODE for this device and just 2 options inside in or out, then openFiles[0] is in and [1],[2] are out

//in README:
//because of the simplistic nature of the FS (all the inodes are predefined in an array), i use inode IDs instead of pointers to inodes.