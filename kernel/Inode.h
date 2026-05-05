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

    int parentId;     // cuz to implement with ".",".." i need hard links, dont wannaaaa

    
    uint8_t* getFileStart();
    friend void init_filesystem();  //friend so it can access private fields....
    friend int create_file(const char* path, mode_t type);
private:
    uint8_t* fileStart;       //should be "uint8_t* const fileStart", 
    //but it's problematic because we use it in an ARRAY inodeTable so the inodes are created first and only then we can set their fields :')
    //so insteadddd jus make it private hehe
    void setNewFile(mode_t type, int major = 0);     //the entire inode table exists from the start, to add a file you just set the inode to contain it
    //why private? bc it DOESNT set the parentId. only the friend functions trustfully set it.
};

