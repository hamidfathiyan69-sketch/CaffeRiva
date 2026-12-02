#pragma once

#include "saynaa/sys/syscall.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace saynaa::userspace {

using ProgramEntry = std::function<int(sys::SyscallInterface&, const std::vector<std::string>&)>;

class ProgramRegistry {
public:
    ProgramRegistry();

    void registerProgram(std::string name, std::string description, ProgramEntry entry);
    [[nodiscard]] bool exists(std::string_view binPathOrName) const;
    [[nodiscard]] int run(std::string_view binPathOrName, sys::SyscallInterface& sys, const std::vector<std::string>& argv) const;
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> listPrograms() const;

private:
    struct Entry {
        std::string name;
        std::string description;
        ProgramEntry fn;
    };

    [[nodiscard]] static std::string extractName(std::string_view pathOrName);
    std::unordered_map<std::string, Entry> programs_;
    std::vector<std::string> order_;
};

// Interactive /bin/shell entry point (with command history, tab completion, builtins + /bin/* exec)
int runInteractiveShell(sys::SyscallInterface& sys, const std::vector<std::string>& argv);

// Executes a single shell command line (used by shell loop and `-c` batch mode)
int executeShellLine(sys::SyscallInterface& sys, std::string_view line, bool& shouldExitOut);

} // namespace saynaa::userspace
