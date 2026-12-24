// wwhd-extract: reads the game from a Wii U disc image (.wud/.wux) or a Cemu Wii U archive (.wua)
// and extracts it; used by the installer.
//
// The reading is disc.h's, which the game itself uses too; this is its command line.
// Cemu archives: ZArchive files (zarchive.h), already decrypted, so no keys; one folder per title
// (<title id>_v<version>, e.g. 0005000010143500_v0 for the game, 0005000e10143500_v.. for an update).
//
// usage:
//   wwhd-extract [KEYS] [--progress] info    IMAGE          check the keys, print the title
//   wwhd-extract [KEYS]              list    IMAGE          list the game partition's files
//   wwhd-extract [KEYS] [--progress] extract IMAGE OUTDIR   extract the game partition
//   wwhd-extract [--title T]         info    ARCHIVE.wua    list the titles (and the selected one)
//   wwhd-extract                     list    ARCHIVE.wua    list all files
//   wwhd-extract [--title T] [--progress] extract ARCHIVE.wua OUTDIR
//                                   check the archive's SHA-256, then extract one title's folder
//                                   (code, content, meta) into OUTDIR
//   wwhd-extract [KEYS] [--title T]  cat     IMAGE PATH...  the files' bytes, one after the other, on stdout
//   wwhd-extract [KEYS] [--title T]  compare IMAGE DIR      every selected file against its copy below DIR
//
// KEYS (no keys are included in this project; they come from your own console):
//   --disc-key FILE     the disc key (default: IMAGE with the extension replaced by .key)
//   --common-key FILE   the Wii U common key (default: WIIU_COMMON_KEY environment variable,
//                       then common.key next to IMAGE or in the current directory)
//   --keys-txt FILE     both, out of a Cemu keys.txt; repeatable, and a file with one key is taken too
//   --keys-stdin        read "disc <32 hex digits>" / "common <32 hex digits>" lines from stdin
// A key file holds 16 raw bytes or 32 hex digits (whitespace ignored). Keys are never printed.
// --title T: a title id (16 hex digits; the highest version of it is used) or a folder name
// (0005000010143500_v0). Without it an archive with a single title uses that one.
// --only GLOB (repeatable): extract only the files whose path in the title (code/..., content/...,
// meta/...) matches one of the patterns, without case; '*' matches any run of characters ('/' too),
// '?' one character. The setup uses it to take only the language files of a second disc
// (content/Common/Pack/permanent_2d_*.pack, meta/meta.xml).
//
// info on an archive prints "format wua", one "title ID VERSION FOLDER FILES BYTES" line per title
// folder, and for the selected title "selected FOLDER", "title_id", "version", "files", "bytes".
// extract --progress prints "phase verify" / "phase extract", each followed by "progress DONE TOTAL".
//
// Exit codes: 0 ok, 2 usage, 3 disc key missing/malformed, 4 disc key does not match the image,
// 5 common key missing/malformed, 6 common key wrong, 7 not a Wii U disc image or archive / unreadable,
// 8 corrupt image or archive (hash mismatch), 9 cannot write output (disk full, permissions),
// 10 the archive does not contain the requested title (or several titles and no --title),
// 11 compare found a difference.
#include "disc.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <io.h>
#endif

namespace fs = std::filesystem;
using namespace wuddisc;

namespace {

constexpr int CANNOT_WRITE = 9, DIFFERENT = 11;

[[noreturn]] void fail(int code, const std::string& msg) { throw Fail{code, msg}; }

bool read_small_file(const fs::path& p, std::string& out) {
    std::error_code ec;
    if (!fs::is_regular_file(p, ec)) return false;
    if (fs::file_size(p, ec) > 4096) return false;
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

void load_key_file(const fs::path& p, Key& k, int code, const char* what) {
    std::string d;
    if (!read_small_file(p, d)) fail(code, std::string(what) + " not found or unreadable: " + ustr(p));
    if (!parse_key(d, k))
        fail(code, std::string(what) + " in " + ustr(p) +
                       " is malformed: expected 16 raw bytes or one line of 32 hex digits");
}

// case-insensitive glob: '*' any run of characters (also '/'), '?' one character
bool glob_match(const std::string& pat, const std::string& s) {
    size_t p = 0, i = 0, star = std::string::npos, mark = 0;
    while (i < s.size()) {
        if (p < pat.size() && (pat[p] == '?' || tolower((unsigned char)pat[p]) == tolower((unsigned char)s[i]))) {
            p++, i++;
        } else if (p < pat.size() && pat[p] == '*') {
            star = p++, mark = i;
        } else if (star != std::string::npos) {
            p = star + 1, i = ++mark;
        } else {
            return false;
        }
    }
    while (p < pat.size() && pat[p] == '*') p++;
    return p == pat.size();
}

// --only patterns: empty extracts everything
std::vector<std::string> g_only;
bool wanted(const std::string& path) {
    if (g_only.empty()) return true;
    for (auto& g : g_only)
        if (glob_match(g, path)) return true;
    return false;
}

// "progress DONE TOTAL" lines, one every 32 MiB
class Progress {
public:
    Progress(bool on, uint64_t total) : on_(on), total_(total) { print(); }
    void add(uint64_t n) {
        done_ += n;
        if (done_ - printed_ >= (32u << 20)) print();
    }
    void end() { print(); }

private:
    void print() {
        printed_ = done_;
        if (on_) printf("progress %llu %llu\n", (unsigned long long)done_, (unsigned long long)total_), fflush(stdout);
    }
    bool on_;
    uint64_t total_, done_ = 0, printed_ = 0;
};

void each_piece(const Image& image, const File& f, const std::function<void(const uint8_t*, uint64_t)>& out) {
    std::vector<uint8_t> piece(std::min<uint64_t>(f.size, 1 << 20));
    for (uint64_t at = 0; at < f.size;) {
        const uint64_t n = std::min<uint64_t>(piece.size(), f.size - at);
        image.read(f, at, piece.data(), n);
        out(piece.data(), n);
        at += n;
    }
}

std::vector<File> wanted_files(const Image& image, uint64_t& bytes) {
    std::vector<File> files;
    bytes = 0;
    for (auto& f : image.files())
        if (wanted(f.path)) files.push_back(f), bytes += f.size;
    return files;
}

int extract(const Image& image, const fs::path& out, bool progress) {
    uint64_t total = 0;
    const auto files = wanted_files(image, total);
    Progress shown(progress, total);
    for (auto& f : files) {
        const fs::path dst = out / upath(f.path);
        std::error_code ec;
        fs::create_directories(dst.parent_path(), ec);
        if (ec) fail(CANNOT_WRITE, "cannot create " + ustr(dst.parent_path()) + ": " + ec.message());
        std::ofstream o(dst, std::ios::binary | std::ios::trunc);
        if (!o) fail(CANNOT_WRITE, "cannot write " + ustr(dst));
        each_piece(image, f, [&](const uint8_t* p, uint64_t n) {
            o.write((const char*)p, (std::streamsize)n);
            if (!o) fail(CANNOT_WRITE, "cannot write " + ustr(dst) + " (disk full?)");
            shown.add(n);
        });
        o.close();
        if (!o) fail(CANNOT_WRITE, "cannot write " + ustr(dst) + " (disk full?)");
        if (!progress) fprintf(stderr, "%s\n", f.path.c_str());
    }
    shown.end();
    return 0;
}

int cat(const Image& image, const std::vector<std::string>& paths) {
    for (auto& path : paths) {
        const auto f = std::find_if(image.files().begin(), image.files().end(), [&](const File& x) { return x.path == path; });
        if (f == image.files().end()) fail(NOT_AN_IMAGE, "the game has no file " + path);
        each_piece(image, *f, [](const uint8_t* p, uint64_t n) {
            if (fwrite(p, 1, (size_t)n, stdout) != n) fail(CANNOT_WRITE, "cannot write the output");
        });
    }
    if (fflush(stdout) != 0) fail(CANNOT_WRITE, "cannot write the output");
    return 0;
}

int compare(const Image& image, const fs::path& dir, bool progress) {
    uint64_t total = 0, different = 0;
    const auto files = wanted_files(image, total);
    Progress shown(progress, total);
    std::vector<uint8_t> copy(1 << 20);
    for (auto& f : files) {
        const fs::path path = dir / upath(f.path);
        std::error_code ec;
        std::ifstream i(path, std::ios::binary);
        bool same = i && fs::file_size(path, ec) == f.size && !ec;
        each_piece(image, f, [&](const uint8_t* p, uint64_t n) {
            if (same) same = i.read((char*)copy.data(), (std::streamsize)n) && memcmp(p, copy.data(), (size_t)n) == 0;
            shown.add(n);
        });
        if (!same) different++, printf("different %s\n", f.path.c_str());
    }
    shown.end();
    printf("files %zu\nbytes %llu\ndifferent %llu\n", files.size(), (unsigned long long)total, (unsigned long long)different);
    return different ? DIFFERENT : 0;
}

int archive_info(const fs::path& path, const std::string& title) {
    const auto titles = archive_titles(path);
    const Title* t = pick_title(titles, title);
    printf("format wua\n");
    for (auto& x : titles)
        printf("title %s %u %s %llu %llu\n", x.id.c_str(), x.version, x.folder.c_str(), (unsigned long long)x.files,
               (unsigned long long)x.bytes);
    if (t)
        printf("selected %s\ntitle_id %s\nversion %u\nfiles %llu\nbytes %llu\n", t->folder.c_str(), t->id.c_str(), t->version,
               (unsigned long long)t->files, (unsigned long long)t->bytes);
    fflush(stdout);
    if (!t && (titles.empty() || !title.empty())) open_archive(path, title);  // says what is missing
    return 0;  // several titles, none asked for: the list is the answer
}

void check_archive(const fs::path& path, bool progress) {
    if (progress) printf("phase verify\n");
    uint64_t last = 0;
    const bool ok = verify_archive(path, [&](uint64_t done, uint64_t total) {
        if (!progress || (done != 0 && done != total && done - last < (32u << 20))) return;
        last = done;
        printf("progress %llu %llu\n", (unsigned long long)done, (unsigned long long)total), fflush(stdout);
    });
    if (!ok) fail(DAMAGED, "the archive is damaged: its SHA-256 does not match (incomplete download or copy, or a disk error)");
    if (progress) printf("phase extract\n");
}

std::vector<std::string> get_args(int argc, char** argv) {
    std::vector<std::string> a;
#ifdef _WIN32
    (void)argc, (void)argv;
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 0; i < n; i++) {
        int len = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, nullptr, 0, nullptr, nullptr);
        std::string s(len > 0 ? len - 1 : 0, '\0');
        if (len > 1) WideCharToMultiByte(CP_UTF8, 0, w[i], -1, s.data(), len, nullptr, nullptr);
        a.push_back(s);
    }
    LocalFree(w);
#else
    for (int i = 0; i < argc; i++) a.push_back(argv[i]);
#endif
    return a;
}

int usage() {
    fprintf(stderr,
            "usage: wwhd-extract [--disc-key FILE] [--common-key FILE] [--keys-txt FILE] [--keys-stdin] [--title ID]\n"
            "                    [--progress] [--only GLOB]... COMMAND\n"
            "commands, for a disc image (.wud, .wux; needs keys) or a Cemu archive (.wua; --title chooses the game):\n"
            "  info IMAGE            the title, its files and bytes\n"
            "  list IMAGE            every file with its size\n"
            "  extract IMAGE OUTDIR  write the files below OUTDIR\n"
            "  cat IMAGE PATH...     the files' bytes on stdout\n"
            "  compare IMAGE DIR     every file against its copy below DIR\n");
    return 2;
}

struct KeySources {
    std::string disc, common;
    std::vector<fs::path> key_files;
    bool from_stdin = false;
};

Keys load_keys(const fs::path& img, const KeySources& from) {
    Keys keys;
    if (!from.key_files.empty()) {
        for (const auto& file : from.key_files)
            if (!fs::is_regular_file(file)) fail(DISC_KEY_MISSING, "no key file " + ustr(file));
        if (find_keys(img, from.key_files, keys)) return keys;
        if (!keys.disc.set) open_disc(img, keys);  // says when the image itself is at fault
        fail(keys.disc.set ? COMMON_KEY_MISSING : DISC_KEY_MISSING,
             std::string("the key file holds no ") + (keys.disc.set ? "Wii U common key" : "key of this disc"));
    }
    if (from.from_stdin) {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto sp = line.find(' ');
            if (sp == std::string::npos) continue;
            std::string which = line.substr(0, sp), val = line.substr(sp + 1);
            if (which == "disc" && !parse_key(val, keys.disc)) fail(3, "the disc key is malformed: expected 32 hex digits");
            if (which == "common" && !parse_key(val, keys.common))
                fail(5, "the Wii U common key is malformed: expected 32 hex digits");
        }
    }
    if (!keys.disc.set) {
        fs::path p = from.disc.empty() ? fs::path(img).replace_extension(".key") : upath(from.disc);
        if (from.disc.empty() && !fs::exists(p))
            fail(3, "disc key not found: expected " + ustr(p) + " (16 raw bytes or 32 hex digits)");
        load_key_file(p, keys.disc, 3, "disc key");
    }
    if (!keys.common.set) {
        if (!from.common.empty()) {
            load_key_file(upath(from.common), keys.common, 5, "Wii U common key");
        } else if (const char* env = getenv("WIIU_COMMON_KEY"); env && *env) {
            if (!parse_key(env, keys.common)) fail(5, "WIIU_COMMON_KEY is malformed: expected 32 hex digits");
        } else {
            std::error_code ec;
            for (fs::path d : {fs::absolute(img, ec).parent_path(), fs::current_path(ec)}) {
                fs::path p = d / "common.key";
                if (fs::is_regular_file(p, ec)) {
                    load_key_file(p, keys.common, 5, "Wii U common key");
                    break;
                }
            }
            if (!keys.common.set)
                fail(5, "Wii U common key not found: use --common-key FILE, WIIU_COMMON_KEY, or common.key next to "
                        "the image");
        }
    }

    return keys;
}

int run(const std::vector<std::string>& args) {
    std::string title;
    KeySources from;
    bool progress = false;
    std::vector<std::string> pos;
    for (size_t i = 1; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--disc-key" && i + 1 < args.size()) from.disc = args[++i];
        else if (a == "--common-key" && i + 1 < args.size()) from.common = args[++i];
        else if (a == "--keys-txt" && i + 1 < args.size()) from.key_files.push_back(upath(args[++i]));
        else if (a == "--title" && i + 1 < args.size()) title = args[++i];
        else if (a == "--only" && i + 1 < args.size()) g_only.push_back(args[++i]);
        else if (a == "--keys-stdin") from.from_stdin = true;
        else if (a == "--progress") progress = true;
        else if (a == "-h" || a == "--help") return usage(), 0;
        else if (a.size() > 1 && a[0] == '-') return usage();
        else pos.push_back(a);
    }
    if (pos.size() < 2) return usage();
    const std::string& cmd = pos[0];
    const bool alone = cmd == "info" || cmd == "list", folder = cmd == "extract" || cmd == "compare";
    if (!(alone && pos.size() == 2) && !(folder && pos.size() == 3) && !(cmd == "cat" && pos.size() >= 3)) return usage();

    const fs::path img = upath(pos[1]);
    std::unique_ptr<Image> image;
    // a Cemu archive is known by its footer, whatever its name; one named .wua without it says what is wrong
    if (is_archive(img) || lower(ustr(img.extension())) == ".wua") {
        std::error_code ec;
        if (!fs::is_regular_file(img, ec)) fail(NOT_AN_IMAGE, "cannot open the archive " + ustr(img));
        if (cmd == "info") return archive_info(img, title);
        if (cmd == "list") {
            for (auto& f : archive_files(img)) printf("%10llu  %s\n", (unsigned long long)f.second, f.first.c_str());
            return 0;
        }
        image = open_archive(img, title);
        if (cmd == "extract") check_archive(img, progress);
    } else {
        Keys keys = load_keys(img, from);
        image = open_disc(img, keys);
        keys = {};
        uint64_t bytes = 0;
        for (auto& f : image->files()) bytes += f.size;
        if (cmd == "info")
            return printf("title_id %s\nfiles %zu\nbytes %llu\n", image->title_id().c_str(), image->files().size(),
                          (unsigned long long)bytes),
                   0;
        if (cmd == "list") {
            fprintf(stderr, "title id %s\n", image->title_id().c_str());
            for (auto& f : image->files()) printf("%10llu  %s\n", (unsigned long long)f.size, f.path.c_str());
            return 0;
        }
    }
    if (cmd == "extract") return extract(*image, upath(pos[2]), progress);
    if (cmd == "compare") return compare(*image, upath(pos[2]), progress);
    return cat(*image, {pos.begin() + 2, pos.end()});
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    // info/list/--progress output is read by the setup: plain \n line endings on every platform
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    try {
        return run(get_args(argc, argv));
    } catch (const Fail& f) {
        fprintf(stderr, "error: %s\n", f.msg.c_str());
        return f.code;
    } catch (const std::exception& e) {
        fprintf(stderr, "error: %s\n", e.what());
        return 7;
    }
}
