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
LINKER_SCRIPT = versatilepb.ld

KERNEL_DIR = kernel
CPP_SOURCES = $(wildcard *.cpp $(KERNEL_DIR)/*.cpp)
ASM_SOURCES = $(wildcard $(KERNEL_DIR)/*.S)

CPP_OBJECTS = $(patsubst %.cpp,%.o,$(CPP_SOURCES))
ASM_OBJECTS = $(patsubst %.S,%.o,$(ASM_SOURCES))

# ================================================================
# Targets
# ================================================================

all: $(OUTFILE).bin
	@echo "--- Build complete ---"

run: 
	@echo "--- Running $(OUTFILE).bin using QEMU TOOL=generic loader ---"
	qemu-system-arm -M versatilepb -nographic -serial mon:stdio \
		-device loader,file=$(OUTFILE).bin,addr=0x0 2>/dev/null
clean:
	@echo "--- Cleaning up build artifacts ---"
	@rm -f $(OUTFILE).bin $(CPP_OBJECTS) $(ASM_OBJECTS)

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

$(OUTFILE).bin: $(CPP_OBJECTS) $(ASM_OBJECTS)
	@echo "--- Generating $(OUTFILE).bin: ---"
	$(CXX) $(CXXFLAGS) -T $(LINKER_SCRIPT) $(CPP_OBJECTS) $(ASM_OBJECTS) -o $(OUTFILE).elf $(LDLIBS)
	$(OBJCOPY) -O binary $(OUTFILE).elf $@
	rm -f $(OUTFILE).elf

# ================================================================

.PHONY: all run clean check_linker removal build_with_current_linker
