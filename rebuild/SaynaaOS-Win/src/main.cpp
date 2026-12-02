#include "saynaa/gui/desktop.hpp"
#include "saynaa/kernel.hpp"
#include "saynaa/platform/win32_window.hpp"
#include "saynaa/userspace/programs.hpp"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

void printUsage(const char* prog) {
    std::cout
        << "Saynaa OS v0.2.0 - Graphical Desktop C++20 Edition\n"
        << "Usage: " << prog << " [options]\n\n"
        << "Options:\n"
        << "  --gui                        Launch Win32 1280x720 Graphical Desktop (default on Windows)\n"
        << "  --console                    Run interactive shell in standard terminal/console\n"
        << "  -c \"<cmd1; cmd2>\"            Execute shell commands non-interactively and exit\n"
        << "  --disk <disk.img>            Boot from an external ext2 disk image file\n"
        << "  --export-disk <file>         Generate and export default ext2 ramdisk image\n"
        << "  --screenshot <file>          Save 1280x720x32bpp VBE console BMP after execution\n"
        << "  --desktop-screenshot <file>  Render and save 1280x720x32bpp Graphical Desktop BMP\n"
        << "  --scale <1|2|3>              Initial 8x8 bitmap font scale for console (default: 2)\n"
        << "  --help                       Display this help message\n";
}

#ifdef _WIN32
void attachOrAllocConsoleIfNeeded() {
    if (GetConsoleWindow() != nullptr) {
        return;
    }
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
        AllocConsole();
    }
    FILE* fp = nullptr;
    freopen_s(&fp, "CONIN$", "r", stdin);
    freopen_s(&fp, "CONOUT$", "w", stdout);
    freopen_s(&fp, "CONOUT$", "w", stderr);
}
#endif

int runConsoleInteractive(saynaa::KernelConfig cfg) {
    cfg.echoToStdout = true;
    saynaa::Kernel kernel(std::move(cfg));
    if (!kernel.boot()) {
        std::cerr << "Failed to boot Saynaa OS kernel.\n";
        return 1;
    }

    kernel.syscalls().sysWrite("User shell ready. (Type 'help' for commands)\n");
    int lastStatus = 0;
    std::string line;

    while (kernel.isRunning()) {
        std::string cwd;
        kernel.syscalls().sysGetCwd(cwd);
        kernel.syscalls().sysWrite(
            "[" + std::to_string(lastStatus) + "] user@saynaa:" + cwd + "$ ");

        if (!std::getline(std::cin, line)) {
            kernel.syscalls().sysPutchar('\n');
            break;
        }
        kernel.serial().writeString(line + "\n");

        bool shouldExit = false;
        lastStatus = saynaa::userspace::executeShellLine(kernel.syscalls(), line, shouldExit);
        if (shouldExit) {
            kernel.requestShutdown();
            break;
        }
    }

    return lastStatus;
}

int runApplication(int argc, char** argv) {
    saynaa::KernelConfig cfg{};
    bool forceConsole = false;
    bool forceGui = false;
    bool hasScript = false;
    std::string scriptText;
    std::string exportDiskPath;
    std::string screenshotPath;
    std::string desktopScreenshotPath;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
#ifdef _WIN32
            attachOrAllocConsoleIfNeeded();
#endif
            printUsage(argv[0]);
            return 0;
        }
        if (arg == "--console" || arg == "--cli") {
            forceConsole = true;
        } else if (arg == "--gui") {
            forceGui = true;
        } else if (arg == "-c" && i + 1 < argc) {
            hasScript = true;
            scriptText = argv[++i];
        } else if (arg == "--disk" && i + 1 < argc) {
            cfg.diskImagePath = argv[++i];
        } else if (arg == "--export-disk" && i + 1 < argc) {
            exportDiskPath = argv[++i];
        } else if (arg == "--screenshot" && i + 1 < argc) {
            screenshotPath = argv[++i];
        } else if ((arg == "--desktop-screenshot" || arg == "--export-desktop-bmp") && i + 1 < argc) {
            desktopScreenshotPath = argv[++i];
        } else if (arg == "--scale" && i + 1 < argc) {
            cfg.initialFontScale = std::atoi(argv[++i]);
        }
    }

    if (hasScript || !exportDiskPath.empty() || !desktopScreenshotPath.empty() || (!screenshotPath.empty() && !forceGui)) {
#ifdef _WIN32
        if (hasScript) {
            attachOrAllocConsoleIfNeeded();
        }
#endif
        cfg.echoToStdout = hasScript;
        saynaa::Kernel kernel(cfg);
        if (!kernel.boot()) {
            std::cerr << "Failed to boot Saynaa OS kernel.\n";
            return 1;
        }
        int rc = 0;
        if (!desktopScreenshotPath.empty()) {
            saynaa::gui::DesktopEnvironment desktop(kernel);
            if (hasScript) {
                for (char ch : scriptText) {
                    desktop.onKeyChar(ch);
                }
                desktop.onKeyChar('\n');
            }
            desktop.renderFrameIfNeeded(true);
            if (!kernel.framebuffer().saveBmp(desktopScreenshotPath)) {
                std::cerr << "Failed to write desktop BMP screenshot to: " << desktopScreenshotPath << "\n";
                return 1;
            }
        } else if (hasScript) {
            rc = kernel.runScript(scriptText);
        }
        if (!exportDiskPath.empty()) {
            if (!kernel.exportRamdiskImage(exportDiskPath)) {
                std::cerr << "Failed to export ext2 ramdisk to: " << exportDiskPath << "\n";
                return 1;
            }
        }
        if (!screenshotPath.empty()) {
            if (!kernel.framebuffer().saveBmp(screenshotPath)) {
                std::cerr << "Failed to write BMP screenshot to: " << screenshotPath << "\n";
                return 1;
            }
        }
        return rc;
    }

#ifdef _WIN32
    if (!forceConsole) {
        return saynaa::platform::runWin32DesktopWindow(std::move(cfg));
    }
    attachOrAllocConsoleIfNeeded();
    return runConsoleInteractive(std::move(cfg));
#else
    if (forceGui) {
        return saynaa::platform::runWin32DesktopWindow(std::move(cfg));
    }
    (void) forceConsole;
    return runConsoleInteractive(std::move(cfg));
#endif
}

} // namespace

#if defined(_WIN32) && defined(SAYNAA_WIN32_SUBSYSTEM)
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    int argc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> utf8Args;
    std::vector<char*> argvPtrs;

    if (wargv) {
        utf8Args.reserve(static_cast<std::size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            const int len = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
            std::string s(len > 0 ? static_cast<std::size_t>(len - 1) : 0u, '\0');
            if (len > 1) {
                WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, s.data(), len, nullptr, nullptr);
            }
            utf8Args.push_back(std::move(s));
        }
        LocalFree(wargv);
    }

    argvPtrs.reserve(utf8Args.size());
    for (auto& s : utf8Args) {
        argvPtrs.push_back(s.data());
    }
    return runApplication(static_cast<int>(argvPtrs.size()), argvPtrs.data());
}
#else
int main(int argc, char** argv) {
    return runApplication(argc, argv);
}
#endif
