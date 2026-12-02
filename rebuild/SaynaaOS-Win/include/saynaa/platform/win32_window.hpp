#pragma once

#include "saynaa/kernel.hpp"

namespace saynaa::platform {

// Launches the native Windows (Win32 GDI) desktop window hosting Saynaa OS's
// 1024x768 32-bit VBE framebuffer, menus, keyboard driver, and background kernel thread.
// On non-Windows hosts, returns non-zero with an informational message suggesting `--console`.
int runWin32DesktopWindow(KernelConfig config);

} // namespace saynaa::platform
