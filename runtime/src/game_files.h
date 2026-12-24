// The installed game's files, wherever they lie. What is not below <game>/content is read inside the player's own disc
// image or Cemu archive, which <game>/content.txt names (docs/setup of the format: game_files.cpp). A path keeps its form,
// <game>/content/Common/Pack/x.pack, and names inside the image match without case, as on the Wii U. A file that does lie
// in the folder comes first, and any path elsewhere is a plain file, so a reader need not know which kind it was given.
#pragma once
#include <cstdint>
#include <filesystem>
#include <istream>
#include <memory>
#include <string>
#include <vector>

namespace game_files {

namespace fs = std::filesystem;

// One open file. read: the bytes at that position, fewer at the end of the file or on a read error; any thread.
class File {
public:
    virtual ~File() = default;
    virtual uint64_t size() const = 0;
    virtual size_t read(uint64_t at, void* dst, size_t n) const = 0;
};
std::shared_ptr<const File> open(const fs::path& path);  // null when there is none
// Only a file inside the image; null for one on the disk
std::shared_ptr<const File> open_in_image(const fs::path& path);

bool is_file(const fs::path& path);
bool is_folder(const fs::path& path);
uint64_t file_size(const fs::path& path);         // 0 when there is none
int64_t modified(const fs::path& path);           // of the file, or of the image it lies in; seconds since 1970, 0 for none
std::vector<fs::path> list(const fs::path& dir);  // the files and folders in it, by name

// For the readers that work on a std::istream; false when the file is not there.
class Stream : public std::istream {
public:
    explicit Stream(const fs::path& path);
    ~Stream() override;

private:
    std::unique_ptr<std::streambuf> buffer_;
};

// "" when this game folder's files can be read; else what is wrong, naming the missing file
std::string problem(const fs::path& game);
// Where the lines about the image go (the runtime's log)
void set_report(void (*report)(const char*));

}  // namespace game_files
