INCLUDES = -I../../../include
TARGET = USBCORE.SYS
SRC = UsbCore.cpp \
		UsbHost.cpp \
		UsbRequests.cpp \
		Endpoints.cpp \
		Devices.cpp \
		Pipes.cpp \
		Memory.cpp \
		Descriptors.cpp \
		UsbMassStorage.cpp \
		Commands/Control.cpp \
		Commands/ControlStart.cpp \
		Commands/ControlEnd.cpp \
		Commands/CommandEngine.cpp 

CC = x86_64-w64-mingw32-g++
CFLAGS = -shared -m64 -nostdlib -nodefaultlibs -Wno-write-strings -O3 -mconsole --entry=UsbCoreSubsystemEntry -fno-builtin

# Tool and Flags
DLLTOOL = x86_64-w64-mingw32-dlltool

# Source and Target
DEF_FILE = UsbCore.def
LIB_FILE = usbcore.lib  # Output directory is set to the parent directory


# Build rule
all: $(TARGET) $(LIB_FILE)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) -L../../../KernelLibraries -llouoskrnl $(INCLUDES)

# Build Rule
$(LIB_FILE): $(DEF_FILE)
	@echo "Generating $(LIB_FILE) from $(DEF_FILE)..."
	$(DLLTOOL) --input-def $(DEF_FILE) --output-lib $(LIB_FILE)

# Clean rule
clean:
	rm -f $(TARGET)
	rm -f $(LIB_FILE)
