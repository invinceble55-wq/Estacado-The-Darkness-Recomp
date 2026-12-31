#include <rex/graphics/pipeline/shader/texture_fetch_layout.h>
#include <rex/graphics/xenos.h>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>

int main() {
    using Fetch = rex::graphics::xenos::xe_gpu_texture_fetch_t;
    using Field = rex::graphics::TextureResultExponent;
    static_assert(offsetof(Fetch, dword_3) == Field::kWord * sizeof(uint32_t));
    static_assert(sizeof(Fetch) == 6 * sizeof(uint32_t));
    std::array<Fetch, 32> constants{};
    std::array<std::array<uint32_t, 4>, 48> packed{};
    static_assert(sizeof(constants) == sizeof(packed));
    for (int bias = -32; bias < 32; ++bias) {
        for (unsigned i = 0; i < constants.size(); ++i) {
            constants[i].exp_adjust = ((bias + 32 + int(i)) % 64) - 32;
            constants[i].lod_bias = i % 2 ? -128 : 62;
        }
        std::memcpy(packed.data(), constants.data(), sizeof(packed));
        for (unsigned i = 0; i < constants.size(); ++i) {
            const auto index = Field::WordIndex(i);
            const auto word = packed[index >> 2][index & 3];
            const auto bits = std::bit_cast<int32_t>(word << (32 - Field::kOffset - Field::kWidth));
            const int exponent = bits >> (32 - Field::kWidth);
            if (exponent != constants[i].exp_adjust) return 1;
            if (constants[i].exp_adjust == 4 && std::ldexp(1.0f, exponent) != 16.0f) return 2;
        }
    }
    return 0;
}
