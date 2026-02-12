#include "Inode.h"
#include "uart.h"
#include "FileSystem.h"

#include <string.h>
#include <errno.h>
#include <fcntl.h>

// these are the syscalls that dont modify the file system (dont need access to current dir). 

bool is_fd_active(int fd){
    if (fd < 0 || fd >= MAX_FD)
        return false;
    return openFiles[fd].inodeId != INVALID_INODE;
}

extern "C" int _close(int fd) {
    if (!is_fd_active(fd)) {
        errno = EBADF;
        return SYS_FAIL;
    }

    openFiles[fd].inodeId = INVALID_INODE;
    return 0;
}

extern "C" int dup2(int oldfd, int newfd){
    // Find a free file descriptor slot
    if (!is_fd_active(oldfd)) {
        errno = EBADF;
        return SYS_FAIL;
    }

    //theres no actual "closing" of newfd lol, just redirecting it. 
    //thats why no error is reported if newfd was already closed (close() WILL report error for that)
    if (newfd < 0 || newfd >= MAX_FD){
        errno = EBADF;
        return SYS_FAIL;
    }

    openFiles[newfd].inodeId=openFiles[oldfd].inodeId;
    openFiles[newfd].flags=openFiles[oldfd].flags;
    openFiles[newfd].currentOffset=openFiles[oldfd].currentOffset;

    return newfd;
}
extern "C" int dup(int oldfd){
    int newfd = -1;
    for (int i = 0; i < MAX_FD; ++i) {
        if (openFiles[i].inodeId == INVALID_INODE) {
            newfd = i;
            break;
        }
    }

    if (newfd == -1) {
        errno = EMFILE; // Too many open files
        return SYS_FAIL;
    }

    return dup2(oldfd,newfd);
}

extern "C" int _write(int fd, const char *buf, int len) { 
    if (buf == nullptr || len < 1) {
        errno = EINVAL; 
        return SYS_FAIL;
    }
    if (!is_fd_active(fd) || openFiles[fd].flags == O_RDONLY) {
        errno = EBADF;
        return SYS_FAIL;
    }

    if (openFiles[fd].inodeId == STDOUT_ID || openFiles[fd].inodeId == STDERR_ID) {
        // stdout or stderr
        // this DOES assume that the call was used CORRECTLY and buf does contain at least len char before zero terminator
        for(int i = 0; i < len; i++)
            write_char_uart(buf[i]);
        return len;
    }

    //regular files (not uart):

    Inode& inode = inodeTable[openFiles[fd].inodeId];
    unsigned int available_storage_space = FILE_MAXSIZE - openFiles[fd].currentOffset;
    int bytes_to_write = (len < available_storage_space) ? len : available_storage_space;

    uint8_t* write_pos = inode.getFileStart() + openFiles[fd].currentOffset;
    for (int i = 0; i < bytes_to_write; i++) 
        write_pos[i] = buf[i];

    // Update current offset
    openFiles[fd].currentOffset += bytes_to_write;

    // Update file size if current write extended beyond the previous file size
    if (openFiles[fd].currentOffset > inode.fileSize)
        inode.fileSize = openFiles[fd].currentOffset;

    return bytes_to_write;
}

extern "C" int _read(int fd, char *buf, int len) {
    if (buf == nullptr || len < 1) {
        errno = EINVAL; // Invalid arguments
        return SYS_FAIL;
    }
    if (!is_fd_active(fd) || openFiles[fd].flags == O_WRONLY) {
        errno = EBADF;
        return SYS_FAIL;
    }

    if (openFiles[fd].inodeId == STDIN_ID){
        int bytes_read = 0;          
        while (true) {
            char c = read_char_uart();
            if(c=='\r' || c=='\n' || c==4) {
                if ((c=='\r' || c=='\n') && bytes_read < len) {
                    write_char_uart('\n');      //thats the duckass echoing :))))))))))
                    buf[bytes_read++] = '\n';
                }
                return bytes_read;              
                //when right after flush it DOES differentiate between ctrl+D and newline by the RETURN VALUE... newline will retun 1, and ctrl+D 0!!!!
                //to sum up ONLY A ctrl+D AFTER ANY FLUSH WILL GET _read (and its wrapper read()) TO RETURN 0
            }
            if ((c == '\b' || c == 127) && bytes_read > 0) {
                bytes_read--;
                write_char_uart('\b');
                write_char_uart(' ');
                write_char_uart('\b');
            }
            else if (bytes_read < len && c >= 32 && c < 127) {
                write_char_uart(c);
                buf[bytes_read++] = c;
            }
        }
    }

    //regular files (not uart):

    Inode& inode = inodeTable[openFiles[fd].inodeId];
    int bytes_left_in_file = inode.fileSize - openFiles[fd].currentOffset;
    int bytes_to_read = (len < bytes_left_in_file) ? len : bytes_left_in_file;

    uint8_t* read_pos = inode.getFileStart() + openFiles[fd].currentOffset;
    for (int i = 0; i < bytes_to_read; i++)
        buf[i] = read_pos[i];

    openFiles[fd].currentOffset += bytes_to_read;
    return bytes_to_read;
}

extern "C" int _fstat(int fd, struct stat *st) {
    if (!is_fd_active(fd)) {
        errno = EBADF;
        return SYS_FAIL;
    }

    memset(st, 0, sizeof(struct stat));

    int inodeId = openFiles[fd].inodeId;
    if (inodeId >= NUM_FILES) //STDIN_ID, STDOUT_ID, STDERR_ID
        st->st_mode = S_IFCHR;
    else {
        st->st_mode = inodeTable[inodeId].type;
        if (S_ISREG(st->st_mode)) // Only regular files have a size
            st->st_size = inodeTable[inodeId].fileSize;
    }
    return 0;
}

//FROM NOW ON: printf/fptintf recursively reference to them, but not depend on their behavior
//namely FUNCTION FROM NOW ON ARE NOT NEEDED FOR MY SYSTEM AT ALL (in a sense that a trivial implementation is enough)
//and to prove it here are some stupid ass implementations. (below are the real ones.)

extern "C" void* _sbrk(int incr) {
    return nullptr;
}
extern "C" int _isatty(int fd) {
    return false;
}

extern "C" int _lseek(int fd, int ptr, int dir) {
    return -55;
}

extern "C" int _getpid() {
    return -666;
}

extern "C" int _kill(int pid, int sig) {
    return 4;
}

extern "C" void _exit(int status) {}

/*
#include <stdio.h>

extern "C" void* _sbrk(int incr) {
    return nullptr;
}

extern "C" int _isatty(int fd) {
    if (!is_fd_active(fd))
        return false; // Return false if not a valid FD or not a TTY
    return openFiles[fd].inodeId > NUM_FILES;
}

extern "C" int _lseek(int fd, int ptr, int dir) {
    if (!is_fd_active(fd)) {
        errno = EBADF;
        return SYS_FAIL;
    }

    Inode& inode = inodeTable[openFiles[fd].inodeId];
    switch(dir) {
        case SEEK_SET:
            openFiles[fd].currentOffset = ptr;
        break;
        case SEEK_CUR:
            openFiles[fd].currentOffset += ptr;
        break;
        case SEEK_END:
            openFiles[fd].currentOffset = inode.fileSize + ptr;
        break;
        default:
            errno = EINVAL;
            return SYS_FAIL;
    }
    
    if (openFiles[fd].currentOffset < 0 || openFiles[fd].currentOffset > inode.fileSize) {
        errno = EINVAL;
        return SYS_FAIL;
    }

    return openFiles[fd].currentOffset;
}

//multi-processes syscalls. not supported in this system!
extern "C" int _getpid() {
    // In a single-process bare-metal system, a dummy PID is common.
    return 1; 
}

extern "C" int _kill(int pid, int sig) {
    errno = ENOSYS;
    return SYS_FAIL;
}

extern "C" void _exit(int status) {
    (void)status;
    while(1);
}
*/