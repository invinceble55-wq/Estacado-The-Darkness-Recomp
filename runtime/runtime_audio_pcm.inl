// Guest planar big-endian samples to interleaved host PCM, shared by WinMM and SDL.
namespace {
float LoadBigEndianFloat(const uint8_t* bytes) {
    const uint32_t bits = (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) |
                          (uint32_t(bytes[2]) << 8) | uint32_t(bytes[3]);
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

int16_t FloatToPcm16(float value) {
    if (!std::isfinite(value)) value = 0.0f;
    value = std::clamp(value, -1.0f, 1.0f);
    return static_cast<int16_t>(std::lrintf(value * 32767.0f));
}
}

void RuntimeAudioConvertFrameToSurroundPcm16(const uint8_t* guestFrame, int16_t* output) {
    if (!guestFrame || !output) throw std::runtime_error("XAudio 5.1 conversion needs two buffers");
    for (size_t frame = 0; frame < kRuntimeXAudioChannelSamples; ++frame) {
        for (size_t channel = 0; channel < kRuntimeXAudioChannelCount; ++channel) {
            const auto offset = (channel * kRuntimeXAudioChannelSamples + frame) * sizeof(float);
            *output++ = FloatToPcm16(LoadBigEndianFloat(guestFrame + offset));
        }
    }
}

void RuntimeAudioConvertFrameToStereoPcm16(const uint8_t* guestFrame,
                                           int16_t* stereoSamples) {
    if (!guestFrame || !stereoSamples) {
        throw std::runtime_error("XAudio frame conversion has a null buffer");
    }
    constexpr float kCenterScale = 0.5f;
    constexpr float kDownmixScale = 1.0f / 2.5f;
    for (size_t sample = 0; sample < kRuntimeXAudioChannelSamples; ++sample) {
        const auto channel = [&](size_t index) {
            return LoadBigEndianFloat(
                guestFrame + (index * kRuntimeXAudioChannelSamples + sample) * sizeof(float));
        };
        const float center = channel(2) * kCenterScale;
        const float left = (channel(0) + channel(4) + center) * kDownmixScale;
        const float right = (channel(1) + channel(5) + center) * kDownmixScale;
        stereoSamples[sample * 2] = FloatToPcm16(left);
        stereoSamples[sample * 2 + 1] = FloatToPcm16(right);
    }
}
