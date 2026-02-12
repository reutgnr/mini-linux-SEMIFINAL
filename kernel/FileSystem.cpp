#include "FileSystem.h"
#include "Inode.h"

#include <string.h>
#include <errno.h>
#include <fcntl.h>      //declaration of open (and also all the O_ flags lol)

unsigned int FILE_MAXSIZE;
Inode inodeTable[NUM_FILES];     //COMPLETLAY uninitialized
FileDescriptorInfo openFiles[MAX_FD];

static int currentDirId;        // cwd
static char path_buffer[MAX_PATH];    // NOT THE ONE IN Shell.cpp! this is possible because static --> INTERNAL LINKAGE

void Inode::setNewFile(const char* name, mode_t type) {
    this->status = true;
    this->parentId = currentDirId;
    strcpy(this->name, name);
    this->type = type;
    this->fileSize = 0;
}
uint8_t* Inode::getFileStart(){
    return fileStart;
}

void init_filesystem() {
    path_buffer[0] = '/';
    path_buffer[1] = '\0';

    FILE_MAXSIZE = (FILESTORAGE_TOP - FILESTORAGE_BASE)/NUM_FILES;
    uint8_t* current_storage = FILESTORAGE_BASE;

    //initialize all file entries
    for (auto & inode : inodeTable) {
        inode.fileStart = current_storage;  //fileStart is visible in this function because it's a friend function!!
        inode.status=false;
        current_storage += FILE_MAXSIZE;
    }

    currentDirId = 0;                       //THIS IS MY ROOT DIRECTORY
    inodeTable[0].setNewFile("", S_IFDIR);

    openFiles[0].inodeId = STDIN_ID;
    openFiles[0].flags = O_RDONLY;
    openFiles[1].inodeId = STDOUT_ID;
    openFiles[1].flags = O_WRONLY;
    openFiles[2].inodeId = STDOUT_ID;
    openFiles[2].flags = O_WRONLY;
    //yes i refer to the streams as the FILES with id NUM_FILES+0, NUM_FILES+1, NUM_FILES+2.
    //because initially fd=0,1,2 point to them but soon the might not so we MUST have a way to distinguish between the streams THEMSELVES, unreliably on FDs.

    for (int i=3; i<MAX_FD; i++)
        openFiles[i].inodeId = INVALID_INODE;
}

void add_to_path(const char* name) {
    char* p=path_buffer;
    while (*p != '\0') p++;
    if (p != path_buffer + 1)
        *p++ = '/';
    strcpy(p, name);
}
void remove_last_from_path() {
    char* p=path_buffer;
    while (*p != '\0') p++;
    while (*p != '/' && p > path_buffer + 1) p--;
    *p = '\0';
}

void add_to_parent(int inodeId) {
    int* currentDirFile = (int*)(inodeTable[currentDirId].getFileStart() + inodeTable[currentDirId].fileSize);
    //the fileSize is measured in bytes - not in the number of children IDs that the directory contains
    //because each ID is an int (4 bytes)! therefore the conversion to int* must be done AFTER THE POINTER ARITHMETICS
    *currentDirFile = inodeId;
    inodeTable[currentDirId].fileSize+=sizeof(int);
}



//SOME of newlib syscall implementation

/* the standard getcwd implementation is:

    Get the pathname of the current working directory,
    and put it in SIZE bytes of BUF. Returns NULL if the
    directory couldn't be determined or SIZE was too small.
    If successful, returns BUF. In GNU, if BUF is NULL,
    an array is allocated with `malloc'; the array is SIZE
    bytes long, unless SIZE == 0, in which case it is as
    big as necessary.

but the point in newlib is - my OS, my rules. so im NOT implementing the case where buf=NULL!
*/
extern "C" char *getcwd(char *buf, size_t size){
    if (buf == nullptr || size <= strlen(path_buffer))
        return nullptr;
    strcpy(buf,path_buffer);
    return buf;
}

int find_file(const char* name) {
    int offset = 0;
    while (offset < inodeTable[currentDirId].fileSize) {
        int childId = *(int*)(inodeTable[currentDirId].getFileStart() + offset);
        if (inodeTable[childId].status && strcmp(name, inodeTable[childId].name) == 0)
            return childId;
        offset += sizeof(int);
    }
    return INVALID_INODE;
}

int create_file(const char* name, mode_t type) {
    for (int i = 0; i < NUM_FILES; i++) {
        if (!inodeTable[i].status) {
            inodeTable[i].setNewFile(name, type);
            add_to_parent(i);
            return i;
        }
    }
    return INVALID_INODE;
}

extern "C" int _open(const char *name, int flags, ...) {
    if (name == nullptr) {
        errno = EFAULT;
        return SYS_FAIL;
    }
    
    int fd = -1;
    for (int i = 0; i < MAX_FD; ++i) {
        if (openFiles[i].inodeId == INVALID_INODE) {
            fd = i;
            break;
        }
    }

    if (fd == -1) {
        errno = EMFILE; // Too many open files
        return SYS_FAIL;
    }

    int inodeId = find_file(name);

    // Handle O_CREAT flag
    if (inodeId == INVALID_INODE) {
        if (!(flags & O_CREAT)) {
            errno = ENOENT; // File does not exist and O_CREAT not specified
            return SYS_FAIL;
        }

        inodeId=create_file(name,S_IFREG);
        if (inodeId == INVALID_INODE) {
            errno = ENOSPC; // No space left on device (no free inodeTable inode)
            return SYS_FAIL;
        }
    }

    // Handle existing file
    // Cannot open directory for writing or truncating
    if (S_ISDIR(inodeTable[inodeId].type)) {
        if ((flags & O_TRUNC) || !(flags == O_RDONLY)) {
            errno = EISDIR; // trying to open directory for writing/truncate a directory
            return SYS_FAIL;
        }
    }

    if (flags & O_TRUNC) // now that means it IS a regular file, so truncate it
        inodeTable[inodeId].fileSize = 0; 

    // Populate the FdInfo table for the opened file descriptor
    openFiles[fd].inodeId = inodeId;    //its NOT nullptr due to prior logic
    openFiles[fd].flags = flags;
    if (flags & O_APPEND)
        openFiles[fd].currentOffset = inodeTable[inodeId].fileSize;
    else
        openFiles[fd].currentOffset = 0;

    return fd; // Return the new file descriptor
}

//i dont allow unlinking a directory sorryy
extern "C" int _unlink(const char* name){
    int inodeId = find_file(name);
    if (inodeId == INVALID_INODE){
        errno = ENOENT;
        return SYS_FAIL;
    }
    else
    {
        if (S_ISDIR(inodeTable[inodeId].type)){
            errno = EISDIR;
            return SYS_FAIL;
        }
        else
            inodeTable[inodeId].status=false;
    }
    return 0;
}

//IGNORING mode COMPLETELY :( theres just no mkdir version without it
extern "C" int mkdir(const char* name, mode_t mode){
    int inodeId = find_file(name);
    if(inodeId != INVALID_INODE){
        errno=EEXIST;
        return SYS_FAIL;
    }
    return create_file(name,S_IFDIR);
}

extern "C" int chdir(const char* path){
    if (strcmp(path,".")==0)
        return 0;
    
    if (strcmp(path,"..")==0) {
        currentDirId = inodeTable[currentDirId].parentId;
        remove_last_from_path();
        return 0;
    }

    if (strcmp(path,"/")==0) {
        currentDirId = 0;
        path_buffer[0] = '/';
        path_buffer[1] = '\0';
        return 0;
    }
    int inodeId = find_file(path);
    if (inodeId == INVALID_INODE){
        errno = ENOENT;
        return SYS_FAIL;
    }
    if (!S_ISDIR(inodeTable[inodeId].type)){
        errno = ENOTDIR;
        return SYS_FAIL;
    }
    currentDirId = inodeId;
    add_to_path(inodeTable[inodeId].name);
    return 0;
}


#include <stdio.h>

void list_current_dir(){
    int offset = 0;
    while (offset < inodeTable[currentDirId].fileSize) {
        int childId = *(int*)(inodeTable[currentDirId].getFileStart() + offset);
        if (inodeTable[childId].status)
            printf("%s\n",inodeTable[childId].name);
        offset += sizeof(int);
    }
}