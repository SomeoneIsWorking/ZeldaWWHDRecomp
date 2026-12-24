// A file read at any position from several threads at once.
#pragma once
#include <cstdint>
#include <filesystem>

namespace wudfile {

class RandomFile {
public:
    explicit RandomFile(const std::filesystem::path& p);
    ~RandomFile();
    RandomFile(const RandomFile&) = delete;
    RandomFile& operator=(const RandomFile&) = delete;

    bool is_open() const;
    uint64_t size() const { return size_; }
    bool read(uint64_t offset, uint8_t* dst, uint64_t length) const;  // false unless every byte was read

private:
    intptr_t handle_ = -1;
    uint64_t size_ = 0;
};

}  // namespace wudfile
