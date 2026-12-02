#include "saynaa/userspace/programs.hpp"
#include "saynaa/fs/pathutil.hpp"
#include "saynaa/kernel.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace saynaa::userspace {

namespace {

void printLine(sys::SyscallInterface& sys, std::string_view line) {
    sys.sysWrite(line);
    sys.sysPutchar('\n');
}

const char* stateToString(sys::ProcessState st) noexcept {
    switch (st) {
    case sys::ProcessState::Ready:      return "READY";
    case sys::ProcessState::Running:    return "RUN  ";
    case sys::ProcessState::Sleeping:   return "SLEEP";
    case sys::ProcessState::Waiting:    return "WAIT ";
    case sys::ProcessState::Terminated: return "EXIT ";
    }
    return "UNK  ";
}

void printTreeRecursive(
    sys::SyscallInterface& sys,
    const std::string& dirPath,
    const std::string& prefix,
    int depth) {
    if (depth > 6) {
        return;
    }
    std::vector<fs::Dirent> entries;
    for (std::uint32_t i = 0;; ++i) {
        fs::Dirent ent{};
        if (sys.sysReadDir(dirPath, i, ent) != 0) {
            break;
        }
        entries.push_back(std::move(ent));
    }

    for (std::size_t i = 0; i < entries.size(); ++i) {
        const bool isLast = (i + 1 == entries.size());
        const auto& ent = entries[i];
        std::string full;
        if (!fs::makeAbsPath(dirPath, ent.name, full)) {
            continue;
        }
        fs::Stat st{};
        const bool isDir = (sys.sysStat(full, st) == 0) && ((st.flags & kNodeDir) != 0);

        std::string line = prefix + (isLast ? "`-- " : "|-- ") + ent.name;
        if (isDir) {
            line.push_back('/');
        }
        printLine(sys, line);

        if (isDir) {
            printTreeRecursive(sys, full, prefix + (isLast ? "    " : "|   "), depth + 1);
        }
    }
}

} // namespace

std::string ProgramRegistry::extractName(std::string_view pathOrName) {
    const auto slash = pathOrName.find_last_of("/\\");
    if (slash == std::string_view::npos) {
        return std::string(pathOrName);
    }
    return std::string(pathOrName.substr(slash + 1));
}

void ProgramRegistry::registerProgram(std::string name, std::string description, ProgramEntry entry) {
    if (programs_.find(name) == programs_.end()) {
        order_.push_back(name);
    }
    programs_[name] = Entry{name, std::move(description), std::move(entry)};
}

bool ProgramRegistry::exists(std::string_view binPathOrName) const {
    const std::string key = extractName(binPathOrName);
    if (binPathOrName.find('/') != std::string_view::npos) {
        const std::string norm = fs::normalizePath(binPathOrName);
        if (norm != "/bin/" + key) {
            return false;
        }
    }
    return programs_.find(key) != programs_.end();
}

int ProgramRegistry::run(
    std::string_view binPathOrName,
    sys::SyscallInterface& sys,
    const std::vector<std::string>& argv) const {
    const std::string key = extractName(binPathOrName);
    const auto it = programs_.find(key);
    if (it == programs_.end()) {
        return 127;
    }
    return it->second.fn(sys, argv);
}

std::vector<std::pair<std::string, std::string>> ProgramRegistry::listPrograms() const {
    std::vector<std::pair<std::string, std::string>> out;
    out.reserve(order_.size());
    for (const auto& name : order_) {
        if (const auto it = programs_.find(name); it != programs_.end()) {
            out.emplace_back(it->second.name, it->second.description);
        }
    }
    return out;
}

ProgramRegistry::ProgramRegistry() {
    registerProgram("shell", "Interactive Saynaa OS userspace command shell", runInteractiveShell);

    registerProgram("help", "Display available Saynaa OS commands & shortcuts", [](sys::SyscallInterface& sys, const auto&) {
        printLine(sys, "Saynaa OS v0.0.6 - Built-in /bin Userspace Programs:");
        printLine(sys, "----------------------------------------------------");
        for (const auto& [name, desc] : sys.kernel().programs().listPrograms()) {
            std::ostringstream oss;
            oss << "  " << std::left << std::setw(14) << name << desc;
            printLine(sys, oss.str());
        }
        printLine(sys, "");
        printLine(sys, "Shell Tips: Up/Down = history | Tab = auto-complete | exit = quit");
        return 0;
    });

    registerProgram("ls", "List directory contents (usage: ls [-l] [path])", [](sys::SyscallInterface& sys, const auto& argv) {
        bool longFmt = false;
        std::string target;
        for (std::size_t i = 1; i < argv.size(); ++i) {
            if (argv[i] == "-l" || argv[i] == "-la" || argv[i] == "-al") {
                longFmt = true;
            } else if (target.empty()) {
                target = argv[i];
            }
        }
        if (target.empty()) {
            // Fixes original Saynaa OS 0.0.6 bug where `ls` with no args hardcoded "/" instead of CWD
            sys.sysGetCwd(target);
        }

        fs::Stat dirStat{};
        if (sys.sysStat(target, dirStat) != 0) {
            printLine(sys, "ls: cannot access '" + target + "': no such file or directory");
            return 1;
        }
        if ((dirStat.flags & kNodeDir) == 0) {
            printLine(sys, target);
            return 0;
        }

        for (std::uint32_t idx = 0;; ++idx) {
            fs::Dirent ent{};
            if (sys.sysReadDir(target, idx, ent) != 0) {
                break;
            }
            std::string full;
            if (!fs::makeAbsPath(target, ent.name, full)) {
                continue;
            }
            fs::Stat st{};
            const bool hasStat = (sys.sysStat(full, st) == 0);
            const bool isDir = hasStat ? ((st.flags & kNodeDir) != 0) : ((ent.flags & kNodeDir) != 0);
            const bool isDev = hasStat ? ((st.flags & kNodeDev) != 0) : ((ent.flags & kNodeDev) != 0);
            const std::uint32_t sz = hasStat ? st.size : ent.size;

            if (longFmt) {
                std::ostringstream oss;
                const char typeChar = isDir ? 'd' : (isDev ? 'c' : '-');
                oss << typeChar << (isDir ? "rwxr-xr-x  " : "rw-r--r--  ")
                    << "ino:" << std::setw(5) << ent.inode << "  "
                    << std::setw(7) << sz << " B  "
                    << ent.name << (isDir ? "/" : "");
                printLine(sys, oss.str());
            } else {
                printLine(sys, isDir ? (ent.name + "/") : ent.name);
            }
        }
        return 0;
    });

    registerProgram("cat", "Print file contents to console (usage: cat <file>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "cat: missing file operand");
            return 1;
        }
        int rc = 0;
        for (std::size_t i = 1; i < argv.size(); ++i) {
            std::uint8_t buf[512];
            std::uint32_t offset = 0;
            bool wroteAny = false;
            char lastChar = '\n';
            while (true) {
                const SSize n = sys.sysReadFile(argv[i], offset, sizeof(buf), buf);
                if (n < 0) {
                    printLine(sys, "cat: cannot read '" + argv[i] + "'");
                    rc = 1;
                    break;
                }
                if (n == 0) {
                    break;
                }
                wroteAny = true;
                lastChar = static_cast<char>(buf[n - 1]);
                sys.sysWrite(std::string_view(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n)));
                offset += static_cast<std::uint32_t>(n);
                if (static_cast<std::size_t>(n) < sizeof(buf)) {
                    break;
                }
            }
            if (wroteAny && lastChar != '\n') {
                sys.sysPutchar('\n');
            }
        }
        return rc;
    });

    registerProgram("cd", "Change working directory (shell builtin + /bin/cd)", [](sys::SyscallInterface& sys, const auto& argv) {
        const std::string target = (argv.size() >= 2) ? argv[1] : "/home/user";
        if (sys.sysChdir(target) != 0) {
            printLine(sys, "cd: no such directory: " + target);
            return 1;
        }
        return 0;
    });

    registerProgram("pwd", "Print current working directory", [](sys::SyscallInterface& sys, const auto&) {
        std::string cwd;
        if (sys.sysGetCwd(cwd) < 0) {
            printLine(sys, "pwd: failed");
            return 1;
        }
        printLine(sys, cwd);
        return 0;
    });

    registerProgram("echo", "Print arguments to standard output", [](sys::SyscallInterface& sys, const auto& argv) {
        for (std::size_t i = 1; i < argv.size(); ++i) {
            sys.sysWrite(argv[i]);
            if (i + 1 < argv.size()) {
                sys.sysPutchar(' ');
            }
        }
        sys.sysPutchar('\n');
        return 0;
    });

    registerProgram("clear", "Clear the VBE 1024x768 framebuffer", [](sys::SyscallInterface& sys, const auto&) {
        sys.sysPutchar('\f');
        return 0;
    });

    registerProgram("hello", "Original Saynaa OS userspace syscall demo", [](sys::SyscallInterface& sys, const auto&) {
        sys.sysWrite("Hello from userspace via sys_write!\n");
        const std::uint32_t pidNib = sys.sysGetPid() & 0xFu;
        const char hexCh = (pidNib < 10u)
                               ? static_cast<char>('0' + pidNib)
                               : static_cast<char>('a' + (pidNib - 10u));
        sys.sysPutchar(hexCh);
        sys.sysPutchar('\n');
        sys.sysYield();
        return 0;
    });

    registerProgram("uname", "Print kernel name and version (usage: uname [-a])", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() > 1 && argv[1] == "-a") {
            printLine(sys, "SaynaaOS saynaa 0.0.6-win-cpp20 x86_32-model/win64-native MIT");
        } else {
            printLine(sys, "SaynaaOS");
        }
        return 0;
    });

    registerProgram("sysinfo", "Display kernel, ext2 ramdisk, PMM, and framebuffer diagnostics", [](sys::SyscallInterface& sys, const auto&) {
        const auto& k = sys.kernel();
        const auto mem = k.pmm().stats();
        const auto& ext = k.ext2Info();
        std::ostringstream oss;
        oss << "=== Saynaa OS System Diagnostics ===\n"
            << "Kernel:      " << kOsName << " " << kOsVersion << "\n"
            << "Uptime:      " << std::fixed << std::setprecision(2) << k.timer().uptimeSeconds()
            << " s (" << k.timer().ticks() << " PIT ticks)\n"
            << "Display:     " << k.framebuffer().width() << "x" << k.framebuffer().height()
            << "x32bpp (scale " << k.framebuffer().fontScale() << "x)\n"
            << "RAM (PMM):   " << (mem.usedFrames * 4u) << " / "
            << (mem.totalBytes / 1024u) << " KiB (" << mem.freeFrames << " free frames)\n"
            << "Root FS:     ext2 '" << ext.volumeName << "' ("
            << ext.blocksCount << "x" << ext.blockSize << "B, "
            << ext.inodesCount << " inodes)\n"
            << "Mounts:      /dev (DevFS), /home & /tmp (writable RamFS)";
        printLine(sys, oss.str());
        return 0;
    });

    registerProgram("ps", "List active processes in the Round-Robin scheduler", [](sys::SyscallInterface& sys, const auto&) {
        const auto procs = sys.kernel().scheduler().snapshotProcesses();
        printLine(sys, "  PID  PPID  STATE   CWD               COMMAND");
        for (const auto& p : procs) {
            std::ostringstream oss;
            oss << std::setw(5) << p.pid << " "
                << std::setw(5) << p.ppid << "  "
                << stateToString(p.state) << "   "
                << std::left << std::setw(18) << p.cwd
                << p.name;
            printLine(sys, oss.str());
        }
        return 0;
    });

    registerProgram("mem", "Display 4 KiB Physical Memory Manager (PMM) statistics", [](sys::SyscallInterface& sys, const auto&) {
        const auto st = sys.kernel().pmm().stats();
        std::ostringstream oss;
        oss << "Physical Memory Manager (4 KiB Bitmap Allocator):\n"
            << "  Total RAM:       " << (st.totalBytes / 1024u) << " KiB (" << st.totalFrames << " frames)\n"
            << "  Kernel Reserved: " << (st.kernelReservedFrames * 4u) << " KiB (" << st.kernelReservedFrames << " frames)\n"
            << "  Ext2 Ramdisk:    " << (st.ramdiskFrames * 4u) << " KiB (" << st.ramdiskFrames << " frames)\n"
            << "  Used Total:      " << (st.usedFrames * 4u) << " KiB (" << st.usedFrames << " frames)\n"
            << "  Available Free:  " << (st.freeFrames * 4u) << " KiB (" << st.freeFrames << " frames)";
        printLine(sys, oss.str());
        return 0;
    });

    registerProgram("tree", "Display directory hierarchy (usage: tree [path])", [](sys::SyscallInterface& sys, const auto& argv) {
        std::string rootPath;
        if (argv.size() >= 2) {
            std::string cwd;
            sys.sysGetCwd(cwd);
            if (!fs::makeAbsPath(cwd, argv[1], rootPath)) {
                printLine(sys, "tree: invalid path");
                return 1;
            }
        } else {
            sys.sysGetCwd(rootPath);
        }
        fs::Stat st{};
        if (sys.sysStat(rootPath, st) != 0 || (st.flags & kNodeDir) == 0) {
            printLine(sys, "tree: not a directory: " + rootPath);
            return 1;
        }
        printLine(sys, rootPath);
        printTreeRecursive(sys, rootPath, "", 0);
        return 0;
    });

    registerProgram("hexdump", "Inspect binary/ELF/text file bytes (usage: hexdump <file>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "hexdump: usage: hexdump <file>");
            return 1;
        }
        std::uint8_t buf[256];
        const SSize n = sys.sysReadFile(argv[1], 0, sizeof(buf), buf);
        if (n < 0) {
            printLine(sys, "hexdump: cannot read '" + argv[1] + "'");
            return 1;
        }
        for (SSize row = 0; row < n; row += 16) {
            std::ostringstream oss;
            oss << std::hex << std::uppercase << std::setfill('0') << std::setw(4) << row << ": ";
            for (SSize col = 0; col < 16; ++col) {
                if (row + col < n) {
                    oss << std::setw(2) << static_cast<unsigned>(buf[row + col]) << ' ';
                } else {
                    oss << "   ";
                }
            }
            oss << " |";
            for (SSize col = 0; col < 16 && row + col < n; ++col) {
                const unsigned char ch = buf[row + col];
                oss << ((ch >= 32u && ch < 127u) ? static_cast<char>(ch) : '.');
            }
            oss << '|';
            printLine(sys, oss.str());
        }
        return 0;
    });

    registerProgram("theme", "Switch display palette: white | green | amber | cyan", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "usage: theme <white|green|amber|cyan>");
            return 1;
        }
        const std::string& t = argv[1];
        if (t == "white") {
            sys.kernel().framebuffer().applyTheme(ColorTheme::ClassicWhite);
        } else if (t == "green") {
            sys.kernel().framebuffer().applyTheme(ColorTheme::PhosphorGreen);
        } else if (t == "amber") {
            sys.kernel().framebuffer().applyTheme(ColorTheme::AmberRetro);
        } else if (t == "cyan") {
            sys.kernel().framebuffer().applyTheme(ColorTheme::RivaCyan);
        } else {
            printLine(sys, "theme: unknown palette '" + t + "' (choose white, green, amber, cyan)");
            return 1;
        }
        printLine(sys, "Applied theme: " + t);
        return 0;
    });

    registerProgram("color", "Set VGA foreground/background index 0..15 (usage: color <fg> [bg])", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "usage: color <fg 0..15> [bg 0..15]");
            return 1;
        }
        const int fg = std::clamp(std::atoi(argv[1].c_str()), 0, 15);
        const int bg = (argv.size() >= 3) ? std::clamp(std::atoi(argv[2].c_str()), 0, 15) : 0;
        sys.kernel().framebuffer().setTextColor(
            vgaToColor(static_cast<std::uint8_t>(fg)),
            vgaToColor(static_cast<std::uint8_t>(bg)));
        return 0;
    });

    registerProgram("scale", "Set 8x8 bitmap font scale 1..3 (usage: scale <1|2|3>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            std::ostringstream oss;
            oss << "Current font scale: " << sys.kernel().framebuffer().fontScale() << "x (usage: scale <1|2|3>)";
            printLine(sys, oss.str());
            return 0;
        }
        const int sc = std::clamp(std::atoi(argv[1].c_str()), 1, 3);
        sys.kernel().framebuffer().setFontScale(sc);
        printLine(sys, "Font scale updated.");
        return 0;
    });

    registerProgram("touch", "Create an empty file in /home or /tmp (usage: touch <path>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "touch: missing file operand");
            return 1;
        }
        fs::Stat st{};
        if (sys.sysStat(argv[1], st) == 0) {
            return 0;
        }
        if (sys.sysWriteFile(argv[1], "") != 0) {
            printLine(sys, "touch: cannot create '" + argv[1] + "' (note: /home and /tmp are writable; /bin & /etc on ext2 are read-only)");
            return 1;
        }
        return 0;
    });

    registerProgram("write", "Write text to a file in /home or /tmp (usage: write <file> <text...>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 3) {
            printLine(sys, "usage: write <file> <text...>");
            return 1;
        }
        std::string content;
        for (std::size_t i = 2; i < argv.size(); ++i) {
            if (i > 2) {
                content.push_back(' ');
            }
            content.append(argv[i]);
        }
        content.push_back('\n');
        if (sys.sysWriteFile(argv[1], content) != 0) {
            printLine(sys, "write: failed to write '" + argv[1] + "' (use /home/... or /tmp/...)");
            return 1;
        }
        return 0;
    });

    registerProgram("mkdir", "Create a directory in /home or /tmp (usage: mkdir <dir>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "mkdir: missing operand");
            return 1;
        }
        if (sys.sysMkdir(argv[1]) != 0) {
            printLine(sys, "mkdir: cannot create directory '" + argv[1] + "'");
            return 1;
        }
        return 0;
    });

    registerProgram("rm", "Remove a file or empty directory in /home or /tmp (usage: rm <path>)", [](sys::SyscallInterface& sys, const auto& argv) {
        if (argv.size() < 2) {
            printLine(sys, "rm: missing operand");
            return 1;
        }
        if (sys.sysUnlink(argv[1]) != 0) {
            printLine(sys, "rm: cannot remove '" + argv[1] + "'");
            return 1;
        }
        return 0;
    });

    registerProgram("export-disk", "Save active ext2 ramdisk image to host disk (usage: export-disk [disk.img])", [](sys::SyscallInterface& sys, const auto& argv) {
        const std::string outPath = (argv.size() >= 2) ? argv[1] : "disk.img";
        if (!sys.kernel().exportRamdiskImage(outPath)) {
            printLine(sys, "export-disk: failed to write host file '" + outPath + "'");
            return 1;
        }
        printLine(sys, "Exported ext2 ramdisk image to host file: " + outPath);
        return 0;
    });

    registerProgram("screenshot", "Save 1024x768 VBE framebuffer as BMP image (usage: screenshot [screen.bmp])", [](sys::SyscallInterface& sys, const auto& argv) {
        const std::string outPath = (argv.size() >= 2) ? argv[1] : "saynaa-screen.bmp";
        if (!sys.kernel().framebuffer().saveBmp(outPath)) {
            printLine(sys, "screenshot: failed to save '" + outPath + "'");
            return 1;
        }
        printLine(sys, "Saved 1024x768x32bpp BMP screenshot to host file: " + outPath);
        return 0;
    });
}

} // namespace saynaa::userspace
