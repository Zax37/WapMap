#include "hge_internal.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

HGE::HGE() : impl_(std::make_unique<Impl>()) {}
HGE::~HGE() { CloseAudio(impl_->audio); }
bool HGE::System_GetState(hgeBoolState) { return true; }
int HGE::System_GetState(hgeIntState) { return 44100; }

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static void approx(float value, float expected, const char* message) {
    if (std::abs(value - expected) > 0.001f) {
        throw std::runtime_error(std::string(message) + ": " + std::to_string(value));
    }
}

static AudioVoice voice(std::vector<std::int16_t> samples, int channels = 1, int frequency = 44100) {
    auto buffer = std::make_shared<SampleBuffer>();
    buffer->samples = std::move(samples);
    buffer->channels = channels;
    buffer->frequency = frequency;
    AudioVoice result;
    result.buffer = buffer;
    result.playing = true;
    return result;
}

// 8-bit mono PCM at 11025 Hz, the format of most Claw effects.
static std::string wave(std::size_t samples) {
    std::string data;
    const auto number = [&](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) data += static_cast<char>(value >> (8 * i));
    };
    data += "RIFF"; number(static_cast<std::uint32_t>(36 + samples), 4); data += "WAVEfmt ";
    number(16, 4); number(1, 2); number(1, 2); number(11025, 4); number(11025, 4); number(1, 2); number(8, 2);
    data += "data"; number(static_cast<std::uint32_t>(samples), 4);
    data.append(samples, static_cast<char>(0x80));
    return data;
}

int main() {
    try {
        AudioMixer mixer;
        mixer.frequency = 44100;
        float output[16]{};
        mixer.voices.push_back(voice({16384, -16384}));
        MixVoices(mixer, output, 4);
        approx(output[0], .5f, "Mono plays on the left"); approx(output[1], .5f, "Mono plays on the right");
        approx(output[2], -.5f, "Next sample"); approx(output[4], 0.f, "Silence after the end");
        check(!mixer.voices[0].playing, "A finished voice becomes free");

        mixer.voices[0] = voice({16384, -16384, 8192, 0}, 2);
        std::fill_n(output, 16, 0.f);
        mixer.voices[0].pan = 50; mixer.voices[0].volume = 50; mixer.masterVolume = .5f;
        MixVoices(mixer, output, 1);
        approx(output[0], .0625f, "Pan and both volumes scale the left channel");
        approx(output[1], -.125f, "Panning right keeps the right channel");
        mixer.masterVolume = 1.f;

        mixer.voices[0] = voice({0, 16384}, 1, 22050);
        std::fill_n(output, 16, 0.f);
        MixVoices(mixer, output, 2);
        approx(output[2], .25f, "Lower sample rates are interpolated");
        mixer.voices[0] = voice({0, 8192, 16384, 24576});
        mixer.voices[0].pitch = 2.f; mixer.voices[0].loop = true;
        std::fill_n(output, 16, 0.f);
        MixVoices(mixer, output, 3);
        approx(output[2], .5f, "Pitch skips samples"); approx(output[4], 0.f, "Loop returns to the start");
        check(mixer.voices[0].playing, "A looping voice keeps playing");
        mixer.voices[0].paused = true;
        const auto position = mixer.voices[0].position;
        MixVoices(mixer, output, 3);
        check(mixer.voices[0].position == position, "A paused voice keeps its position");

        HGE hge;
        check(!hge.Effect_Load("not a wave", 10), "Reject unknown data");
        std::string mp3; // empty frames, 44100 Hz mono at 128 kbps
        for (int i = 0; i < 4; ++i) mp3 += "\xFF\xFB\x90\xC0" + std::string(413, '\0');
        for (const auto& file : {mp3, "ID3" + std::string("\4\0\0\0\0\0\5tag  ", 12) + mp3}) {
            const auto sound = hge.Effect_Load(file.data(), static_cast<DWORD>(file.size()));
            check(sound, "Load MP3 from memory");
            const auto& buffer = *static_cast<EffectEntry*>(sound)->buffer;
            check(buffer.channels == 1 && buffer.frequency == 44100 && buffer.frames() == 4 * 1152, "MP3 format and length");
        }
        const auto data = wave(11025);
        const auto effect = hge.Effect_Load(data.data(), static_cast<DWORD>(data.size()));
        check(effect, "Load 8-bit PCM from memory");
        // Machines without a sound card can only test the mixer.
        if (const auto channel = hge.Effect_PlayEx(effect, 0)) {
            approx(hge.Channel_GetLength(channel), 1.f, "Channel length in seconds");
            check(hge.Channel_IsPlaying(channel), "Started channel plays");
            hge.Channel_Pause(channel);
            hge.Channel_SetPos(channel, .5f);
            approx(hge.Channel_GetPos(channel), .5f, "Seek while paused");
            check(!hge.Channel_IsPlaying(channel), "Paused channel does not play");
            hge.Channel_Resume(channel);
            check(hge.Channel_IsPlaying(channel), "Resumed channel plays");
            hge.Channel_Stop(channel);
            const auto next = hge.Effect_PlayEx(effect, 0);
            check(next && next != channel && hge.Channel_IsPlaying(next), "Reuse a stopped voice");
            check(!hge.Channel_IsPlaying(channel), "An old handle cannot control the reused voice");
            hge.Effect_Free(effect);
            check(hge.Channel_IsPlaying(next), "Freeing an effect does not cut off its playback");
            check(!hge.Effect_Play(effect), "A freed effect cannot be played again");
        } else {
            std::cout << "No audio device; playback checks skipped.\n";
        }
        std::cout << "Audio regression checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
