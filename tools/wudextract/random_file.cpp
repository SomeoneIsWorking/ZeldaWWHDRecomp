#include "random_file.h"

#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace wudfile {

constexpr uint64_t PIECE = 1u << 30;  // one system call's most

#ifdef _WIN32

RandomFile::RandomFile(const std::filesystem::path& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER n;
    if (!GetFileSizeEx(h, &n)) {
        CloseHandle(h);
        return;
    }
    handle_ = (intptr_t)h;
    size_ = (uint64_t)n.QuadPart;
}
RandomFile::~RandomFile() {
    if (is_open()) CloseHandle((HANDLE)handle_);
}
bool RandomFile::read(uint64_t offset, uint8_t* dst, uint64_t length) const {
    while (length) {
        OVERLAPPED at = {};
        at.Offset = (DWORD)offset;
        at.OffsetHigh = (DWORD)(offset >> 32);
        DWORD n = 0;
        if (!ReadFile((HANDLE)handle_, dst, (DWORD)std::min(length, PIECE), &n, &at) || n == 0) return false;
        dst += n, offset += n, length -= n;
    }
    return true;
}

#else

RandomFile::RandomFile(const std::filesystem::path& p) {
    const int fd = open(p.c_str(), O_RDONLY | O_CLOEXEC);
    struct stat st;
    if (fd < 0) return;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return;
    }
    handle_ = fd;
    size_ = (uint64_t)st.st_size;
}
RandomFile::~RandomFile() {
    if (is_open()) close((int)handle_);
}
bool RandomFile::read(uint64_t offset, uint8_t* dst, uint64_t length) const {
    while (length) {
        const ssize_t n = pread((int)handle_, dst, (size_t)std::min(length, PIECE), (off_t)offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        dst += n, offset += (uint64_t)n, length -= (uint64_t)n;
    }
    return true;
}

#endif

bool RandomFile::is_open() const { return handle_ != -1; }

}  // namespace wudfile
