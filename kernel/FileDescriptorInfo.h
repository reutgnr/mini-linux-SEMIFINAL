#pragma once

struct FileDescriptorInfo {
    int inodeId;
    int currentOffset;      //current read/write position for this open instance
    int flags;              //stores open() argument flags
};
