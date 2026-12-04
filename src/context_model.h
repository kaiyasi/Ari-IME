// SPDX-License-Identifier: GPL-3.0-only
#ifndef ARI_IME_CONTEXT_MODEL_H
#define ARI_IME_CONTEXT_MODEL_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if !defined(ARI_IME_WASM) && !defined(ARI_IME_CONTEXT_MODEL_PATH)
#if __has_include(<fcitx-utils/standardpaths.h>)
#include <fcitx-utils/standardpaths.h>
#else
#include <fcitx-utils/standardpath.h>
#endif
#endif

namespace ari_ime {

class ContextModel {
public:
    struct Score {
        int cost = 0;
        bool hasTrigram = false;
    };

    static const ContextModel &get() {
        static const ContextModel model;
        return model;
    }

    bool ready() const { return !tables_[2].empty(); }

    // Add costs for the character and the next two predictions, the only
    // predictions whose input changes when this position is substituted.
    Score around(const std::vector<std::uint16_t> &chars, std::size_t pos) const {
        Score score;
        for (std::size_t i = pos; i < std::min(chars.size(), pos + 3); ++i) {
            if (!chars[i] || (i > pos && !chars[i - 1])) {
                break;
            }
            const auto one = static_cast<std::uint64_t>(chars[i]);
            int cost = lookup(0, one, 1840);
            if (i >= 1 && chars[i - 1]) {
                const auto two = (static_cast<std::uint64_t>(chars[i - 1]) << 16) | one;
                cost = lookup(1, two, cost + 192);
                if (i >= 2 && chars[i - 2]) {
                    const auto three = (static_cast<std::uint64_t>(chars[i - 2]) << 32) | two;
                    const int found = lookup(2, three, 0);
                    score.hasTrigram |= found != 0;
                    cost = found ? found : cost + 224;
                }
            }
            score.cost += cost;
        }
        return score;
    }

private:
    ContextModel() {
#ifdef ARI_IME_CONTEXT_MODEL_PATH
        const std::string path = ARI_IME_CONTEXT_MODEL_PATH;
#elif defined(ARI_IME_WASM)
        const std::string path = "/usr/share/ari-ime/context-model.bin";
#elif __has_include(<fcitx-utils/standardpaths.h>)
        const auto path = fcitx::StandardPaths::global().locate(
            fcitx::StandardPathsType::PkgData, "ari-ime/context-model.bin");
#else
        const auto path = fcitx::StandardPath::global().locate(
            fcitx::StandardPath::Type::PkgData, "ari-ime/context-model.bin");
#endif
        std::ifstream in(path, std::ios::binary);
        std::array<char, 8> magic{};
        if (!in.read(magic.data(), magic.size()) ||
            std::string_view(magic.data(), magic.size()) != "ARICXT01") {
            return;
        }

        // Parse into temporary storage so a missing, corrupt or partial model
        // falls back to dictionary ranking in its entirety.
        std::array<std::vector<std::uint64_t>, 3> tables;
        for (auto &table : tables) {
            const auto count = readLittleEndian(in, 4);
            if (!in || count == 0 || count > 300000) {
                return;
            }
            table.reserve(count);
            for (std::uint64_t i = 0; i < count; ++i) {
                const auto record = readLittleEndian(in, 8);
                if (!in || !(record & 0xffff) ||
                    (!table.empty() && (record >> 16) <= (table.back() >> 16))) {
                    return;
                }
                table.push_back(record);
            }
        }
        if (in.peek() == std::char_traits<char>::eof()) {
            tables_ = std::move(tables);
        }
    }

    static std::uint64_t readLittleEndian(std::istream &in, int width) {
        std::array<unsigned char, 8> bytes{};
        if (!in.read(reinterpret_cast<char *>(bytes.data()), width)) {
            return 0;
        }
        std::uint64_t value = 0;
        for (int i = 0; i < width; ++i) {
            value |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
        }
        return value;
    }

    int lookup(std::size_t order, std::uint64_t key, int fallback) const {
        const auto &table = tables_[order];
        const auto it = std::lower_bound(table.begin(), table.end(), key << 16);
        return it != table.end() && (*it >> 16) == key
                   ? static_cast<int>(*it & 0xffff) : fallback;
    }

    std::array<std::vector<std::uint64_t>, 3> tables_;
};

} // namespace ari_ime

#endif
