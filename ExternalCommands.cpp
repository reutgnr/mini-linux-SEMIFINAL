#include "ShellConstants.h"
#include "ErrorReport.h"

#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>     //for about all syscalls apart from open!!
#include <fcntl.h>
#include <sys/stat.h>

#include "kernel/ulib.h"

//static int argc;
//static char (*argv)[MAX_NAME];  //fucking crazy, this works, but "char argv[][MAX_NAME]" will FAIL in "argv = command_argv"
//this is just because [] can only work as a CONST pointer. :)
//for the function argument "char command_argv[][MAX_NAME]" is fine because we DONT CHANGE this pointer :D

int cat_from_file(int fd, char* buf){
    struct stat st;
    if (fstat(fd, &st) == SYS_FAIL)
        return -1; 
    if (S_ISDIR(st.st_mode)){
        errno = EISDIR;     // S_ISDIR is just a macro, doesn't set errno
        return -1;
    }

    int bytes_read;
    while ((bytes_read = read(fd, buf, MAX_LINE)) > 0) //cant read more than the fuckin buffer SIZE
        write(1, buf, bytes_read); //write to stdout (fd=1)
    //read returns SYS_FAIL = -1 if had a problem in reading, otherwise returns the number of bytes it reads.
    //namely if reading succeeds - because the loop is while bytes_read > 0, it will end exactly at bytes_read=0

    return bytes_read;
}
void cat(int argc, char argv[][MAX_NAME]) {
    char temp_buffer[MAX_LINE];

    if (argc > 1) { //cat with file arguments (e.g., cat file1 file2)
        for (int i = 1; i < argc; ++i) {
            int temp_fd = open(argv[i], O_RDONLY);
            if (temp_fd == SYS_FAIL) {
                report_system_error(argv[0], argv[i], errno);
                continue;
            }
            if (cat_from_file(temp_fd, temp_buffer) == -1)
                report_system_error(argv[0], argv[i], errno);
            close(temp_fd);
        }
    }
    else { //cat with input redirection (e.g., cat <file) or interactive cat (no arguments, no input redirection)
        if (cat_from_file(0, temp_buffer) == -1)
            report_system_error(argv[0], "-", errno);    //the "-" is what actually appears in real bash for this case lol. 
            //which makes sense: there is no standard way to recover a file name from the file descriptor (because there could be MORE THAN ONE NAME for the file - HARD LINKS!)
    }
}

void rm(int argc, char argv[][MAX_NAME]) {
    if (argc == 1) {
        fprintf(stderr, "%s: missing operand\n", argv[0]); //directly print this specific error
        return;
    }
    for (int i = 1; i < argc; ++i) {
        if (unlink(argv[i])  == SYS_FAIL)
            report_system_error(argv[0], argv[i], errno);    
    }
}

void mkdir(int argc, char argv[][MAX_NAME]) {
    if (argc < 2) {
        fprintf(stderr, "%s: missing operand\n", argv[0]);
        return;
    }
    for (int i = 1; i < argc; ++i) {
        mode_t mode = S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH;  //we wont actually USE it lol gonna ignore it :')
        if (mkdir(argv[i], mode) == SYS_FAIL) {
            report_system_error(argv[0], argv[i], errno);
        }
    }
}

void execute_external_command(int argc, char argv[][MAX_NAME]) {
    if (strcmp(argv[0], "cat") == 0)
        cat(argc,argv);
    else if (strcmp(argv[0], "rm") == 0)
        rm(argc,argv);
    else if (strcmp(argv[0], "mkdir") == 0)
        mkdir(argc,argv);
    else if (strcmp(argv[0], "ls") == 0)
        list_current_dir();
    else
        fprintf(stderr,"%s: command not found\n", argv[0]);
}