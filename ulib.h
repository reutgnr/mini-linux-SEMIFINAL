// a header that needs to provide the exact same dirent structure defined in the kernel

struct dirent
{
    int inodeId;
    char name[MAX_NAME];
};