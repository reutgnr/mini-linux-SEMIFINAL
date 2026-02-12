# ================================================================
# Tools & flags
# ================================================================

OUTFILE = mini-linux
TOOLCHAIN = arm-none-eabi

AS = $(TOOLCHAIN)-as
CXX = $(TOOLCHAIN)-g++
OBJCOPY = $(TOOLCHAIN)-objcopy

CXXFLAGS = -ffreestanding -nostdlib -fno-exceptions -fno-rtti
LDLIBS = -Wl,--start-group -lgcc -lc -Wl,--end-group

KERNEL_DIR = kernel
CPP_SOURCES = $(wildcard *.cpp $(KERNEL_DIR)/*.cpp)
ASM_SOURCES = $(wildcard $(KERNEL_DIR)/*.S)

CPP_OBJECTS = $(patsubst %.cpp,%.o,$(CPP_SOURCES))
ASM_OBJECTS = $(patsubst %.S,%.o,$(ASM_SOURCES))

# ================================================================
# Targets
# ================================================================

# Build both ELF and BIN using the chosen LINKER_SCRIPT
all: check_linker removal build_with_current_linker
	@echo "--- Build complete (LINKER_SCRIPT=$(LINKER_SCRIPT)) ---"

check_linker:
ifeq ($(wildcard $(LINKER_SCRIPT)),)
	$(error LINKER_SCRIPT "$(LINKER_SCRIPT)" does not exist)
else ifneq ($(suffix $(LINKER_SCRIPT)),.ld)
	$(error LINKER_SCRIPT must end in .ld)
endif

removal:
	rm -f $(OUTFILE).elf $(OUTFILE).bin

build_with_current_linker: $(OUTFILE).elf $(OUTFILE).bin

run: 
ifeq ($(FORMAT),bin)
	@echo "--- Running $(OUTFILE).$(FORMAT) using QEMU TOOL=generic loader ---"
	qemu-system-arm -M versatilepb -nographic -serial mon:stdio \
		-device loader,file=$(OUTFILE).$(FORMAT),addr=0x0 2>/dev/null
else ifeq ($(FORMAT),elf)
	@echo "--- Running $(OUTFILE).$(FORMAT) using QEMU TOOL=kernel ---"
	qemu-system-arm -M versatilepb -nographic -serial mon:stdio \
		-kernel $(OUTFILE).$(FORMAT) 2>/dev/null
else
	$(error Invalid FORMAT. Use bin or elf)
endif

clean:
	@echo "--- Cleaning up build artifacts ---"
	@rm -f $(OUTFILE).elf $(OUTFILE).bin $(CPP_OBJECTS) $(ASM_OBJECTS)

# ================================================================
# Build rules
# ================================================================

# Compile C++ files (ITS NOT CONNECTED TO ANY DIRECTORY AT ALL!!)
# % is just a pattern, when it sees %.o file from the list CPP_OBJECTS form example, it goes and searches for %.c where % is the same exact path.
%.o: %.cpp
	@echo "--- Compiling $< ---"
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# Assemble .S files
%.o: %.S
	@echo "--- Assembling $< ---"
	@$(AS) -c $< -o $@

# Link ELF
$(OUTFILE).elf: $(CPP_OBJECTS) $(ASM_OBJECTS) $(LINKER_SCRIPT)
	@echo "--- Linking $(OUTFILE).elf: ---"
	$(CXX) $(CXXFLAGS) -T $(LINKER_SCRIPT) $(CPP_OBJECTS) $(ASM_OBJECTS) -o $@ $(LDLIBS)

# Convert ELF → BIN
$(OUTFILE).bin: $(OUTFILE).elf
	@echo "--- Generating $(OUTFILE).bin: ---"
	$(OBJCOPY) -O binary $< $@

# ================================================================

.PHONY: all run clean check_linker removal build_with_current_linker
