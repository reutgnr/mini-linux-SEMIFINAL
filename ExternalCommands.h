#pragma once

#include "include/fs_types.h"

void execute_external_command(int argc, char argv[][MAX_NAME]);
//yes only this, not the commands functions themselves :D they are only used to IMPLEMENT this func