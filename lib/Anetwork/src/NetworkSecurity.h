#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

inline bool requiresAuth(const char *path) {
    return path && (std::strncmp(path, "/api/v1/", 8) == 0 ||
                    std::strcmp(path, "/ui/upload") == 0);
}

inline bool allowedUploadName(const char *name) {
    if (!name || !name[0] || std::strlen(name) > 255) return false;
    return !std::strstr(name, "..") && !std::strchr(name, '/') &&
           !std::strchr(name, '\\');
}

inline bool uploadSizeAllowed(size_t total) {
    return total > 0 && total <= 1024 * 1024;
}

inline unsigned int otaPercent(unsigned int progress, unsigned int total) {
    if (total == 0) return 0;
    if (progress >= total) return 100;
    return static_cast<unsigned int>((static_cast<uint64_t>(progress) * 100) / total);
}
