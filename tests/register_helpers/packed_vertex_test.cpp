#include <rex/graphics/pipeline/shader/packed_vertex.h>

using rex::graphics::PackedVertexSigned;
using rex::graphics::PackedVertexUnsigned;

int main() {
    // A rigid weight and three unused slots must never turn into four ones.
    constexpr uint32_t weights = 0x000000FF;
    uint32_t total = 0;
    for (uint32_t lane = 0; lane < 4; ++lane)
        total += PackedVertexUnsigned(weights, 8 * lane, 8);
    if (total != 255) return 1;
    constexpr uint32_t indices = 0xF40A7F01;
    if (PackedVertexUnsigned(indices, 0, 8) != 1 ||
        PackedVertexUnsigned(indices, 8, 8) != 127 ||
        PackedVertexUnsigned(indices, 16, 8) != 10 ||
        PackedVertexUnsigned(indices, 24, 8) != 244) return 2;
    if (PackedVertexSigned(indices, 24, 8) != -12 ||
        PackedVertexSigned(0x80007FFFu, 16, 16) != -32768 ||
        PackedVertexSigned(0x80007FFFu, 0, 16) != 32767) return 3;
    constexpr uint32_t packed = 3u << 30 | 0x3B3u << 20 | 0x155u << 10 | 75;
    if (PackedVertexUnsigned(packed, 10, 10) != 0x155 ||
        PackedVertexUnsigned(packed, 20, 10) != 0x3B3 ||
        PackedVertexSigned(packed, 30, 2) != -1) return 4;
    return 0;
}
