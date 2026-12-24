// game_files (runtime/src/game_files.h) on a made-up Cemu archive: what a game folder without its content reads out of the
// image equals the folder it was made from, whole, in parts and from several threads; a file in the folder comes first; a
// missing image is named. Leaves WORKDIR/{game,full} for tools/test_game_files.py.
//
// usage: game_files_test WORKDIR
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "game_files.h"
#include "wua_writer.h"

namespace fs = std::filesystem;

namespace {

int failures = 0;
void expect(bool ok, const std::string& what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) failures++;
}

using Bytes = std::vector<uint8_t>;
Bytes bytes(size_t n, uint32_t seed) {
    Bytes v(n);
    for (size_t i = 0; i < n; i++) seed = seed * 1664525u + 1013904223u, v[i] = (i / 40000) % 2 ? 0 : uint8_t(seed >> 24);
    return v;
}
void write(const fs::path& p, const Bytes& d) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write((const char*)d.data(), (std::streamsize)d.size());
}
Bytes read_whole(const fs::path& p) {
    const auto f = game_files::open(p);
    if (!f) return {};
    Bytes d(f->size());
    d.resize(f->read(0, d.data(), d.size()));
    return d;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: game_files_test WORKDIR\n");
        return 2;
    }
    const fs::path work = fs::absolute(argv[1]), game = work / "game", full = work / "full", image = work / "game.wua";
    fs::remove_all(work);
    const std::map<std::string, Bytes> files = {
        {"code/cking.rpx", bytes(100000, 1)},          {"meta/meta.xml", bytes(300, 2)},
        {"content/Common/Pack/one.pack", bytes(900001, 3)}, {"content/Common/Pack/two.pack", bytes(70000, 4)},
        {"content/Common/Stage/sea_Room1.szs", bytes(65536, 5)}, {"content/empty.bin", {}},
    };
    ZWriter w;
    for (const auto& [path, data] : files) w.add("0005000010143500_v0/" + path, data), write(full / path, data);
    write(image, w.finish());
    write(game / "code/cking.rpx", files.at("code/cking.rpx"));
    std::ofstream(game / "content.txt", std::ios::binary) << "image=" << image.string() << "\ntitle=0005000010143500_v0\n";

    expect(game_files::problem(game).empty(), "the archive opens: " + game_files::problem(game));
    bool same = true;
    for (const auto& [path, data] : files)
        if (path.rfind("content/", 0) == 0)
            same &= game_files::is_file(game / path) && game_files::file_size(game / path) == data.size() && read_whole(game / path) == data;
    expect(same, "every content file has the bytes of the folder");
    const Bytes& one = files.at("content/Common/Pack/one.pack");
    expect(read_whole(game / "content/common/PACK/One.pack") == one, "names match without case");
    expect(!game_files::is_file(game / "content/none.bin") && !game_files::open(game / "content/none.bin"), "a missing file is missing");
    expect(game_files::is_folder(game / "content/Common/Pack") && !game_files::is_folder(game / "content/Common/Nothing"), "folders");
    std::string names;
    for (const auto& p : game_files::list(game / "content/Common")) names += p.filename().string() + " ";
    expect(names == "Pack Stage ", "a folder's names: " + names);
    names.clear();
    for (const auto& p : game_files::list(game)) names += p.filename().string() + " ";
    expect(names == "code content content.txt ", "the game folder's names: " + names);

    const auto file = game_files::open(game / "content/Common/Pack/one.pack");
    std::vector<int> wrong(4);
    std::vector<std::thread> threads;
    for (uint32_t t = 0; t < 4; t++)
        threads.emplace_back([&, t] {
            uint32_t x = t + 7;
            for (int i = 0; i < 2000; i++) {
                x = x * 1664525u + 1013904223u;
                const size_t at = x % one.size(), n = (x >> 8) % 9000, there = std::min(n, one.size() - at);
                Bytes part(n);
                if (file->read(at, part.data(), n) != there || memcmp(part.data(), one.data() + at, there) != 0) wrong[t]++;
            }
        });
    for (auto& t : threads) t.join();
    expect(wrong == std::vector<int>(4), "parts from four threads");

    game_files::Stream in(game / "content/Common/Pack/one.pack");
    char four[4] = {};
    in.seekg(-4, std::ios::end);
    in.read(four, 4);
    expect(in && !memcmp(four, &one[one.size() - 4], 4), "a stream reads the end");
    in.seekg(0);
    const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    expect(text.size() == one.size() && !memcmp(text.data(), one.data(), one.size()), "a stream reads it all");

    const fs::path own = game / "content/Common/Pack/two.pack";
    write(own, bytes(10, 9));
    expect(read_whole(own) == bytes(10, 9) && game_files::file_size(own) == 10, "a file in the folder comes before the image's");
    fs::remove_all(game / "content");

    const fs::path moved = work / "moved";
    fs::create_directories(moved);
    std::ofstream(moved / "content.txt") << "image=" << (work / "gone.wux").string() << "\n";
    expect(game_files::problem(moved).find("gone.wux") != std::string::npos, "a missing image is named: " + game_files::problem(moved));
    printf("%s (%d failure(s))\n", failures ? "FAILED" : "PASS", failures);
    return failures ? 1 : 0;
}
