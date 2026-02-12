#pragma once

#include "Constants.h"
#include <stdint.h>
#include <sys/stat.h>

struct Inode {
    bool status;
    int parentId;
    char name[MAX_NAME];    //can create a file with this name only if parent doesnt have anyy other child with this name
    mode_t type;
    int fileSize;

    void setNewFile(const char* name, mode_t type);
    uint8_t* getFileStart();
    friend void init_filesystem();  //friend so it can access private fields....
private:
    uint8_t* fileStart;       //should be "uint8_t* const fileStart", 
    //but it's problematic because we use it in an ARRAY inodeTable so the inodes are created first and only then we can set their fields :')
    //so insteadddd jus make it private hehe
};

