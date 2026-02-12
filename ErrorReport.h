#pragma once

void report_system_error(const char* command, const char* operand, int err_code);
void report_shell_error(const char* command, const char* operand, int err_code);