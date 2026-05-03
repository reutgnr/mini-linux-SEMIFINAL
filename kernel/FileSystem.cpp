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


/*----------- Inode.cpp ----------------*/

void Inode::setNewFile(mode_t type, int major, int minor) {
    this->refcount = 1; // Mark as used
    this->type = type;
    this->fileSize = 0;
    this->major = major;
    this->minor = minor;
    this->parentId = currentDirId; // Crucial for 'chdir ..' to work
}

uint8_t* Inode::getFileStart(){
    return fileStart;
}
/*--------------------------------------*/

#include <unistd.h>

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

    currentDirId = ROOT_INODE;
    inodeTable[ROOT_INODE].setNewFile(S_IFDIR);

    inodeTable[STDIO_INODE].setNewFile(S_IFCHR, MAJOR_UART, 0);
    for (int i = 0; i < 3; i++) {
        openFiles[i].inodeId = STDIO_INODE;
        openFiles[i].flags = (i == 0) ? O_RDONLY : O_WRONLY;
        openFiles[i].currentOffset = 0;
    }
    openFiles[STDIN_FILENO].inodeId = STDIO_INODE;
    openFiles[STDIN_FILENO].flags = O_RDONLY;
    openFiles[STDOUT_FILENO].inodeId = STDIO_INODE;
    openFiles[STDOUT_FILENO].flags = O_WRONLY;
    openFiles[STDERR_FILENO].inodeId = STDIO_INODE;
    openFiles[STDERR_FILENO].flags = O_WRONLY;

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

int find_file(const char* path) {
    if (strcmp(path, ".") == 0) return currentDirId;
    if (strcmp(path, "..") == 0) return inodeTable[currentDirId].parentId;
    if (strcmp(path, "/") == 0) return ROOT_INODE;

    int offset = 0;
    Inode& dir = inodeTable[currentDirId];
    while (offset < dir.fileSize) {
        dirent* entry = (dirent*)(dir.getFileStart() + offset);
        if (strcmp(path, entry->name) == 0) {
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

extern "C" int _open(const char *path, int flags, ...) {
    if (path == nullptr) {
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

    int inodeId = find_file(path);

    // Handle O_CREAT flag
    if (inodeId == INVALID_INODE) {
        if (!(flags & O_CREAT)) {
            errno = ENOENT; // File does not exist and O_CREAT not specified
            return SYS_FAIL;
        }

        inodeId=create_file(path,S_IFREG);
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
extern "C" int _unlink(const char* path){
    int inodeId = find_file(path);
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
extern "C" int mkdir(const char* name, mode_t mode){
    int inodeId = find_file(name);
    if(inodeId != INVALID_INODE){
        errno=EEXIST;
        return SYS_FAIL;
    }
    return create_file(name,S_IFDIR);
}

extern "C" int chdir(const char* path){
    int inodeId = find_file(path);
    if (inodeId == INVALID_INODE) {
        errno = ENOENT;
        return SYS_FAIL;
    }

    if (!S_ISDIR(inodeTable[inodeId].type)) {
        errno = ENOTDIR;
        return SYS_FAIL;
    }

    // Now simply handle the path string side-effects
    if (strcmp(path, "..") == 0) {
        remove_last_from_path();
    } 
    else if (strcmp(path, "/") == 0) {
        path_buffer[0] = '/';
        path_buffer[1] = '\0';
    } 
    else if (strcmp(path, ".") != 0) {
        add_to_path(path);
    }

    currentDirId = inodeId; // Works for ALL cases now!
    return 0;
}