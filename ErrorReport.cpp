#include <stdio.h> // For fprintf, stderr
#include <string.h>   // For strerror

void report_system_error(const char* command, const char* operand, int err_code) {
    if(command)
        fprintf(stderr, "%s: ", command);
    if(operand)
        fprintf(stderr, "%s: ", operand);

    //print the specific error message based on err_code
    fprintf(stderr, "%s\n", strerror(err_code));
}

void report_shell_error(const char* command, const char* operand, int err_code) {
    fprintf(stderr, "-bash: ");
    report_system_error(command, operand, err_code);
}