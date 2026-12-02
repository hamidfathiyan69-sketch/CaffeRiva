CXX      ?= g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wpedantic -Iinclude -pthread

CORE_SRCS := \
	src/hal/framebuffer.cpp \
	src/hal/keyboard.cpp \
	src/hal/memory.cpp \
	src/hal/serial_timer.cpp \
	src/fs/pathutil.cpp \
	src/fs/vfs.cpp \
	src/fs/devfs.cpp \
	src/fs/ext2.cpp \
	src/sys/process.cpp \
	src/sys/syscall.cpp \
	src/userspace/programs.cpp \
	src/userspace/shell.cpp \
	src/gui/canvas.cpp \
	src/gui/desktop.cpp \
	src/kernel.cpp \
	src/platform/win32_window.cpp

ifeq ($(OS),Windows_NT)
	GUI_TARGET  := dist/SaynaaOS.exe
	CLI_TARGET  := dist/SaynaaOS-cli.exe
	TEST_TARGET := build/saynaa_tests.exe
	WIN_LIBS    := -luser32 -lgdi32 -lshell32 -static -static-libgcc -static-libstdc++
	MKDIR_P     := powershell -NoProfile -Command "New-Item -ItemType Directory -Force -Path dist, build | Out-Null"
else
	GUI_TARGET  := dist/saynaa-os
	CLI_TARGET  := dist/saynaa-os
	TEST_TARGET := build/saynaa_tests
	WIN_LIBS    :=
	MKDIR_P     := mkdir -p dist build
endif

.PHONY: all test clean

all: $(GUI_TARGET) $(TEST_TARGET)

ifeq ($(OS),Windows_NT)
$(GUI_TARGET): $(CORE_SRCS) src/main.cpp
	@$(MKDIR_P)
	$(CXX) $(CXXFLAGS) -DSAYNAA_WIN32_SUBSYSTEM $(CORE_SRCS) src/main.cpp -mwindows $(WIN_LIBS) -o $(GUI_TARGET)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp $(WIN_LIBS) -o $(CLI_TARGET)
else
$(GUI_TARGET): $(CORE_SRCS) src/main.cpp
	@$(MKDIR_P)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp -o $(GUI_TARGET)
endif

$(TEST_TARGET): $(CORE_SRCS) tests/kernel_tests.cpp
	@$(MKDIR_P)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/kernel_tests.cpp $(WIN_LIBS) -o $(TEST_TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -rf build dist serial.log
