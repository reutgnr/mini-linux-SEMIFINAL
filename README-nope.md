**mini-linux** is a tiny, linux-inspired OS running on a QEMU-emulated ARM device. 
The primary goal of this project is to create an operating system for a completely "naked" device, starting from the absolute first instruction that the CPU executes upon power-on. 

## Emulating Real Hardware Behavior

Typically, when an emulator like QEMU loads an ELF file, it acts as a high-level loader: it reads the ELF header, finds the entry point, and automatically sets the CPU's instruction pointer to that address.

To achieve a more authentic hardware experience I use the **QEMU generic loader**. Its mechanism is much simpler: all it can do is load a chunk of data directly into a selected memory address. This tool ensures that QEMU doesn't "help" the OS by pre-configuring the CPU state, so the system relies entirely on the hardware's native reset behavior to begin execution.

### The "Ideal Bootloader" Abstraction
In physical devices, the OS code resides on some sort of non-volatile storage like a hard drive or a chip, and at least part of it (sections that are not read-only, like .data) must be loaded to RAM upon booting. While QEMU does offer the option of adding hard drives, my goal in this project was to implement a functional OS, not to experiment with QEMU features (I approached this project with no prior experience in QEMU). So instead of implementing a full loading pipeline I use the emulation command as an "ideal bootloader" - on every boot ("make run") the binary is placed directly into RAM at a predefined address.

> **Note:** Since the system resides entirely in RAM, any filesystem implemented is volatile - initialized from scratch on every boot.

### Defining the Entry Point
For the CPU to execute the code, the binary must be structured such that the first instruction resides at the exact memory location the CPU accesses after a reset (the **Reset Vector**). This alignment depends on 2 stages - 
* Linking: The linker script places the startup assembly at the very beginning of the binary image, and defines the base address - where the code expects to reside - to be the reset vector address.
* Emulation: The generic loader is pointed to that same address.

## Interface

The shell is a minimalistic version of bash that contains:

* command parser - >,>> output redirections, 2>,2>> error redirections, < input redirection.
* no-flag versions of the following commands: cd, cat, mkdir, rm, ls.

While inspired by Linux, this OS is significantly more compact and does not implement virtual memory or multitasking. Consequently, unlike standard Bash, the mini-linux shell does not execute external commands as separate processes. (I still refer to them as "external commands" to emphasize that they imitate bash commands in functionality.)


IMPORTANT: IMPLEMENT PATHES, AND REAL ls - WITH ARGUMENTS!

## Implementation Details

mini-linux is emulated on VersatilePB, which is an ARM board with reset vector=`0x0`. (do you have anything to add here?? feels too short)

The file system is extremely simplified: every file corresponds to a single inode, and both are created right at the start of the program.
The fixed amount of files `NUM_FILES` is split equally in the memory space between `FILESTORAGE_BASE` and `FILESTORAGE_TOP`, and every inode contains a `refcount` that determines if the file actually exist or not.

The directory structure is simplistic as well - I chose to include a **directory parent pointer** in the inode instead of the `.`, `..` hard links used in traditional Unix-like systems. This means every file belongs to exactly one directory, and hard links are not supported (`refcount` is always either `0` or `1`). 

## How to Build

This project is cross-compiled for ARM bare-metal targets. The provided Makefile is configured for Debian/Ubuntu-based Linux environments (including WSL2), and requires the following prerequisites:

    sudo apt install make
    sudo apt install gcc-arm-none-eabi
    sudo apt install qemu-system-arm

Afterwards, use these commands for building, emulating, cleaning respectively:

    make
    make run
    make clean
