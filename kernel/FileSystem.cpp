#include "FileSystem.h"
#include "../include/fs_types.h"

#include <string.h>
#include <errno.h>
#include <fcntl.h>      //declaration of open (and also all the O_ flags lol)
#include <unistd.h>     //for init_filesystem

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

    currentDirId = ROOT_INODE;
    inodeTable[ROOT_INODE].setNewFile(S_IFDIR);
    inodeTable[ROOT_INODE].parentId = ROOT_INODE;

    inodeTable[STDIO_INODE].setNewFile(S_IFCHR, MAJOR_UART);
    // I DONT SET parentId FOR THE CHARACTER DEVICES LOL 
    // because i have no reason to create a dev directory. i have only one device (the console = standard io) and it exists as fds from the start.
    
    for (int i = 0; i < 3; i++)
        openFiles[i].inodeId = STDIO_INODE;
    openFiles[STDIN_FILENO].flags = O_RDONLY;
    openFiles[STDOUT_FILENO].flags = O_WRONLY;
    openFiles[STDERR_FILENO].flags = O_WRONLY;

    for (int i=3; i<MAX_FD; i++)
        openFiles[i].inodeId = INVALID_INODE;
}

int dirlookup(int dirId, const char* name) {
    if (strcmp(name, ".") == 0)  return dirId;
    if (strcmp(name, "..") == 0) return inodeTable[dirId].parentId;

    Inode& dir = inodeTable[dirId];
    int offset = 0;
    while (offset < dir.fileSize) {
        dirent* entry = (dirent*)(dir.getFileStart() + offset);
        if (strcmp(entry->name, name) == 0)
            return entry->inodeId;
        offset += sizeof(dirent);
    }
    return INVALID_INODE;
}

static const char* skipelem(const char* path, char* name) {
    while (*path == '/') path++;
    if (*path == '\0') return nullptr;

    const char* const name_start = path;
    while (*path != '/' && *path != '\0') path++;

    int len = path - name_start;
    if (len >= MAX_NAME) len = MAX_NAME - 1;
    memcpy(name, name_start, len);
    name[len] = '\0';

    while (*path == '/') path++;    // MUST USE because the check is *path == '\0'
    return path;
}

static int namex(const char* path, char* name, bool look_for_parent) {
    int inodeId = (*path == '/') ? ROOT_INODE : currentDirId;

    while ((path = skipelem(path, name)) != nullptr) {
        // Check if the current 'inodeId' is a directory before looking inside it
        if (!S_ISDIR(inodeTable[inodeId].type)) {
            errno = ENOTDIR;                //thats an URGENT error, path is wrong, make sure not to override this error
            return INVALID_INODE;
        }

        if (look_for_parent && *path == '\0') {
            // Found the parent. 'name' holds the final component.
            return inodeId;
        }

        inodeId = dirlookup(inodeId, name);
        if (inodeId == INVALID_INODE) {
            errno = ENOENT;
            return INVALID_INODE;
        }
    }
    
    return inodeId;
}

//CAN ONLY FIND EXISTING FILEEEE we cant create files like this.
int find_inode(const char* path, char* name) {
    return namex(path, name, false);
}

//WORKS WHEN PARENT EXISTS BUT CHILD STILL DOESNNN
int find_parent_inode(const char* path, char* child_name) {
    return namex(path, child_name, true);
}


void add_to_dir(int dirId, const char* name, int inodeId) {
    Inode& dir = inodeTable[dirId];
    dirent* entry = (dirent*)(dir.getFileStart() + dir.fileSize);
    strncpy(entry->name, name, MAX_NAME - 1);
    entry->name[MAX_NAME - 1] = '\0';
    entry->inodeId = inodeId;
    dir.fileSize += sizeof(dirent);
}

int create_file(const char* path, mode_t type) {
    char name[MAX_NAME];
    int parentId = find_parent_inode(path, name);   // walk to parent
    if (parentId == INVALID_INODE) 
        return INVALID_INODE;
    
    //HERE?? YEA:DD
    size_t len = strlen(path);
    if (len > 0 && path[len - 1] == '/' && !S_ISDIR(type)) {
        errno = EISDIR; // path ending in / always implies its a path to a directory.
        return INVALID_INODE;
    }

    for (int i = 0; i < NUM_FILES; i++) {
        if (inodeTable[i].refcount == 0) {
            inodeTable[i].setNewFile(type);
            inodeTable[i].parentId = parentId;   // set parent correctly
            add_to_dir(parentId, name, i);
            return i;
        }
    }
    errno = ENOSPC;
    return INVALID_INODE;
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

    char buf[MAX_NAME];
    int inodeId = find_inode(path, buf);

    // Handle O_CREAT flag
    if (inodeId == INVALID_INODE) {
        if (errno != ENOENT)
            return SYS_FAIL;
        
        // now the case is ENOENT
        if (!(flags & O_CREAT))
            return SYS_FAIL;

        // HERE?? but this only handles REGULAR FILES, not any non-directory............
        /*
        if (path[strlen(path)-1] == '/'){
            errno = EISDIR;
            return SYS_FAIL;
        }
        */

        inodeId = create_file(path, S_IFREG);
        if (inodeId == INVALID_INODE)
            return SYS_FAIL;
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

extern "C" int _unlink(const char* path) {
    char name[MAX_NAME];
    int targetId = find_inode(path, name);
    if (targetId == INVALID_INODE)
        return SYS_FAIL;

    if (S_ISDIR(inodeTable[targetId].type)) {
        errno = EISDIR;
        return SYS_FAIL;
    }
    
    int parentId = inodeTable[targetId].parentId;
    
    Inode& parent = inodeTable[parentId];
    int offset = 0;
    while (offset < parent.fileSize) {
        dirent* entry = (dirent*)(parent.getFileStart() + offset);
        if (strcmp(entry->name, name) == 0) {
            int targetId = entry->inodeId;
            
            if (S_ISDIR(inodeTable[targetId].type)) {
                errno = EISDIR; // Cannot unlink a directory with this syscall
                return SYS_FAIL;
            }

            // Move the last entry into this slot to keep memory contiguous
            dirent* last_entry = (dirent*)(parent.getFileStart() + parent.fileSize - sizeof(dirent));
            *entry = *last_entry;
            
            parent.fileSize -= sizeof(dirent);
            inodeTable[targetId].refcount = 0; // Free the inode for reuse
            return SYS_SUCCESS;
        }
        offset += sizeof(dirent);
    }
    
    errno = ENOENT;     // should NEVER reach this case because the showed target EXISTS and only then we retrieved the parent
    return SYS_FAIL;
}

//IGNORING mode COMPLETELY :( theres just no mkdir version without it
extern "C" int mkdir(const char* path, mode_t mode){
    char buf[MAX_NAME];
    int inodeId = find_inode(path, buf);
    if(inodeId != INVALID_INODE){
        errno = EEXIST;
        return SYS_FAIL;
    }
    return (create_file(path ,S_IFDIR) == INVALID_INODE)? SYS_FAIL : SYS_SUCCESS;
}

static void rebuild_path_buffer() {
    // walk parentId chain from currentDirId to root, build path
    int ids[64]; 
    int depth = 0;
    int cur = currentDirId;
    while (cur != ROOT_INODE) {
        ids[depth++] = cur;
        cur = inodeTable[cur].parentId;
    }
    path_buffer[0] = '/'; path_buffer[1] = '\0';
    for (int i = depth - 1; i >= 0; i--) {
        // find this id's name in its parent
        int parentId = inodeTable[ids[i]].parentId;
        Inode& parent = inodeTable[parentId];
        int offset = 0;
        while (offset < parent.fileSize) {
            dirent* e = (dirent*)(parent.getFileStart() + offset);
            if (e->inodeId == ids[i]) {
                if (strlen(path_buffer) > 1) 
                    strcat(path_buffer, "/");
                strcat(path_buffer, e->name);
                break;
            }
            offset += sizeof(dirent);
        }
    }
}

extern "C" int chdir(const char* path) {
    char buf[MAX_NAME];
    int inodeId = find_inode(path, buf);
    if (inodeId == INVALID_INODE)
        return SYS_FAIL; 
    
    if (!S_ISDIR(inodeTable[inodeId].type)){ 
        errno = ENOTDIR; 
        return SYS_FAIL; 
    }
    currentDirId = inodeId;
    rebuild_path_buffer();
    return SYS_SUCCESS;
}