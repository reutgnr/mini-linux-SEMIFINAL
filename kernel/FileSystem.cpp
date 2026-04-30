#include "FileSystem.h"
#include "Inode.h"

#include <string.h>
#include <errno.h>
#include <fcntl.h>      //declaration of open (and also all the O_ flags lol)

unsigned int FILE_MAXSIZE;
Inode inodeTable[NUM_FILES];     //COMPLETLAY uninitialized
OpenFile openFiles[MAX_FD];

static int currentDirId;        // cwd
static char path_buffer[MAX_PATH];    // NOT THE ONE IN Bash.cpp! this is possible because static --> INTERNAL LINKAGE

void init_filesystem() {
    path_buffer[0] = '/';
    path_buffer[1] = '\0';

    FILE_MAXSIZE = (FILESTORAGE_TOP - FILESTORAGE_BASE)/NUM_FILES;
    uint8_t* current_storage = FILESTORAGE_BASE;

    //initialize all file entries
    for (auto & inode : inodeTable) {
        inode.fileStart = current_storage;  //fileStart is visible in this function because it's a friend function!!
        inode.refcount = 0;
        current_storage += FILE_MAXSIZE;
    }

    currentDirId = 0;                       //THIS IS MY ROOT DIRECTORY
    inodeTable[0].setNewFile(S_IFDIR);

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

void add_to_parent(int inodeId, const char* name) {
    Inode& dir = inodeTable[currentDirId];
    dirent* entry = (dirent*)(dir.getFileStart() + dir.fileSize);
    
    entry->inodeId = inodeId;
    strncpy(entry->name, name, MAX_NAME - 1);
    entry->name[MAX_NAME - 1] = '\0';
    
    dir.fileSize += sizeof(dirent);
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
    Inode& dir = inodeTable[currentDirId];
    while (offset < dir.fileSize) {
        dirent* entry = (dirent*)(dir.getFileStart() + offset);
        if (strcmp(name, entry->name) == 0) {
            return entry->inodeId;
        }
        offset += sizeof(dirent);
    }
    return INVALID_INODE;
}

int create_file(const char* name, mode_t type) {
    for (int i = 0; i < NUM_FILES; i++) {
        if (inodeTable[i].refcount == 0) { // Using refcount or a status bool to find free inode
            inodeTable[i].setNewFile(type); 
            add_to_parent(i, name); // Directory now holds the name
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
        if ((flags & O_TRUNC) || !((flags & O_ACCMODE) == O_RDONLY)) {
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

//i dont allow unlinking a directory sorryy (cause its rm -r and im too lazy to implement flags)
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
            inodeTable[inodeId].refcount--;
    }
    return 0;
}

//IGNORING mode COMPLETELY :( theres just no mkdir version without it
extern "C" int _mkdir(const char* name, mode_t mode){
    int inodeId = find_file(name);
    if(inodeId != INVALID_INODE){
        errno=EEXIST;
        return SYS_FAIL;
    }
    return create_file(name,S_IFDIR);
}

extern "C" int _chdir(const char* path){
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
        if (inodeTable[childId].refcount)
            printf("%s\n",inodeTable[childId].name);
        offset += sizeof(int);
    }
}