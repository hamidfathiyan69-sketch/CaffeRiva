#include "saynaa/fs/pathutil.hpp"
#include "saynaa/types.hpp"

#include <vector>

namespace saynaa::fs {

std::string normalizePath(std::string_view input) {
    std::vector<std::string> segments;
    std::size_t i = 0;
    const std::size_t n = input.size();

    while (i < n) {
        while (i < n && (input[i] == '/' || input[i] == '\\')) {
            ++i;
        }
        if (i >= n) {
            break;
        }
        const std::size_t start = i;
        while (i < n && input[i] != '/' && input[i] != '\\') {
            ++i;
        }
        const std::string_view token = input.substr(start, i - start);
        if (token.empty() || token == ".") {
            continue;
        }
        if (token == "..") {
            if (!segments.empty()) {
                segments.pop_back();
            }
            continue;
        }
        segments.emplace_back(token);
    }

    if (segments.empty()) {
        return "/";
    }

    std::string result;
    for (const auto& seg : segments) {
        result.push_back('/');
        result.append(seg);
    }
    return result;
}

bool makeAbsPath(std::string_view cwd, std::string_view input, std::string& out) {
    if (cwd.empty() || input.empty()) {
        return false;
    }

    std::string combined;
    if (input.front() == '/' || input.front() == '\\') {
        combined.assign(input);
    } else if (cwd == "/") {
        combined = "/" + std::string(input);
    } else {
        combined = std::string(cwd) + "/" + std::string(input);
    }

    out = normalizePath(combined);
    return out.size() < kMaxPathLen;
}

bool splitParentAndName(std::string_view absPath, std::string& parentOut, std::string& nameOut) {
    const std::string norm = normalizePath(absPath);
    if (norm.empty() || norm == "/") {
        return false;
    }
    const auto slashPos = norm.find_last_of('/');
    if (slashPos == std::string::npos) {
        return false;
    }
    parentOut = (slashPos == 0) ? "/" : norm.substr(0, slashPos);
    nameOut = norm.substr(slashPos + 1);
    return !nameOut.empty();
}

} // namespace saynaa::fs
