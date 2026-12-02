#pragma once

#include <string>
#include <string_view>

namespace saynaa::fs {

// Normalizes an absolute or relative POSIX-style VFS path ("/a/b/../c" -> "/a/c").
[[nodiscard]] std::string normalizePath(std::string_view input);

// Resolves `input` relative to `cwd` and returns normalized absolute path (starts with '/').
[[nodiscard]] bool makeAbsPath(std::string_view cwd, std::string_view input, std::string& out);

// Splits "/dir/sub/file.txt" into parent ("/dir/sub") and basename ("file.txt").
[[nodiscard]] bool splitParentAndName(std::string_view absPath, std::string& parentOut, std::string& nameOut);

} // namespace saynaa::fs
