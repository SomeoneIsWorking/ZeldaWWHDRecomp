// See game_files.h. <game>/content.txt, UTF-8, one name=value a line:
//   image=<the .wud, .wux or .wua>
//   keys=<a Cemu keys.txt or a file with one key>      (disc images only; one line a file)
//   title=<title folder>        (archives with several titles only)
#include "game_files.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <streambuf>
#include <sys/stat.h>

#include "disc.h"
#include "random_file.h"

namespace game_files {
namespace {

using wuddisc::lower;
using wuddisc::upath;
using wuddisc::ustr;

struct Source {
    std::unique_ptr<wuddisc::Image> image;
    std::map<std::string, const wuddisc::File*> files;           // by lower-case path: content/common/...
    std::map<std::string, std::map<std::string, bool>> folders;  // lower-case folder -> name as on the disc, is it a folder
    int64_t modified = 0;
    std::string problem;
};

void (*g_report)(const char*) = nullptr;
void report(const std::string& text) {
    if (g_report) g_report(text.c_str());
}

int64_t modified_on_disk(const fs::path& p) {
#ifdef _WIN32
    struct _stat64 st;
    return _wstat64(p.c_str(), &st) == 0 ? (int64_t)st.st_mtime : 0;
#else
    struct stat st;
    return stat(p.c_str(), &st) == 0 ? (int64_t)st.st_mtime : 0;
#endif
}

struct List {
    fs::path image;
    std::vector<fs::path> keys;
    std::string title;
};
List read_list(const fs::path& p) {
    List named;
    std::ifstream f(p, std::ios::binary);
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t at = line.find('=');
        if (at == std::string::npos) continue;
        const std::string name = line.substr(0, at), value = line.substr(at + 1);
        if (name == "image") named.image = upath(value);
        else if (name == "keys") named.keys.push_back(p.parent_path() / upath(value));  // a bare name lies in the game folder
        else if (name == "title") named.title = value;
    }
    return named;
}

void index(Source& s) {
    for (const auto& f : s.image->files()) {
        if (lower(f.path).rfind("content/", 0) != 0) continue;
        s.files[lower(f.path)] = &f;
        bool folder = false;
        for (std::string at = f.path; !at.empty();) {
            const size_t slash = at.find_last_of('/');
            const std::string parent = slash == std::string::npos ? "" : at.substr(0, slash);
            if (!s.folders[lower(parent)].emplace(at.substr(slash == std::string::npos ? 0 : slash + 1), folder).second) break;
            at = parent, folder = true;
        }
    }
}

std::unique_ptr<Source> open_source(const fs::path& list) {
    auto s = std::make_unique<Source>();
    const List named = read_list(list);
    const fs::path& image = named.image;
    std::error_code ec;
    if (!fs::is_regular_file(image, ec)) {
        s->problem = "The game's disc image is not there: " + ustr(image);
        return s;
    }
    try {
        if (wuddisc::is_archive(image)) {
            s->image = wuddisc::open_archive(image, named.title);
        } else {
            wuddisc::Keys keys;
            for (const auto& file : named.keys) {
                if (fs::is_regular_file(file, ec)) continue;
                s->problem = "The key file is not there: " + ustr(file);
                return s;
            }
            if (!wuddisc::find_keys(image, named.keys, keys)) {
                s->problem = "The key files have no key for this disc image: " + ustr(image);
                return s;
            }
            s->image = wuddisc::open_disc(image, keys);
        }
    } catch (const wuddisc::Fail& e) {
        s->problem = e.msg;
        return s;
    }
    index(*s);
    s->modified = modified_on_disk(image);
    report("the game is read from " + ustr(image.filename()) + " (" + std::to_string(s->files.size()) + " files)");
    return s;
}

// The image of one game folder, opened once; null for a folder without a content.txt.
const Source* source_of(const fs::path& game) {
    static std::mutex mutex;
    static std::map<fs::path, std::unique_ptr<Source>> opened;
    std::lock_guard<std::mutex> lock(mutex);
    if (const auto it = opened.find(game); it != opened.end()) return it->second.get();
    const fs::path list = game / "content.txt";
    std::error_code ec;
    if (!fs::is_regular_file(list, ec)) return nullptr;
    auto& s = opened[game] = open_source(list);
    if (!s->problem.empty()) report(s->problem);
    return s.get();
}

// <game>/content/... -> its image and the lower-case path there
const Source* locate(const fs::path& path, std::string& inside) {
    const std::string p = ustr(path.lexically_normal().generic_string()), low = lower(p);
    for (size_t at = low.rfind("content"); at != std::string::npos; at = at ? low.rfind("content", at - 1) : std::string::npos) {
        const size_t end = at + strlen("content");
        if ((at > 0 && low[at - 1] != '/') || (end < low.size() && low[end] != '/')) continue;
        const Source* s = source_of(at ? upath(p.substr(0, at - 1)) : fs::path("."));
        if (!s) continue;
        inside = low.substr(at);
        while (!inside.empty() && inside.back() == '/') inside.pop_back();
        return s;
    }
    return nullptr;
}

const wuddisc::File* find(const fs::path& path, const Source*& s) {
    std::string inside;
    s = locate(path, inside);
    if (!s) return nullptr;
    const auto it = s->files.find(inside);
    return it == s->files.end() ? nullptr : it->second;
}

class DiskFile : public File {
public:
    explicit DiskFile(const fs::path& p) : f_(p) {}
    bool is_open() const { return f_.is_open(); }
    uint64_t size() const override { return f_.size(); }
    size_t read(uint64_t at, void* dst, size_t n) const override {
        if (at >= f_.size()) return 0;
        n = (size_t)std::min<uint64_t>(n, f_.size() - at);
        return f_.read(at, (uint8_t*)dst, n) ? n : 0;
    }

private:
    wudfile::RandomFile f_;
};

class ImageFile : public File {
public:
    ImageFile(const wuddisc::Image& image, const wuddisc::File& f) : image_(image), f_(f) {}
    uint64_t size() const override { return f_.size; }
    size_t read(uint64_t at, void* dst, size_t n) const override {
        if (at >= f_.size) return 0;
        n = (size_t)std::min<uint64_t>(n, f_.size - at);
        try {
            image_.read(f_, at, (uint8_t*)dst, n);
        } catch (const wuddisc::Fail& e) {
            report(f_.path + ": " + e.msg);
            return 0;
        }
        return n;
    }

private:
    const wuddisc::Image& image_;
    const wuddisc::File& f_;
};

class Buffer : public std::streambuf {
public:
    explicit Buffer(std::shared_ptr<const File> f) : f_(std::move(f)) {}

protected:
    int_type underflow() override {
        const size_t n = f_->read(next_, piece_, sizeof piece_);
        next_ += n;
        setg(piece_, piece_, piece_ + n);
        return n ? traits_type::to_int_type(piece_[0]) : traits_type::eof();
    }
    std::streamsize xsgetn(char* dst, std::streamsize want) override {
        const std::streamsize kept = std::min<std::streamsize>(want, egptr() - gptr());
        std::copy(gptr(), gptr() + kept, dst);
        gbump((int)kept);
        if (kept == want) return want;
        const size_t n = f_->read(next_, dst + kept, (size_t)(want - kept));
        next_ += n;
        return kept + (std::streamsize)n;
    }
    pos_type seekoff(off_type off, std::ios_base::seekdir from, std::ios_base::openmode) override {
        const off_type here = (off_type)next_ - (egptr() - gptr());
        const off_type to = off + (from == std::ios_base::beg ? 0 : from == std::ios_base::cur ? here : (off_type)f_->size());
        if (to < 0) return pos_type(off_type(-1));
        if (to == here) return to;
        next_ = (uint64_t)to;
        setg(piece_, piece_, piece_);
        return to;
    }
    pos_type seekpos(pos_type to, std::ios_base::openmode which) override { return seekoff(off_type(to), std::ios_base::beg, which); }

private:
    std::shared_ptr<const File> f_;
    uint64_t next_ = 0;  // where the file is read next: the end of what piece_ holds
    char piece_[32 * 1024];
};

}  // namespace

void set_report(void (*report)(const char*)) { g_report = report; }

std::shared_ptr<const File> open_in_image(const fs::path& path) {
    std::error_code ec;
    if (fs::exists(path, ec)) return nullptr;
    const Source* s = nullptr;
    const wuddisc::File* f = find(path, s);
    return f ? std::make_shared<ImageFile>(*s->image, *f) : nullptr;
}

std::shared_ptr<const File> open(const fs::path& path) {
    if (auto f = std::make_shared<DiskFile>(path); f->is_open()) return f;
    return open_in_image(path);
}

bool is_file(const fs::path& path) {
    std::error_code ec;
    const Source* s = nullptr;
    return fs::is_regular_file(path, ec) || (!fs::exists(path, ec) && find(path, s));
}

bool is_folder(const fs::path& path) {
    std::error_code ec;
    std::string inside;
    if (fs::is_directory(path, ec)) return true;
    const Source* s = locate(path, inside);
    return s && s->folders.count(inside);
}

uint64_t file_size(const fs::path& path) {
    std::error_code ec;
    const Source* s = nullptr;
    if (fs::is_regular_file(path, ec)) return fs::file_size(path, ec);
    const wuddisc::File* f = find(path, s);
    return f ? f->size : 0;
}

int64_t modified(const fs::path& path) {
    if (const int64_t t = modified_on_disk(path)) return t;
    const Source* s = nullptr;
    return find(path, s) ? s->modified : 0;
}

std::vector<fs::path> list(const fs::path& dir) {
    std::map<std::string, fs::path> names;  // without case, the folder's own files over the image's
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) names[lower(ustr(it->path().filename()))] = it->path();
    std::string inside;  // empty: the game folder itself, which holds the image's content
    const Source* s = locate(dir, inside);
    if (!s) s = source_of(dir);
    if (s && s->folders.count(inside))
        for (const auto& [name, folder] : s->folders.at(inside)) names.emplace(lower(name), dir / upath(name));
    std::vector<fs::path> out;
    for (auto& [name, path] : names) out.push_back(path);
    return out;
}

Stream::Stream(const fs::path& path) : std::istream(nullptr) {
    if (auto f = open(path)) {
        buffer_ = std::make_unique<Buffer>(std::move(f));
        rdbuf(buffer_.get());  // clears the state
    } else {
        setstate(std::ios::failbit);
    }
}
Stream::~Stream() { rdbuf(nullptr); }

std::string problem(const fs::path& game) {
    const Source* s = source_of(game.lexically_normal());
    return s ? s->problem : std::string();
}

}  // namespace game_files
