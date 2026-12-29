#pragma once
// Player-owned audio only. Stream the GUI bank directly, without writing
// decoded samples, changing the game folder, or requiring a codec install.
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
extern "C" {
#include <libavcodec/avcodec.h>
}
#include <fstream>
#include <filesystem>
#include <array>
#include <algorithm>
#include <cstring>

class LauncherMusic {
    AVCodecContext* ctx = nullptr;
    AVFrame* frame = nullptr;
    SDL_AudioStream* stream = nullptr;
    std::ifstream bank;
    std::filesystem::path current;
    std::array<uint8_t, 4096 + AV_INPUT_BUFFER_PADDING_SIZE> blocks{};
    std::array<uint8_t, 4097 + AV_INPUT_BUFFER_PADDING_SIZE> packet{};
    uint32_t start=0, end=0, pos=0, bit=0, left=0;
    bool initialized=false;
    bool Read(uint32_t offset, void* data, size_t bytes) {
        return bool(bank.seekg(offset).read(static_cast<char*>(data), bytes));
    }
    bool Block() {
        if (pos >= end) {
            pos=start;
            avcodec_flush_buffers(ctx);
        }
        if (!Read(pos,blocks.data(),2048)) return false;
        pos+=2048;
        // A stereo XMA2 frame can continue past the next packet header.
        if (pos < end && !Read(pos+4,blocks.data()+2048,2044)) return false;
        left=blocks[0] >> 2;
        bit=32+((blocks[0]&3)<<13)+(blocks[1]<<5)+(blocks[2]>>3);
        return true;
    }
public:
    bool unavailable=false;
    LauncherMusic() = default;
    LauncherMusic(const LauncherMusic&) = delete;
    ~LauncherMusic() { Stop(); }
    void Stop() {
        if (stream) SDL_DestroyAudioStream(stream);
        stream=nullptr;
        if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
        initialized=false;
        if (ctx) avcodec_free_context(&ctx);
        if (frame) av_frame_free(&frame);
        bank.close();
        left=0;
    }
    bool Open(const std::filesystem::path& folder) {
        bank.open(folder / L"Content/Waves_Xenon/Streamed_GUI.xwc",std::ios::binary);
        uint32_t dir=0;
        char magic[16]{};
        if (!Read(0,magic,16) || std::memcmp(magic,"MOS DATAFILE2.0",16) ||
            !Read(24,&dir,4) || dir>0x7ffff000) return false;
        uint32_t strings=0, waves=0;
        for (unsigned i=0;i<9;++i) {
            uint32_t entry[12]{};
            if (!Read(dir+i*48,entry,sizeof(entry))) return false;
            if (!std::memcmp(entry,"STRINGS\0",8)) strings=entry[8];
            if (!std::memcmp(entry,"WAVEDATA2\0",10)) waves=entry[8];
        }
        uint32_t record[6]{},header[10]{};
        char name[15]{};
        if (!strings || !waves || !Read(waves,record,sizeof(record)) ||
            record[2] || !Read(strings,name,15) || std::memcmp(name,"mus_menu_var01",15) ||
            !Read(record[3],header,sizeof(header)) || header[3]!=2 ||
            std::memcmp(header+7,"XMA\0",4) || header[1]>=record[4] ||
            record[4]>32*1024*1024 || record[3]>=dir || record[4]>dir-record[3] ||
            (record[4]-header[1])%2048) return false;
        pos=start=record[3]+header[1];
        end=record[3]+record[4];
        auto codec=avcodec_find_decoder(AV_CODEC_ID_XMAFRAMES);
        if (!codec || !(ctx=avcodec_alloc_context3(codec)) || !(frame=av_frame_alloc())) return false;
        ctx->channels=2;
        ctx->sample_rate=48000;
        ctx->flags2|=AV_CODEC_FLAG2_SKIP_MANUAL;
        return avcodec_open2(ctx,codec,nullptr)>=0;
    }
    int Next(float* stereo) {
        for (int attempt=0; attempt<24; ++attempt) {
            if (!left && !Block()) return -1;
            if (!left) continue;
            if (bit>=16384) return -1;
            const unsigned first=bit>>3, pad=bit&7;
            auto src=blocks.data()+first;
            const unsigned bits=((uint32_t(src[0])<<16 | src[1]<<8 | src[2])>>(9-pad))&32767;
            if (bits<16 || bits>16384 || bit+bits>32736 || (pos==end && bit+bits>16384)) return -1;
            const unsigned bytes=(pad+bits+7)/8;
            packet[0]=uint8_t((pad<<5)|((bytes*8-pad-bits)<<2));
            std::memcpy(packet.data()+1,src,bytes);
            std::memset(packet.data()+1+bytes,0,AV_INPUT_BUFFER_PADDING_SIZE);
            bit+=bits;
            --left;
            AVPacket pkt{};
            pkt.data=packet.data();
            pkt.size=int(bytes+1);
            if (avcodec_send_packet(ctx,&pkt)<0) return -1;
            int ret=avcodec_receive_frame(ctx,frame);
            if (ret==AVERROR(EAGAIN)) continue;
            if (ret<0 || frame->format!=AV_SAMPLE_FMT_FLTP || frame->nb_samples>512 ||
                !frame->data[0] || !frame->data[1]) return -1;
            const int count=frame->nb_samples;
            for (int c=0;c<2;++c) {
                auto samples=reinterpret_cast<float*>(frame->data[c]);
                for (int i=0;i<count;++i) stereo[2*i+c]=samples[i];
            }
            av_frame_unref(frame);
            return count;
        }
        return -1;
    }
    void Update(const std::filesystem::path& folder, bool play, float volume) {
        if (!play || folder.empty()) { if (stream) Stop(); unavailable=false; return; }
        if (folder!=current) { Stop(); current=folder; unavailable=false; }
        if (unavailable) return;
        if (!stream) {
            SDL_AudioSpec spec{SDL_AUDIO_F32,2,48000};
            if (!Open(folder) || !(initialized=SDL_InitSubSystem(SDL_INIT_AUDIO)) ||
                !(stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr))) {
                Stop(); unavailable=true; return;
            }
            SDL_ResumeAudioStreamDevice(stream);
        }
        SDL_SetAudioStreamGain(stream,volume);
        for (int i=0;i<12 && SDL_GetAudioStreamQueued(stream)<96000;++i) {
            float pcm[1024]{};
            const int n=Next(pcm);
            if (n<1 || !SDL_PutAudioStreamData(stream,pcm,n*8)) {
                Stop(); unavailable=true; return;
            }
        }
    }
};
