#include "ShellConstants.h"
#include "include/fs_types.h"
#include "ErrorReport.h"

#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>     //for about all syscalls apart from open!!
#include <fcntl.h>
#include <sys/stat.h>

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
void cmd_cat(int argc, char argv[][MAX_NAME]) {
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

void cmd_rm(int argc, char argv[][MAX_NAME]) {
    if (argc == 1) {
        fprintf(stderr, "%s: missing operand\n", argv[0]); //directly print this specific error
        return;
    }
    for (int i = 1; i < argc; ++i) {
        if (unlink(argv[i])  == SYS_FAIL)
            report_system_error(argv[0], argv[i], errno);    
    }
}

void cmd_mkdir(int argc, char argv[][MAX_NAME]) {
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

void list_single_path(const char* path, bool show_header) {
    int fd = open(path, O_RDONLY);
    if (fd == SYS_FAIL) {
        report_system_error("ls", path, errno);
        return;
    }

    struct stat st;
    if (fstat(fd, &st) == SYS_FAIL) {
        report_system_error("ls", path, errno);
        close(fd);
        return;
    }

    // If it's a file, just print its name (standard ls behavior)
    if (!S_ISDIR(st.st_mode)) {
        printf("%s\n", path);
        close(fd);
        return;
    }

    if (show_header) printf("%s:\n", path);

    dirent entry;
    bool printed = false;
    // This reads the actual 'dirent' structs you write in add_to_dir[cite: 2, 3]
    while (read(fd, &entry, sizeof(dirent)) == sizeof(dirent)) {
        if (entry.name[0] == '\0') continue;
        
        printf("%s  ", entry.name);
        printed = true;
    }
    
    if (printed) printf("\n");
    close(fd);
}

void cmd_ls(int argc, char argv[][MAX_NAME]) {
    if (argc == 1) {
        // Default to current directory[cite: 11]
        list_single_path(".", false);
    } else {
        for (int i = 1; i < argc; ++i) {
            // Print headers if there are multiple arguments
            list_single_path(argv[i], argc > 2);
            if (argc > 2 && i < argc - 1) printf("\n");
        }
    }
}
/* VERSION FOR REAL LINUX KERNEL, arm-none-eabi DOESNT EVEN SUPPLY ALL HEADERS
void ls() {
    DIR *dir;
    dirent *entry;

    // Open current directory "."
    if ((dir = opendir(".")) == NULL) {
        report_system_error("ls", ".", errno);
        return;
    }

    // Iterate through entries
    while ((entry = readdir(dir)) != NULL) {
        // Real bash 'ls' hides files starting with '.' by default
        if (entry->d_name[0] == '.') {
            continue;
        }
        printf("%s  ", entry->d_name);
    }
    printf("\n");
    closedir(dir);
}
*/
void execute_external_command(int argc, char argv[][MAX_NAME]) {
    if (strcmp(argv[0], "cat") == 0)
        cmd_cat(argc,argv);
    else if (strcmp(argv[0], "rm") == 0)
        cmd_rm(argc,argv);
    else if (strcmp(argv[0], "mkdir") == 0)
        cmd_mkdir(argc,argv);
    else if (strcmp(argv[0], "ls") == 0)
        cmd_ls(argc,argv);
    else
        fprintf(stderr,"%s: command not found\n", argv[0]);
}