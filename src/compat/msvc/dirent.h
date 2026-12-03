#pragma once

// The part of POSIX <dirent.h> that simplemidi uses, for MSVC, which has no <dirent.h>.

#include <algorithm>
#include <filesystem>
#include <string>

struct dirent {
    char d_name[260];
};

struct DIR {
    std::filesystem::directory_iterator it;
    dirent entry;
};

inline DIR* opendir(const char* path) {
    std::error_code ec;
    std::filesystem::directory_iterator it(path, ec);
    if (ec) {
        return nullptr;
    }
    return new DIR{std::move(it), {}};
}

inline dirent* readdir(DIR* dir) {
    if (dir->it == std::filesystem::directory_iterator()) {
        return nullptr;
    }
    const std::string name = dir->it->path().filename().string();
    name.copy(dir->entry.d_name, sizeof(dir->entry.d_name) - 1);
    dir->entry.d_name[std::min(name.size(), sizeof(dir->entry.d_name) - 1)] = '\0';
    std::error_code ec;
    dir->it.increment(ec);
    if (ec) {
        dir->it = std::filesystem::directory_iterator();
    }
    return &dir->entry;
}

inline int closedir(DIR* dir) {
    delete dir;
    return 0;
}
