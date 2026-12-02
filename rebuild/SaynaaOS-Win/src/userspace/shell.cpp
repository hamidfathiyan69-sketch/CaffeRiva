#include "saynaa/userspace/programs.hpp"
#include "saynaa/fs/pathutil.hpp"
#include "saynaa/hal/keyboard.hpp"
#include "saynaa/kernel.hpp"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace saynaa::userspace {

namespace {

std::vector<std::string> tokenizeArgs(std::string_view line) {
    std::vector<std::string> args;
    std::string current;
    bool inSingle = false;
    bool inDouble = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '\'' && !inDouble) {
            inSingle = !inSingle;
            continue;
        }
        if (c == '"' && !inSingle) {
            inDouble = !inDouble;
            continue;
        }
        if ((c == ' ' || c == '\t') && !inSingle && !inDouble) {
            if (!current.empty()) {
                args.push_back(std::move(current));
                current.clear();
            }
            continue;
        }
        current.push_back(c);
    }
    if (!current.empty()) {
        args.push_back(std::move(current));
    }
    return args;
}

void eraseDisplayedInput(sys::SyscallInterface& sys, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        sys.sysWrite("\b \b");
    }
}

std::string tabComplete(sys::SyscallInterface& sys, const std::string& currentLine) {
    const auto lastSpace = currentLine.find_last_of(' ');
    if (lastSpace == std::string::npos) {
        // Complete command name from /bin
        std::vector<std::string> matches;
        for (const auto& [progName, _] : sys.kernel().programs().listPrograms()) {
            if (progName.rfind(currentLine, 0) == 0) {
                matches.push_back(progName);
            }
        }
        if (matches.size() == 1) {
            return matches.front() + " ";
        }
        return currentLine;
    }

    // Complete file/directory argument in current or specified directory
    const std::string prefix = currentLine.substr(0, lastSpace + 1);
    const std::string partial = currentLine.substr(lastSpace + 1);
    std::string cwd;
    sys.sysGetCwd(cwd);

    std::string searchDir = cwd;
    std::string namePrefix = partial;
    std::string dirDisplayPrefix;

    if (const auto slash = partial.find_last_of('/'); slash != std::string::npos) {
        dirDisplayPrefix = partial.substr(0, slash + 1);
        namePrefix = partial.substr(slash + 1);
        if (!fs::makeAbsPath(cwd, dirDisplayPrefix.empty() ? "/" : dirDisplayPrefix, searchDir)) {
            return currentLine;
        }
    }

    std::vector<std::string> matches;
    for (std::uint32_t i = 0;; ++i) {
        fs::Dirent ent{};
        if (sys.sysReadDir(searchDir, i, ent) != 0) {
            break;
        }
        if (ent.name.rfind(namePrefix, 0) == 0) {
            const bool isDir = (ent.flags & kNodeDir) != 0;
            matches.push_back(dirDisplayPrefix + ent.name + (isDir ? "/" : ""));
        }
    }
    if (matches.size() == 1) {
        return prefix + matches.front();
    }
    return currentLine;
}

std::string readInteractiveLine(sys::SyscallInterface& sys, std::vector<std::string>& history, bool& eofOut) {
    std::string buf;
    std::size_t histIdx = history.size();
    eofOut = false;

    while (true) {
        const int c = sys.sysGetChar();
        if (c == hal::kKeyEof) {
            eofOut = true;
            return buf;
        }
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            sys.sysPutchar('\n');
            if (!buf.empty() && (history.empty() || history.back() != buf)) {
                history.push_back(buf);
                if (history.size() > 64) {
                    history.erase(history.begin());
                }
            }
            return buf;
        }
        if (c == '\b' || c == 127) {
            if (!buf.empty()) {
                buf.pop_back();
                sys.sysWrite("\b \b");
            }
            continue;
        }
        if (c == '\t') {
            const std::string completed = tabComplete(sys, buf);
            if (completed != buf) {
                eraseDisplayedInput(sys, buf.size());
                buf = completed;
                sys.sysWrite(buf);
            }
            continue;
        }
        if (c == hal::kKeyArrowUp) {
            if (!history.empty() && histIdx > 0) {
                --histIdx;
                eraseDisplayedInput(sys, buf.size());
                buf = history[histIdx];
                sys.sysWrite(buf);
            }
            continue;
        }
        if (c == hal::kKeyArrowDown) {
            if (histIdx < history.size()) {
                ++histIdx;
                eraseDisplayedInput(sys, buf.size());
                buf = (histIdx < history.size()) ? history[histIdx] : std::string{};
                sys.sysWrite(buf);
            }
            continue;
        }
        if (c >= 32 && c < 127 && buf.size() < 240) {
            buf.push_back(static_cast<char>(c));
            sys.sysPutchar(static_cast<char>(c));
        }
    }
}

} // namespace

int executeShellLine(sys::SyscallInterface& sys, std::string_view line, bool& shouldExitOut) {
    shouldExitOut = false;
    auto argv = tokenizeArgs(line);
    if (argv.empty() || argv[0].front() == '#') {
        return 0;
    }

    const std::string& cmd = argv[0];
    if (cmd == "exit" || cmd == "quit" || cmd == "shutdown") {
        shouldExitOut = true;
        return 0;
    }

    // Handle `cd` as a shell builtin so the shell's own CWD updates (fixing original Saynaa OS 0.0.6 child-only cd)
    if (cmd == "cd") {
        const std::string target = (argv.size() >= 2) ? argv[1] : "/home/user";
        if (sys.sysChdir(target) != 0) {
            sys.sysWrite("cd: no such directory: " + target + "\n");
            return 1;
        }
        return 0;
    }

    std::string execPath;
    if (cmd.find('/') != std::string::npos) {
        std::string cwd;
        sys.sysGetCwd(cwd);
        if (!fs::makeAbsPath(cwd, cmd, execPath)) {
            sys.sysWrite("bad path: " + cmd + "\n");
            return 1;
        }
    } else {
        execPath = "/bin/" + cmd;
    }

    int exitCode = 0;
    const std::int32_t pid = sys.sysExec(execPath, argv, &exitCode);
    if (pid < 0) {
        sys.sysWrite("unknown: " + cmd + " (type 'help' for commands)\n");
        return 127;
    }
    sys.sysWaitPid(static_cast<std::uint32_t>(pid));
    return exitCode;
}

int runInteractiveShell(sys::SyscallInterface& sys, const std::vector<std::string>& /*argv*/) {
    std::vector<std::string> history;
    int lastStatus = 0;

    sys.sysWrite("User shell ready. (Type 'help' for commands)\n");

    while (sys.kernel().isRunning()) {
        std::string cwd;
        if (sys.sysGetCwd(cwd) < 0) {
            cwd = "?";
        }

        std::ostringstream prompt;
        prompt << "[" << lastStatus << "] user@saynaa:" << cwd << "$ ";
        sys.sysWrite(prompt.str());

        bool eof = false;
        const std::string line = readInteractiveLine(sys, history, eof);
        if (eof && line.empty()) {
            break;
        }

        bool shouldExit = false;
        lastStatus = executeShellLine(sys, line, shouldExit);
        if (shouldExit || eof) {
            sys.sysExit(0);
            break;
        }
    }

    return lastStatus;
}

} // namespace saynaa::userspace
