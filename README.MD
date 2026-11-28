# mini-linux

**mini-linux** is a tiny, Linux-inspired OS running on a QEMU-emulated ARM device. 
The primary goal of this project is to create an operating system for a completely "naked" device - starting from the very first instruction that the CPU executes upon power-on.

<br>

## Emulating Real Hardware Behavior

When an emulator like QEMU loads an ELF file, it typically acts as a high-level loader: it reads the ELF header, locates the entry point, and automatically sets the CPU's instruction pointer to that address.

To achieve a more authentic hardware experience, mini-linux uses the **QEMU generic loader** instead. Its mechanism is deliberately simple - all it can do is load a chunk of data directly into a selected memory address, with no CPU pre-configuration. This ensures the system relies entirely on the hardware's native reset behavior to begin execution, just as a real device would.

### The "Ideal Bootloader" Abstraction

On physical hardware, OS code resides on non-volatile storage (a hard drive or flash chip) and the kernel is copied into RAM at boot time
(***except for XIP operating systems, where only the writable sections like `.data` must be loaded to RAM). While QEMU offers an option of emulating drives, the goal here was to implement a functional OS rather than model a specific storage pipeline.

Instead, the emulation command serves as an **ideal bootloader**: on every boot (`make run`), the binary is placed directly into RAM at a predefined address.

> **Note:** Because the system lives entirely in RAM, any filesystem state is volatile - it is initialized from scratch on every boot.

### Defining the Entry Point

For execution to begin correctly, the binary must be structured so that the very first instruction lands at the exact memory address the CPU accesses after a reset (the **Reset Vector**). This is achieved in two stages:

- **Linking:** The linker script places the startup assembly at the start of the binary image and sets the base address to match the reset vector.
- **Emulation:** The QEMU generic loader is pointed to that same address, so the binary lands precisely where the CPU expects it.

<br>

## Shell Interface

The shell is a minimalist reimplementation of Bash which supports:

- **I/O redirection:** `>`, `>>` (stdout), `2>`, `2>>` (stderr), `<` (stdin)
- **Utilities:** `cd`, `cat`, `mkdir`, `rm`, `ls` (no flags)

While inspired by Linux, mini-linux does not implement virtual memory or multitasking. As a result, unlike standard Bash, external commands are not executed as child processes - they run directly within the shell's execution context. They are still referred to as "external commands" to reflect their functional equivalence to their Bash counterparts.

<br>

## Implementation Details

mini-linux is emulated on **VersatilePB**, an ARM board with a reset vector at `0x0`. The C standard library is provided by Newlib, a lightweight C library designed for embedded systems, which requires implementing its syscall layer.

The filesystem is intentionally minimal: every file maps directly to a single inode, and all inodes are allocated at program startup. A fixed number of files (`NUM_FILES`) is distributed evenly across the memory region between `FILESTORAGE_BASE` and `FILESTORAGE_TOP`, and each inode contains a `refcount` field that determines whether the file actually exist or not.

The directory structure is simplistic as well - rather than using the `.` and `..` hard links found in traditional Unix-like systems, each inode holds a **parent directory pointer**. This means every file belongs to exactly one directory, and hard links are not supported (`refcount` is always `0` or `1`).
This simplification keeps the directory traversal logic compact while still preserving a Unix-compatible interface: the path resolver fully supports `.` and `..` expressions, so the directory structure appears identical to traditional Unix from the outside.
<br>

## How to Build

mini-linux is cross-compiled for ARM bare-metal targets. The Makefile is configured for **Debian/Ubuntu-based Linux** environments, including WSL2.

### Prerequisites

```bash
sudo apt install make
sudo apt install gcc-arm-none-eabi
sudo apt install qemu-system-arm
```

The second command installs the required compiler for this project, **GNU Arm Embedded Toolchain**, which integrates the Newlib C library.

### Makefile Targets

| Command       | Action                    |
|---------------|---------------------------|
| `make`        | Build the project         |
| `make run`    | Emulate in QEMU           |
| `make clean`  | Remove build artifacts    |
