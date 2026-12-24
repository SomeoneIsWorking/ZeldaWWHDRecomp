// The files of one title inside a Wii U disc image (.wud/.wux) or a Cemu Wii U archive (.wua), read in place.
//
// Disc images: port of Cemu's src/Cafe/Filesystem/WUD/wud.cpp and FST/FST.cpp, Copyright (c) Cemu contributors, Mozilla
// Public License 2.0, see runtime/third_party/cemu/LICENSE.txt. They need the disc key and the Wii U common key; an
// archive (zarchive.h) is already decrypted. Keys are never printed.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace wuddisc {

// What went wrong; the codes are wwhd-extract's exit codes.
enum Code {
    DISC_KEY_MISSING = 3,
    DISC_KEY_WRONG = 4,
    COMMON_KEY_MISSING = 5,
    COMMON_KEY_WRONG = 6,
    NOT_AN_IMAGE = 7,
    DAMAGED = 8,
    TITLE_MISSING = 10,
};
struct Fail {
    int code;
    std::string msg;
};

struct Key {
    uint8_t b[16] = {};
    bool set = false;
};
bool parse_key(const std::string& data, Key& k);  // 16 raw bytes or 32 hex digits, white space ignored
struct Keys {
    Key disc, common;
};
// The Wii U common key and this image's disc key out of key files: a Cemu keys.txt (one key a line, # starts a comment) or a
// file with one key. Each key is tried. False when the files do not hold both.
bool find_keys(const std::filesystem::path& image, const std::vector<std::filesystem::path>& key_files, Keys& keys);

struct File {
    std::string path;  // code/..., content/..., meta/...
    uint64_t size;
    uint32_t space;     // the run of blocks the file lies in
    uint64_t position;  // of its first byte in that run
};

class Image {
public:
    virtual ~Image() = default;
    const std::vector<File>& files() const { return files_; }
    const std::string& title_id() const { return title_id_; }  // 16 hex digits, lower case

    // size bytes of the file from offset; any thread; throws Fail
    void read(const File& f, uint64_t offset, uint8_t* dst, uint64_t size) const;

protected:
    using Block = std::vector<uint8_t>;
    virtual uint64_t block_size(uint32_t space) const = 0;
    virtual Block load(uint32_t space, uint64_t index) const = 0;

    std::vector<File> files_;
    std::string title_id_;

private:
    using Name = std::pair<uint32_t, uint64_t>;
    std::shared_ptr<const Block> block(uint32_t space, uint64_t index) const;

    static constexpr size_t KEPT = 64;  // blocks, 4 MiB
    mutable std::mutex mutex_;
    mutable std::list<std::pair<Name, std::shared_ptr<const Block>>> kept_;  // newest first
    mutable std::map<Name, decltype(kept_)::iterator> where_;
};

// title: for an archive with several titles, a title id (its highest version) or a folder name. Throws Fail.
std::unique_ptr<Image> open_disc(const std::filesystem::path& image, const Keys& keys);
std::unique_ptr<Image> open_archive(const std::filesystem::path& archive, const std::string& title);
bool is_archive(const std::filesystem::path& p);

struct Title {
    std::string id;  // 16 hex digits, lower case
    unsigned version;
    std::string folder;  // as named in the archive
    uint32_t node;
    uint64_t files = 0, bytes = 0;
};
std::vector<Title> archive_titles(const std::filesystem::path& archive);
const Title* pick_title(const std::vector<Title>& titles, const std::string& want);
std::string describe(const std::vector<Title>& titles);
std::vector<std::pair<std::string, uint64_t>> archive_files(const std::filesystem::path& archive);  // every title's
// The archive's SHA-256 against its own record; progress(done, total)
bool verify_archive(const std::filesystem::path& archive, const std::function<void(uint64_t, uint64_t)>& progress);

std::filesystem::path upath(const std::string& utf8);
std::string ustr(const std::filesystem::path& p);
std::string lower(std::string s);

}  // namespace wuddisc
