// extract_bench IMAGE KEYS_TXT CONTENT_DIR: how fast the game's files are read inside the disc image (disc.h, decryption
// included) and from an extracted content folder on the same drive. Each round starts with neither in the page cache.
// Prints MiB per second, the median of the rounds. KEYS_TXT is a Cemu keys.txt; "" for an archive.
#include "disc.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace wuddisc;

namespace {

constexpr int ROUNDS = 9;
constexpr uint64_t STREAMED = 128 << 20;

class Descriptor {
public:
    explicit Descriptor(const fs::path& path) : fd_(::open(path.c_str(), O_RDONLY | O_CLOEXEC)) {
        if (fd_ < 0) throw std::runtime_error("cannot open " + path.string());
    }
    Descriptor(Descriptor&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor& operator=(Descriptor&&) = delete;
    ~Descriptor() {
        if (fd_ >= 0) ::close(fd_);
    }
    void forget() const { posix_fadvise(fd_, 0, 0, POSIX_FADV_DONTNEED); }
    void read(uint64_t at, uint8_t* dst, uint64_t n) const {
        if (pread(fd_, dst, n, (off_t)at) != (ssize_t)n) throw std::runtime_error("short read of a copied file");
    }

private:
    int fd_;
};

struct Kind {
    const char* name;
    uint64_t piece;
    int reads;  // random ones a thread; 0: the files one after the other
    int threads;
};
constexpr Kind KINDS[] = {{"4 KiB random, 1 thread", 4 << 10, 1500, 1},
                          {"64 KiB random, 1 thread", 64 << 10, 500, 1},
                          {"64 KiB random, 4 threads", 64 << 10, 250, 4},
                          {"stream 1 MiB, 1 thread", 1 << 20, 0, 1},
                          {"stream 1 MiB, 4 threads", 1 << 20, 0, 4}};

class Bench {
public:
    Bench(const fs::path& image, const Image& game, const fs::path& content) : game_(game), image_(image) {
        for (const auto& file : game.files()) {
            if (file.path.rfind("content/", 0) != 0 || file.size == 0) continue;
            files_.push_back(&file);
            copies_.emplace_back(content / upath(file.path.substr(8)));
        }
    }

    double median(const Kind& kind, bool from_image) const {
        std::vector<double> speeds;
        for (int round = 0; round < ROUNDS; round++) speeds.push_back(one_round(kind, from_image, round));
        std::sort(speeds.begin(), speeds.end());
        return speeds[ROUNDS / 2];
    }

private:
    void read(bool from_image, size_t file, uint64_t at, std::vector<uint8_t>& to, uint64_t n) const {
        if (from_image) game_.read(*files_[file], at, to.data(), n);
        else copies_[file].read(at, to.data(), n);
    }

    double one_round(const Kind& kind, bool from_image, int round) const {
        image_.forget();
        for (const auto& copy : copies_) copy.forget();
        std::atomic<uint64_t> bytes{0};
        std::atomic<size_t> next{files_.size() * (size_t)round / ROUNDS};
        std::atomic<bool> failed{false};
        const auto work = [&](unsigned seed) {
            std::mt19937_64 random(seed);
            std::vector<uint8_t> to(kind.piece);
            try {
                for (int i = 0; i < kind.reads; i++) {
                    const size_t file = random() % files_.size();
                    const uint64_t n = std::min(files_[file]->size, kind.piece);
                    read(from_image, file, (random() % ((files_[file]->size - n) / 4096 + 1)) * 4096, to, n);
                    bytes += n;
                }
                while (kind.reads == 0 && bytes < STREAMED) {
                    const size_t file = next++ % files_.size();
                    for (uint64_t at = 0; at < files_[file]->size && bytes < STREAMED;) {
                        const uint64_t n = std::min(kind.piece, files_[file]->size - at);
                        read(from_image, file, at, to, n);
                        at += n, bytes += n;
                    }
                }
            } catch (const Fail& f) {
                failed = true;
                fprintf(stderr, "%s\n", f.msg.c_str());
            } catch (const std::exception& e) {
                failed = true;
                fprintf(stderr, "%s\n", e.what());
            }
        };
        const auto start = std::chrono::steady_clock::now();
        std::vector<std::thread> threads;
        for (int t = 0; t < kind.threads; t++) threads.emplace_back(work, (unsigned)(round * 16 + t + 1));
        for (auto& thread : threads) thread.join();
        if (failed) throw std::runtime_error("a read failed");
        return (double)bytes / (1 << 20) / std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }

    const Image& game_;
    std::vector<const File*> files_;
    std::vector<Descriptor> copies_;
    Descriptor image_;
};

int run(int argc, char** argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: extract_bench IMAGE KEYS_TXT CONTENT_DIR\n");
        return argc == 2 && std::string(argv[1]) == "--help" ? 0 : 2;
    }
    const fs::path path = argv[1];
    std::unique_ptr<Image> game;
    if (is_archive(path)) {
        game = open_archive(path, "");
    } else {
        Keys keys;
        if (!find_keys(path, {argv[2]}, keys)) throw std::runtime_error("the key file does not hold this disc's keys");
        game = open_disc(path, keys);
    }
    const Bench bench(path, *game, argv[3]);
    printf("%-26s %8s %8s\n", "MiB per second, median", "copy", "image");
    for (const auto& kind : KINDS) {
        const double copy = bench.median(kind, false);
        printf("%-26s %8.1f %8.1f\n", kind.name, copy, bench.median(kind, true));
        fflush(stdout);
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const Fail& f) {
        fprintf(stderr, "error: %s\n", f.msg.c_str());
    } catch (const std::exception& e) {
        fprintf(stderr, "error: %s\n", e.what());
    }
    return 1;
}
