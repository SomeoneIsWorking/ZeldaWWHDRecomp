// A minimal ZArchive writer (a Cemu .wua), for the tests: zstd-compressed and stored 64 KiB blocks, offset records, name
// table, breadth-first file tree, SHA-256 footer, as the reference writer lays them out.
#pragma once
#include "crypto.h"

#include <zstd.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <queue>
#include <string>
#include <utility>
#include <vector>

inline void put_be(std::vector<uint8_t>& b, size_t off, uint64_t v, int n) {
    for (int i = 0; i < n; i++) b[off + i] = (uint8_t)(v >> (8 * (n - 1 - i)));
}
inline uint64_t get_be(const std::vector<uint8_t>& b, size_t off, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) v = v << 8 | b[off + i];
    return v;
}

struct ZWriter {
    static constexpr size_t BLOCK = 64 * 1024;
    struct Node {
        std::string name;
        bool file = false;
        uint64_t offset = 0, size = 0;
        std::vector<int> kids;
        uint32_t first = 0;
    };
    std::vector<Node> nodes{Node{}};  // 0: root
    std::vector<uint8_t> stream;      // uncompressed data, files in the order they were added
    std::vector<std::pair<uint64_t, uint32_t>> blocks;  // after finish(): compressed offset and length

    int child(int dir, const std::string& name, bool file) {
        for (int k : nodes[dir].kids)
            if (nodes[k].name == name) return k;
        Node n;
        n.name = name, n.file = file;
        nodes.push_back(n);
        nodes[dir].kids.push_back((int)nodes.size() - 1);
        return (int)nodes.size() - 1;
    }
    void add(const std::string& path, const std::vector<uint8_t>& data) {
        int d = 0;
        size_t s = 0, p;
        while ((p = path.find('/', s)) != std::string::npos) d = child(d, path.substr(s, p - s), false), s = p + 1;
        int f = child(d, path.substr(s), true);
        nodes[f].offset = stream.size(), nodes[f].size = data.size();
        stream.insert(stream.end(), data.begin(), data.end());
    }
    void mkdir(const std::string& path) {
        int d = 0;
        size_t s = 0, p;
        std::string x = path + "/";
        while ((p = x.find('/', s)) != std::string::npos) d = child(d, x.substr(s, p - s), false), s = p + 1;
    }

    std::vector<uint8_t> finish() {
        std::vector<uint8_t> out, data = stream;
        data.resize((data.size() + BLOCK - 1) / BLOCK * BLOCK);
        // blocks: zstd, or stored when that is not smaller
        std::vector<uint8_t> tmp(ZSTD_compressBound(BLOCK));
        blocks.clear();
        for (size_t b = 0; b < data.size() / BLOCK; b++) {
            size_t n = ZSTD_compress(tmp.data(), tmp.size(), &data[b * BLOCK], BLOCK, 6);
            blocks.push_back({out.size(), n >= BLOCK ? (uint32_t)BLOCK : (uint32_t)n});
            if (n >= BLOCK) out.insert(out.end(), &data[b * BLOCK], &data[b * BLOCK] + BLOCK);
            else out.insert(out.end(), tmp.data(), tmp.data() + n);
        }
        uint64_t sec[6][2] = {};
        sec[0][0] = 0, sec[0][1] = out.size();
        while (out.size() % 8) out.push_back(0);
        // offset records: per 16 blocks the offset of the first, then 16 x (length - 1)
        sec[1][0] = out.size();
        for (size_t r = 0; r < (blocks.size() + 15) / 16; r++) {
            std::vector<uint8_t> rec(40, 0);
            put_be(rec, 0, blocks[r * 16].first, 8);
            for (size_t k = 0; k < 16 && r * 16 + k < blocks.size(); k++) put_be(rec, 8 + 2 * k, blocks[r * 16 + k].second - 1, 2);
            out.insert(out.end(), rec.begin(), rec.end());
        }
        sec[1][1] = out.size() - sec[1][0];
        // names (one per node, in node order) and the breadth-first tree
        sec[2][0] = out.size();
        std::vector<uint32_t> name_off(nodes.size(), 0x7FFFFFFF);
        for (size_t i = 1; i < nodes.size(); i++) {
            name_off[i] = (uint32_t)(out.size() - sec[2][0]);
            const std::string& n = nodes[i].name;
            if (n.size() >= 0x80) out.push_back((uint8_t)((n.size() & 0x7F) | 0x80)), out.push_back((uint8_t)(n.size() >> 7));
            else out.push_back((uint8_t)n.size());
            out.insert(out.end(), n.begin(), n.end());
        }
        sec[2][1] = out.size() - sec[2][0];
        auto lt = [&](int a, int b) {
            std::string x = nodes[a].name, y = nodes[b].name;
            for (auto& c : x) c = (char)tolower((unsigned char)c);
            for (auto& c : y) c = (char)tolower((unsigned char)c);
            return x < y;
        };
        std::vector<int> order;
        std::queue<int> qu;
        qu.push(0);
        uint32_t next = 1;
        while (!qu.empty()) {
            int i = qu.front();
            qu.pop();
            order.push_back(i);
            std::sort(nodes[i].kids.begin(), nodes[i].kids.end(), lt);
            nodes[i].first = next;
            next += (uint32_t)nodes[i].kids.size();
            for (int k : nodes[i].kids) qu.push(k);
        }
        sec[3][0] = out.size();
        for (int i : order) {
            const Node& n = nodes[i];
            std::vector<uint8_t> e(16, 0);
            put_be(e, 0, (n.file ? 0x80000000u : 0) | name_off[i], 4);
            if (n.file) {
                put_be(e, 4, (uint32_t)n.offset, 4);
                put_be(e, 8, (uint32_t)n.size, 4);
                put_be(e, 12, (uint32_t)((n.size >> 32) << 16 | (n.offset >> 32)), 4);
            } else {
                put_be(e, 4, n.first, 4);
                put_be(e, 8, n.kids.size(), 4);
            }
            out.insert(out.end(), e.begin(), e.end());
        }
        sec[3][1] = out.size() - sec[3][0];
        sec[4][0] = sec[5][0] = out.size();
        std::vector<uint8_t> ft(144, 0);
        for (int i = 0; i < 6; i++) put_be(ft, 16 * i, sec[i][0], 8), put_be(ft, 16 * i + 8, sec[i][1], 8);
        put_be(ft, 128, out.size() + 144, 8);
        put_be(ft, 136, 0x61bf3a01, 4);
        put_be(ft, 140, 0x169f52d6, 4);
        out.insert(out.end(), ft.begin(), ft.end());
        rehash(out);
        return out;
    }

    // the footer's SHA-256 over the whole archive (its own field counted as zeros)
    static void rehash(std::vector<uint8_t>& a) {
        size_t h = a.size() - 144 + 96;
        memset(&a[h], 0, 32);
        wudcrypto::Sha256 s;
        s.update(a.data(), a.size());
        uint8_t d[32];
        s.final(d);
        memcpy(&a[h], d, 32);
    }
};
