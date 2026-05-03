#pragma once

#include "Constants.h"
#include <stdint.h>
#include <sys/stat.h>

struct Inode {
    int refcount;
    mode_t type;
    int fileSize;   //not relevant for a character device for example.
    //dev_t dev;    //system does NOT implement mounts, no point in even saving that

    //dev_t rdev;     //only relevant if the file type IS a device. for simplicity is split into:
    int major;
    int minor;

    int parentId;     // cuz to implement with ".",".." i need hard links, dont wannaaaa

    void setNewFile(mode_t type, int major = 0, int minor = 0);     //the entire inode table exists from the start, to add a file you just set the inode to contain it
    uint8_t* getFileStart();
    friend void init_filesystem();  //friend so it can access private fields....
private:
    uint8_t* fileStart;       //should be "uint8_t* const fileStart", 
    //but it's problematic because we use it in an ARRAY inodeTable so the inodes are created first and only then we can set their fields :')
    //so insteadddd jus make it private hehe
};

