#include "disc.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "crypto.h"
#include "random_file.h"
#include "zarchive.h"

namespace fs = std::filesystem;
using namespace wudcrypto;

namespace wuddisc {

fs::path upath(const std::string& s) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(s.begin(), s.end()));
#else
    return fs::u8path(s);
#endif
}

std::string ustr(const fs::path& p) {
    auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

std::string lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

namespace {

constexpr uint64_t SECTOR = 0x8000;
constexpr uint64_t HASHED_BLOCK = 0x10000;  // 1 KiB of hashes, 63 KiB of data
constexpr uint64_t HASHES = 0x400;

[[noreturn]] void fail(int code, const std::string& msg) { throw Fail{code, msg}; }

uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }
uint32_t le32(const uint8_t* p) { return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0]; }
uint64_t le64(const uint8_t* p) { return ((uint64_t)le32(p + 4) << 32) | le32(p); }

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// a name that is safe as one path component on every system
bool safe_name(const std::string& n) {
    if (n.empty() || n == "." || n == "..") return false;
    for (char c : n)
        if (c == '/' || c == '\\' || c == ':' || c == '\0') return false;
    return true;
}

// ---- the disc: a plain image, or a .wux, which keeps equal sectors once

class Wud {
public:
    explicit Wud(const fs::path& p) : f_(p) {
        if (!f_.is_open()) fail(NOT_AN_IMAGE, "cannot open the disc image " + ustr(p));
        uint8_t hdr[32] = {};
        if (!f_.read(0, hdr, 32)) fail(NOT_AN_IMAGE, "the disc image is too small");
        size_ = f_.size();
        if (le32(hdr) != 0x30585557 || le32(hdr + 4) != 0x1099D02E) return;  // "WUX0"
        sector_size_ = le32(hdr + 8);
        size_ = le64(hdr + 16);
        if (sector_size_ < 0x100 || sector_size_ > 0x1000000 || size_ == 0 || size_ > (1ull << 40))
            fail(NOT_AN_IMAGE, "corrupt .wux header");
        const uint64_t n = (size_ + sector_size_ - 1) / sector_size_;
        std::vector<uint8_t> raw(n * 4);
        if (!f_.read(32, raw.data(), raw.size())) fail(NOT_AN_IMAGE, "truncated .wux index");
        index_.resize(n);
        for (uint64_t i = 0; i < n; i++) index_[i] = le32(&raw[i * 4]);
        first_sector_ = (32 + 4 * n + sector_size_ - 1) / sector_size_ * sector_size_;
    }
    uint64_t size() const { return size_; }

    void read(uint64_t offset, uint8_t* dst, uint64_t length) const {
        if (offset > size_ || length > size_ - offset) fail(NOT_AN_IMAGE, "read beyond the end of the disc image (truncated dump?)");
        while (length > 0) {
            uint64_t at = offset, n = length;
            if (sector_size_) {
                const uint64_t within = offset % sector_size_, sector = offset / sector_size_;
                at = first_sector_ + (uint64_t)index_[sector] * sector_size_ + within;
                n = std::min(length, sector_size_ - within);
                for (uint64_t next = sector + 1; n < length && index_[next] == index_[next - 1] + 1; next++)
                    n = std::min(length, n + sector_size_);
            }
            if (!f_.read(at, dst, n)) fail(NOT_AN_IMAGE, "the disc image is truncated or unreadable");
            dst += n, offset += n, length -= n;
        }
    }

private:
    wudfile::RandomFile f_;
    uint64_t sector_size_ = 0, size_ = 0, first_sector_ = 0;
    std::vector<uint32_t> index_;
};

// ---- one partition: its file table and its clusters of encrypted blocks

struct Entry {
    std::string path;
    bool is_dir;
    uint8_t flags;
    uint16_t cluster;
    uint64_t position, size;
};

class Partition {
public:
    // not ok: the table's magic is wrong, so the key is; the caller knows which one it was
    Partition(const Wud& w, uint64_t base, const uint8_t k[16]) : wud_(w), base_(base), key_(k) {
        uint8_t ph[0x20];
        wud_.read(base, ph, sizeof ph);
        const uint32_t size = be32(ph + 0x14);
        const uint64_t at = (uint64_t)be32(ph + 0x18) * SECTOR;
        if (size < 0x20 || size > 0x4000000) return;
        std::vector<uint8_t> d((size + 15) & ~15ull);
        wud_.read(base + at, d.data(), d.size());
        uint8_t iv[16] = {};
        aes128_cbc_decrypt(key_, iv, d.data(), d.size());
        d.resize(size);
        if (be32(&d[0]) != 0x46535400) return;  // "FST\0"
        parse(d);
        ok = true;
    }

    bool ok = false;
    std::vector<Entry> entries;

    uint64_t block_size(uint32_t cluster) const { return hashed(cluster) ? HASHED_BLOCK - HASHES : SECTOR; }

    std::vector<uint8_t> load(uint32_t cluster, uint64_t index) const {
        const uint64_t start = base_ + (uint64_t)clusters_[cluster].offset * SECTOR;
        uint8_t iv[16] = {};
        if (!hashed(cluster)) {  // CBC over the whole cluster, which starts from its number
            std::vector<uint8_t> data(SECTOR);
            iv[0] = (uint8_t)(cluster >> 8);
            iv[1] = (uint8_t)cluster;
            if (index) wud_.read(start + index * SECTOR - 16, iv, 16);
            wud_.read(start + index * SECTOR, data.data(), data.size());
            aes128_cbc_decrypt(key_, iv, data.data(), data.size());
            return data;
        }
        std::vector<uint8_t> raw(HASHED_BLOCK);
        wud_.read(start + index * HASHED_BLOCK, raw.data(), raw.size());
        aes128_cbc_decrypt(key_, iv, raw.data(), HASHES);
        uint8_t hash[20], digest[20];
        memcpy(hash, raw.data() + (index % 16) * 20, 20);
        memcpy(iv, hash, 16);
        raw.erase(raw.begin(), raw.begin() + HASHES);
        aes128_cbc_decrypt(key_, iv, raw.data(), raw.size());
        sha1(raw.data(), raw.size(), digest);
        if (memcmp(digest, hash, 20) != 0)
            fail(DAMAGED, "hash mismatch in block " + std::to_string(index) + " of part " + std::to_string(cluster) +
                              ": the disc image is damaged");
        return raw;
    }

private:
    struct Cluster {
        uint32_t offset;
        uint8_t hash_mode;
    };
    bool hashed(uint32_t cluster) const { return clusters_[cluster].hash_mode == 2; }

    void parse(const std::vector<uint8_t>& d) {
        auto need = [&](uint64_t end) {
            if (end > d.size()) fail(NOT_AN_IMAGE, "corrupt file table");
        };
        const uint32_t factor = be32(&d[4]), nclusters = be32(&d[8]);
        const uint64_t table = 0x20 + (uint64_t)nclusters * 0x20;
        need(table + 0x10);
        for (uint32_t i = 0; i < nclusters; i++) clusters_.push_back({be32(&d[0x20 + i * 0x20]), d[0x20 + i * 0x20 + 0x14]});
        const uint32_t count = be32(&d[table + 8]);
        const uint64_t names = table + (uint64_t)count * 0x10;
        need(names);
        auto name_at = [&](uint32_t o) {
            const uint64_t s = names + o;
            need(s + 1);
            uint64_t e = s;
            while (e < d.size() && d[e]) e++;
            return std::string((const char*)&d[s], (size_t)(e - s));
        };
        std::vector<std::pair<std::string, uint32_t>> folders{{"", count}};
        for (uint32_t i = 0; i < count; i++) {
            while (folders.size() > 1 && i >= folders.back().second) folders.pop_back();
            const uint8_t* p = &d[table + (uint64_t)i * 0x10];
            Entry e;
            e.flags = p[0];
            const std::string name = i ? name_at(be32(p) & 0xFFFFFF) : "";
            if (i && !safe_name(name)) fail(NOT_AN_IMAGE, "unsafe path in the file table: " + name);
            e.path = folders.back().first.empty() ? name : folders.back().first + "/" + name;
            e.is_dir = e.flags & 1;
            e.position = (uint64_t)be32(p + 4) * factor;
            e.size = be32(p + 8);
            e.cluster = be16(p + 14);
            if (!e.is_dir && e.cluster >= clusters_.size()) fail(NOT_AN_IMAGE, "corrupt file table (cluster index)");
            if (e.is_dir && i) folders.push_back({e.path, (uint32_t)e.size});
            entries.push_back(std::move(e));
        }
    }

    const Wud& wud_;
    uint64_t base_;
    Aes128Dec key_;
    std::vector<Cluster> clusters_;
};

class Disc : public Image {
public:
    Disc(const fs::path& image, const Keys& keys) : wud_(image) {
        uint8_t magic[4];
        if (wud_.size() < SECTOR * 4) fail(NOT_AN_IMAGE, "not a Wii U disc image (too small)");
        wud_.read(SECTOR * 2, magic, 4);
        if (be32(magic) != 0xCC549EB9) fail(NOT_AN_IMAGE, "not a Wii U disc image (.wud/.wux): " + ustr(image));
        if (!keys.disc.set) fail(DISC_KEY_MISSING, "no disc key given");
        std::vector<uint8_t> pt(SECTOR);
        wud_.read(SECTOR * 3, pt.data(), SECTOR);
        uint8_t iv[16] = {};
        aes128_cbc_decrypt(Aes128Dec(keys.disc.b), iv, pt.data(), pt.size());
        if (be32(&pt[0]) != 0xCCA6E67B)
            fail(DISC_KEY_WRONG, "the disc key does not match this disc image (it must be the key dumped together with this "
                                 "disc: 16 raw bytes or 32 hex digits)");
        const uint32_t count = be32(&pt[0x1C]);
        if (count == 0 || count > 15) fail(NOT_AN_IMAGE, "corrupt partition table");
        int system = -1, game = -1;
        for (int i = (int)count - 1; i >= 0; i--) {
            if (!memcmp(&pt[0x800 + i * 0x80], "SI", 2)) system = i;
            if (!memcmp(&pt[0x800 + i * 0x80], "GM", 2)) game = i;
        }
        if (system < 0 || game < 0) fail(NOT_AN_IMAGE, "the disc has no system/game partition");
        auto address = [&](int i) { return (uint64_t)be32(&pt[0x800 + i * 0x80 + 0x20]) * SECTOR; };

        const Partition si(wud_, address(system), keys.disc.b);
        if (!si.ok) fail(DISC_KEY_WRONG, "the disc key does not decrypt the system partition (wrong key or damaged image)");
        char name[32];
        snprintf(name, sizeof name, "%02x/title.tik", game);
        auto ticket = std::find_if(si.entries.begin(), si.entries.end(), [&](const Entry& e) { return !e.is_dir && e.path == name; });
        if (ticket == si.entries.end()) fail(NOT_AN_IMAGE, "the disc has no ticket for its game partition");
        if (ticket->size < 0x1E4) fail(NOT_AN_IMAGE, "corrupt ticket");
        std::vector<uint8_t> tik;
        const uint64_t unit = si.block_size(ticket->cluster), within = ticket->position % unit;
        for (uint64_t b = ticket->position / unit; tik.size() < within + 0x1E4; b++) {
            const auto block = si.load(ticket->cluster, b);
            tik.insert(tik.end(), block.begin(), block.end());
        }
        const uint8_t* t = tik.data() + within;
        char id[17];
        for (int i = 0; i < 8; i++) snprintf(id + 2 * i, 3, "%02x", t[0x1DC + i]);
        title_id_ = id;
        if (!keys.common.set) fail(COMMON_KEY_MISSING, "no Wii U common key given");
        uint8_t title_key[16], title_iv[16] = {};
        memcpy(title_key, t + 0x1BF, 16);
        memcpy(title_iv, t + 0x1DC, 8);
        aes128_cbc_decrypt(Aes128Dec(keys.common.b), title_iv, title_key, 16);
        game_ = std::make_unique<Partition>(wud_, address(game), title_key);
        memset(title_key, 0, sizeof title_key);
        if (!game_->ok)
            fail(COMMON_KEY_WRONG, "the Wii U common key is wrong: the game partition could not be decrypted (the common key is "
                                   "the same for every Wii U; 16 raw bytes or 32 hex digits)");
        for (auto& e : game_->entries)
            if (!e.is_dir && !(e.flags & 0x80)) files_.push_back({e.path, e.size, e.cluster, e.position});
    }

private:
    uint64_t block_size(uint32_t space) const override { return game_->block_size(space); }
    Block load(uint32_t space, uint64_t index) const override { return game_->load(space, index); }

    Wud wud_;
    std::unique_ptr<Partition> game_;
};

// ---- Cemu Wii U archive (.wua)

// files below a folder, depth first: (path relative to the folder, node)
void walk(const zarchive::Reader& zr, uint32_t dir, const std::string& prefix, std::vector<std::pair<std::string, uint32_t>>& out,
          int depth = 0) {
    if (depth > 64) fail(NOT_AN_IMAGE, "corrupt archive (folders nested too deep)");
    for (uint32_t c : zr.children(dir)) {
        const auto& nd = zr.node(c);
        if (!safe_name(nd.name)) fail(NOT_AN_IMAGE, "unsafe path in the archive: " + prefix + nd.name);
        if (nd.is_file) out.push_back({prefix + nd.name, c});
        else walk(zr, c, prefix + nd.name + "/", out, depth + 1);
    }
}

template <class F>
auto checked(const fs::path& p, F&& f) {
    try {
        return f();
    } catch (const zarchive::Error& e) {
        fail(e.damaged ? DAMAGED : NOT_AN_IMAGE, e.msg + ": " + ustr(p));
    }
}

// title folders at the top of the archive: <16 hex digits>_v<decimal version>
std::vector<Title> titles_of(const zarchive::Reader& zr) {
    std::vector<Title> titles;
    for (uint32_t c : zr.children(zr.root())) {
        const auto& nd = zr.node(c);
        const std::string& n = nd.name;
        if (nd.is_file || n.size() < 19 || n.size() > 26 || lower(n.substr(16, 2)) != "_v" ||
            !std::all_of(n.begin(), n.begin() + 16, [](char ch) { return hex_digit(ch) >= 0; }) ||
            !std::all_of(n.begin() + 18, n.end(), [](char ch) { return ch >= '0' && ch <= '9'; }))
            continue;
        Title t{lower(n.substr(0, 16)), (unsigned)std::stoul(n.substr(18)), n, c};
        std::vector<std::pair<std::string, uint32_t>> files;
        walk(zr, c, "", files);
        for (auto& f : files) t.files++, t.bytes += zr.node(f.second).size;
        titles.push_back(t);
    }
    return titles;
}

class Archive : public Image {
public:
    Archive(const fs::path& p, const std::string& want) : zr_(p), path_(p) {
        const auto titles = titles_of(zr_);
        if (titles.empty()) fail(TITLE_MISSING, "the archive contains no Wii U title folders (named like 0005000010143500_v0)");
        const Title* t = pick_title(titles, want);
        if (!t && want.empty())
            fail(TITLE_MISSING, "the archive contains several titles (" + describe(titles) + "): choose one with --title");
        if (!t) fail(TITLE_MISSING, "the archive does not contain title " + want + " (it contains " + describe(titles) + ")");
        title_id_ = t->id;
        std::vector<std::pair<std::string, uint32_t>> files;
        walk(zr_, t->node, "", files);
        for (auto& f : files) files_.push_back({f.first, zr_.node(f.second).size, 0, zr_.node(f.second).offset});
    }

private:
    uint64_t block_size(uint32_t) const override { return zarchive::Reader::BLOCK; }
    Block load(uint32_t, uint64_t index) const override {
        return checked(path_, [&] { return zr_.block(index); });
    }

    zarchive::Reader zr_;
    fs::path path_;
};

}  // namespace

// ---- keys

bool parse_key(const std::string& data, Key& k) {
    if (data.size() == 16) {
        memcpy(k.b, data.data(), 16);
        return k.set = true;
    }
    std::string h;
    for (char c : data)
        if (!isspace((unsigned char)c)) h += c;
    if (h.size() == 34 && h[0] == '0' && (h[1] == 'x' || h[1] == 'X')) h = h.substr(2);
    if (h.size() != 32) return false;
    for (int i = 0; i < 16; i++) {
        const int hi = hex_digit(h[2 * i]), lo = hex_digit(h[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        k.b[i] = (uint8_t)(hi << 4 | lo);
    }
    return k.set = true;
}

bool find_keys(const fs::path& image, const std::vector<fs::path>& key_files, Keys& keys) {
    constexpr size_t KEY_FILE_LIMIT = 1 << 20, KEYS_LIMIT = 4096;
    std::vector<Key> all;
    for (const auto& path : key_files) {
        std::ifstream f(path, std::ios::binary);
        std::string text(KEY_FILE_LIMIT, '\0');
        f.read(text.data(), (std::streamsize)text.size());
        text.resize((size_t)f.gcount());
        Key k;
        if (parse_key(text, k)) {  // one key, raw or as text
            all.push_back(k);
            continue;
        }
        std::istringstream lines(text);
        for (std::string line; std::getline(lines, line) && all.size() < KEYS_LIMIT;)
            if (parse_key(line.substr(0, line.find('#')), k)) all.push_back(k);
    }
    auto result = [&](const Keys& k) {
        try {
            open_disc(image, k);
        } catch (const Fail& e) {
            return e.code;
        }
        return 0;
    };
    for (const Key& disc : all) {
        if (!keys.disc.set && result({disc, {}}) != COMMON_KEY_MISSING) continue;
        if (!keys.disc.set) keys.disc = disc;
        for (const Key& common : all)
            if (result({keys.disc, common}) == 0) {
                keys.common = common;
                return true;
            }
        return false;
    }
    return false;
}

// ---- reading

std::shared_ptr<const Image::Block> Image::block(uint32_t space, uint64_t index) const {
    const Name name{space, index};
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (auto it = where_.find(name); it != where_.end()) {
            kept_.splice(kept_.begin(), kept_, it->second);
            return it->second->second;
        }
    }
    auto made = std::make_shared<const Block>(load(space, index));
    std::lock_guard<std::mutex> lk(mutex_);
    if (where_.count(name)) return made;
    kept_.push_front({name, made});
    where_[name] = kept_.begin();
    if (kept_.size() > KEPT) {
        where_.erase(kept_.back().first);
        kept_.pop_back();
    }
    return made;
}

void Image::read(const File& f, uint64_t offset, uint8_t* dst, uint64_t size) const {
    if (offset > f.size || size > f.size - offset) fail(NOT_AN_IMAGE, "read beyond the end of " + f.path);
    const uint64_t unit = block_size(f.space);
    for (uint64_t at = f.position + offset; size > 0;) {
        const uint64_t within = at % unit, n = std::min(size, unit - within);
        memcpy(dst, block(f.space, at / unit)->data() + within, (size_t)n);
        dst += n, at += n, size -= n;
    }
}

std::unique_ptr<Image> open_disc(const fs::path& image, const Keys& keys) { return std::make_unique<Disc>(image, keys); }
std::unique_ptr<Image> open_archive(const fs::path& archive, const std::string& title) {
    return checked(archive, [&]() -> std::unique_ptr<Image> { return std::make_unique<Archive>(archive, title); });
}

bool is_archive(const fs::path& p) { return zarchive::Reader::detect(p); }

std::vector<Title> archive_titles(const fs::path& archive) {
    return checked(archive, [&] { return titles_of(zarchive::Reader(archive)); });
}

std::vector<std::pair<std::string, uint64_t>> archive_files(const fs::path& archive) {
    return checked(archive, [&] {
        const zarchive::Reader zr(archive);
        std::vector<std::pair<std::string, uint32_t>> nodes;
        walk(zr, zr.root(), "", nodes);
        std::vector<std::pair<std::string, uint64_t>> files;
        for (auto& n : nodes) files.push_back({n.first, zr.node(n.second).size});
        return files;
    });
}

bool verify_archive(const fs::path& archive, const std::function<void(uint64_t, uint64_t)>& progress) {
    return checked(archive, [&] { return zarchive::Reader(archive).verify(progress); });
}

std::string describe(const std::vector<Title>& titles) {
    std::string s;
    for (auto& t : titles) s += (s.empty() ? "" : ", ") + t.folder;
    return s.empty() ? "no title folders" : s;
}

const Title* pick_title(const std::vector<Title>& titles, const std::string& want) {
    if (want.empty()) return titles.size() == 1 ? &titles[0] : nullptr;
    const Title* best = nullptr;
    for (auto& t : titles) {
        if (lower(want) == lower(t.folder)) return &t;
        if (lower(want) == t.id && (!best || t.version > best->version)) best = &t;
    }
    return best;
}

}  // namespace wuddisc
