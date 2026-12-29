/*
** WapMap HGE compatibility layer: sound effects on SDL3
** HGE-derived interface portions are covered by ../LICENSE.txt.
*/
#include "hge_internal.h"

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#include "../../third_party/minimp3.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>


namespace {

constexpr std::size_t maxVoices = 256;

// The device thread holds this lock while it mixes.
class MixerLock {
public:
    explicit MixerLock(AudioMixer& mixer) : stream_(mixer.stream) {
        if (stream_) SDL_LockAudioStream(stream_);
    }
    ~MixerLock() {
        if (stream_) SDL_UnlockAudioStream(stream_);
    }
    MixerLock(const MixerLock&) = delete;
    MixerLock& operator=(const MixerLock&) = delete;

private:
    SDL_AudioStream* stream_;
};

void SDLCALL FeedStream(void* userdata, SDL_AudioStream* stream, int additional, int) {
    auto& mixer = *static_cast<AudioMixer*>(userdata);
    float output[1024];
    constexpr int frameBytes = 2 * sizeof(float);
    while (additional > 0) {
        const auto frames = std::min<std::size_t>(std::size(output) / 2,
                                                  (additional + frameBytes - 1) / frameBytes);
        std::fill_n(output, frames * 2, 0.f);
        MixVoices(mixer, output, frames);
        const int bytes = static_cast<int>(frames) * frameBytes;
        if (!SDL_PutAudioStreamData(stream, output, bytes)) return;
        additional -= bytes;
    }
}

bool OpenAudio(AudioMixer& mixer, const int frequency, std::string& error) {
    if (mixer.stream) return true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        error = std::string("Could not initialize audio: ") + SDL_GetError();
        return false;
    }
    mixer.frequency = frequency > 0 ? frequency : 44100;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, mixer.frequency};
    mixer.stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                             FeedStream, &mixer);
    if (!mixer.stream) {
        error = std::string("Could not open an audio device: ") + SDL_GetError();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    SDL_ResumeAudioStreamDevice(mixer.stream);
    return true;
}

AudioVoice* GetVoice(AudioMixer& mixer, HCHANNEL channel) {
    if (!channel || !mixer.knownChannels.contains(channel) || channel->voice >= mixer.voices.size()) {
        return nullptr;
    }
    auto& voice = mixer.voices[channel->voice];
    return voice.generation == channel->generation && voice.buffer ? &voice : nullptr;
}

// The original game plays MP3 files that are named *.wav.
std::shared_ptr<const SampleBuffer> DecodeMp3(const void* data, const std::size_t size) {
    const auto* at = static_cast<const std::uint8_t*>(data);
    auto left = static_cast<int>(std::min<std::size_t>(size, 1 << 30));
    if (left > 10 && !std::memcmp(at, "ID3", 3)) {
        const int tag = 10 + ((at[6] & 127) << 21 | (at[7] & 127) << 14 | (at[8] & 127) << 7 | (at[9] & 127));
        if (tag >= left) return nullptr;
        at += tag;
        left -= tag;
    }
    if (left < 4 || at[0] != 0xFF || (at[1] & 0xE0) != 0xE0) return nullptr;
    auto decoder = std::make_unique<mp3dec_t>();
    mp3dec_init(decoder.get());
    auto buffer = std::make_shared<SampleBuffer>();
    std::vector<mp3d_sample_t> samples(MINIMP3_MAX_SAMPLES_PER_FRAME);
    while (left > 0) {
        mp3dec_frame_info_t info{};
        const int count = mp3dec_decode_frame(decoder.get(), at, left, samples.data(), &info);
        if (info.frame_bytes <= 0) break;
        at += info.frame_bytes;
        left -= info.frame_bytes;
        if (!count) continue;
        if (buffer->samples.empty()) {
            buffer->channels = info.channels;
            buffer->frequency = info.hz;
        } else if (buffer->channels != info.channels || buffer->frequency != info.hz) {
            break;
        }
        buffer->samples.insert(buffer->samples.end(), samples.begin(), samples.begin() + count * info.channels);
    }
    return buffer->samples.empty() ? nullptr : buffer;
}

std::shared_ptr<const SampleBuffer> DecodeWave(const void* data, const std::size_t size) {
    if (size >= 4 && std::memcmp(data, "RIFF", 4)) return DecodeMp3(data, size);
    auto* io = SDL_IOFromConstMem(data, size);
    if (!io) return nullptr;
    SDL_AudioSpec source{};
    Uint8* bytes{};
    Uint32 length{};
    if (!SDL_LoadWAV_IO(io, true, &source, &bytes, &length)) return nullptr;
    const SDL_AudioSpec target{SDL_AUDIO_S16, std::min(source.channels, 2), source.freq};
    Uint8* converted{};
    int convertedLength{};
    const bool success = SDL_ConvertAudioSamples(&source, bytes, static_cast<int>(length),
                                                 &target, &converted, &convertedLength);
    SDL_free(bytes);
    if (!success) return nullptr;
    auto buffer = std::make_shared<SampleBuffer>();
    buffer->channels = target.channels;
    buffer->frequency = target.freq;
    const auto* samples = reinterpret_cast<const std::int16_t*>(converted);
    buffer->samples.assign(samples, samples + convertedLength / sizeof(std::int16_t));
    SDL_free(converted);
    return buffer->frames() ? buffer : nullptr;
}

}

void MixVoices(AudioMixer& mixer, float* output, const std::size_t frames) {
    for (auto& voice : mixer.voices) {
        if (!voice.playing || voice.paused || !voice.buffer) continue;
        const auto& buffer = *voice.buffer;
        const auto length = static_cast<double>(buffer.frames());
        const auto last = buffer.frames() - 1;
        const double step = static_cast<double>(buffer.frequency) * voice.pitch / mixer.frequency;
        const float gain = voice.volume / 100.f * mixer.masterVolume / 32768.f;
        const float left = gain * (voice.pan > 0 ? 1.f - voice.pan / 100.f : 1.f);
        const float right = gain * (voice.pan < 0 ? 1.f + voice.pan / 100.f : 1.f);
        const auto* samples = buffer.samples.data();
        for (std::size_t frame = 0; frame < frames; ++frame) {
            if (voice.position >= length) {
                if (!voice.loop) {
                    voice.playing = false;
                    break;
                }
                voice.position = std::fmod(voice.position, length);
            }
            const auto index = std::min(static_cast<std::size_t>(voice.position), last);
            const auto next = index < last ? index + 1 : voice.loop ? 0 : last;
            const auto fraction = static_cast<float>(voice.position - static_cast<double>(index));
            const auto sample = [&](const int channel) {
                const float a = samples[index * buffer.channels + channel];
                const float b = samples[next * buffer.channels + channel];
                return a + (b - a) * fraction;
            };
            const float first = sample(0);
            output[frame * 2] += first * left;
            output[frame * 2 + 1] += (buffer.channels > 1 ? sample(1) : first) * right;
            voice.position += step;
        }
    }
}

void SetMasterVolume(AudioMixer& mixer, const int volume) {
    const MixerLock lock(mixer);
    mixer.masterVolume = static_cast<float>(std::clamp(volume, 0, 100)) / 100.f;
}

void CloseAudio(AudioMixer& mixer) {
    if (mixer.stream) {
        SDL_DestroyAudioStream(mixer.stream);
        mixer.stream = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    for (auto& voice : mixer.voices) {
        voice.playing = false;
        ++voice.generation;
    }
}

HEFFECT HGE::Effect_Load(const char* data, const DWORD size) {
    auto& mixer = impl_->audio;
    if (!data) {
        impl_->errorMessage = "Sound source cannot be null.";
        return nullptr;
    }
    std::shared_ptr<const SampleBuffer> buffer;
    if (size) {
        buffer = DecodeWave(data, size);
    } else {
        std::ifstream stream(std::filesystem::path(data), std::ios::binary);
        const std::vector<char> bytes{std::istreambuf_iterator<char>(stream), {}};
        buffer = DecodeWave(bytes.data(), bytes.size());
    }
    if (!buffer) {
        impl_->errorMessage = "Could not decode the sound effect.";
        return nullptr;
    }
    auto effect = std::make_unique<EffectEntry>();
    effect->buffer = std::move(buffer);
    auto* result = effect.get();
    mixer.effects.push_back(std::move(effect));
    mixer.knownEffects.insert(result);
    return result;
}

void HGE::Effect_Free(HEFFECT effect) {
    // A voice that is still playing keeps its own reference to the samples.
    if (effect && impl_->audio.knownEffects.contains(effect)) {
        effect->buffer.reset();
    }
}

HCHANNEL HGE::Effect_Play(HEFFECT effect) {
    return Effect_PlayEx(effect);
}

HCHANNEL HGE::Effect_PlayEx(HEFFECT effect, const int volume, const int pan,
                            const float pitch, const bool loop) {
    auto& state = *impl_;
    auto& mixer = state.audio;
    if (!effect || !mixer.knownEffects.contains(effect) || !effect->buffer) {
        state.errorMessage = "Cannot play an invalid or unloaded sound effect.";
        return nullptr;
    }
    if (!System_GetState(HGE_USESOUND)) {
        return nullptr;
    }
    if (!(pitch > 0.f)) {
        state.errorMessage = "Sound pitch must be greater than zero.";
        return nullptr;
    }
    if (!OpenAudio(mixer, System_GetState(HGE_SAMPLERATE), state.errorMessage)) {
        return nullptr;
    }

    const MixerLock lock(mixer);
    auto voice = std::find_if(mixer.voices.begin(), mixer.voices.end(),
                              [](const AudioVoice& candidate) { return !candidate.playing; });
    if (voice == mixer.voices.end()) {
        if (mixer.voices.size() >= maxVoices) {
            state.errorMessage = "The sound channel limit has been reached.";
            return nullptr;
        }
        voice = mixer.voices.emplace(mixer.voices.end());
    }
    const auto generation = voice->generation + 1;
    *voice = {};
    voice->buffer = effect->buffer;
    voice->generation = generation;
    voice->pitch = pitch;
    voice->volume = std::clamp(volume, 0, 100);
    voice->pan = std::clamp(pan, -100, 100);
    voice->loop = loop;
    voice->playing = true;

    auto handle = std::make_unique<ChannelEntry>();
    handle->voice = static_cast<std::size_t>(voice - mixer.voices.begin());
    handle->generation = generation;
    auto* result = handle.get();
    mixer.channels.push_back(std::move(handle));
    mixer.knownChannels.insert(result);
    return result;
}

void HGE::Channel_SetVolume(HCHANNEL channel, const int volume) {
    const MixerLock lock(impl_->audio);
    if (auto* voice = GetVoice(impl_->audio, channel)) {
        voice->volume = std::clamp(volume, 0, 100);
    }
}

void HGE::Channel_Pause(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    if (auto* voice = GetVoice(impl_->audio, channel)) {
        voice->paused = true;
    }
}

void HGE::Channel_Resume(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    if (auto* voice = GetVoice(impl_->audio, channel)) {
        // A finished channel starts over, as it did with BASS.
        if (!voice->playing) voice->position = 0.;
        voice->playing = true;
        voice->paused = false;
    }
}

void HGE::Channel_Stop(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    if (auto* voice = GetVoice(impl_->audio, channel)) {
        voice->playing = false;
        voice->paused = false;
        voice->position = 0.;
    }
}

bool HGE::Channel_IsPlaying(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    const auto* voice = GetVoice(impl_->audio, channel);
    return voice && voice->playing && !voice->paused;
}

float HGE::Channel_GetLength(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    const auto* voice = GetVoice(impl_->audio, channel);
    return voice ? static_cast<float>(voice->buffer->frames()) / voice->buffer->frequency : 0.f;
}

float HGE::Channel_GetPos(HCHANNEL channel) {
    const MixerLock lock(impl_->audio);
    const auto* voice = GetVoice(impl_->audio, channel);
    return voice ? static_cast<float>(voice->position / voice->buffer->frequency) : 0.f;
}

void HGE::Channel_SetPos(HCHANNEL channel, const float seconds) {
    const MixerLock lock(impl_->audio);
    if (auto* voice = GetVoice(impl_->audio, channel)) {
        voice->position = std::clamp(static_cast<double>(seconds) * voice->buffer->frequency, 0.,
                                     static_cast<double>(voice->buffer->frames()));
    }
}
