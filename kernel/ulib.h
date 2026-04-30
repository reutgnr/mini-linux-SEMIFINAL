// declarations needed by the user programs that are NOT in newlib headers
// it's bad that it's not via syscalls, NEED TO FIX DAT

void list_current_dir(); // implementation in FileSystem.cpp
// need to provide this function because my simplified directory structure is not compatible with <dirent.h>.

#include <dirent.h>