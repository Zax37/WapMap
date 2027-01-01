#ifndef WAPMAP_HGE_INTERNAL_H
#define WAPMAP_HGE_INTERNAL_H

#include "hge.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

// ---- graphics.cpp ---------------------------------------------------------

struct TextureEntry {
    unsigned int handle{};          // OpenGL texture name
    int width{};
    int height{};
    bool renderTarget{};            // owned by a TargetEntry, read-only for callers
    bool blank{};                   // created without contents, nothing uploaded yet
    std::vector<DWORD> pixels;      // CPU copy in HGE's ARGB layout, filled on first lock
    bool pixelsCached{};
    bool locked{};
    bool lockReadOnly{};
    int lockLeft{};
    int lockTop{};
    int lockWidth{};
    int lockHeight{};
};

struct SurfaceEntry {
    TargetEntry* target{};
    std::vector<DWORD> pixels;
};

struct TargetEntry {
    unsigned int framebuffer{};
    TextureEntry texture;
    SurfaceEntry surface;
};

struct GraphicsVertex {
    float x, y, u, v;
    DWORD color;
};

struct ClipRect {
    int left{}, top{}, right{}, bottom{};
    bool operator==(const ClipRect&) const = default;
};

struct DrawCommand {
    HTEXTURE texture{};
    int blend{};
    bool lines{};
    ClipRect clip;
    std::size_t first{};
    std::size_t count{};
};

struct GraphicsState {
    SDL_Window* window{};
    bool sceneOpen{};
    HTARGET target{};
    ClipRect clip;
    // Column-major 2x3 matrix; HGE transforms are applied while batching.
    std::array<float, 6> transform{1.f, 0.f, 0.f, 1.f, 0.f, 0.f};
    bool transformed{};
    std::vector<GraphicsVertex> vertices;
    std::vector<DrawCommand> commands;
};

// The OpenGL objects live beside the current context, so they are shared by the
// application window and by tests that render to off-screen targets only.
bool CreateGraphicsDevice(std::string& error);
void DestroyGraphicsDevice();
void ClearBackbuffer(const GraphicsState& graphics);
// ImGui forces linear sampling by default. Sprites and maps need the filter
// chosen by their own texture.
struct ImDrawData;
void UseTextureFilters(ImDrawData* drawData);

// ---- audio.cpp ------------------------------------------------------------

struct SampleBuffer {
    std::vector<std::int16_t> samples;  // interleaved
    int channels{};
    int frequency{};
    std::size_t frames() const { return channels ? samples.size() / channels : 0; }
};

struct EffectEntry {
    std::shared_ptr<const SampleBuffer> buffer;
};

struct AudioVoice {
    std::shared_ptr<const SampleBuffer> buffer;
    std::uint64_t generation{};
    double position{};              // in source frames
    float pitch{1.f};
    int volume{100};
    int pan{};
    bool loop{};
    bool playing{};                 // false once finished or stopped
    bool paused{};
};

struct ChannelEntry {
    std::size_t voice{};
    std::uint64_t generation{};
};

struct AudioMixer {
    SDL_AudioStream* stream{};
    int frequency{};
    float masterVolume{1.f};
    std::vector<AudioVoice> voices;
    std::vector<std::unique_ptr<EffectEntry>> effects;
    std::unordered_set<HEFFECT> knownEffects;
    std::vector<std::unique_ptr<ChannelEntry>> channels;
    std::unordered_set<HCHANNEL> knownChannels;
};

void SetMasterVolume(AudioMixer& mixer, int volume);
void CloseAudio(AudioMixer& mixer);
// Adds the active voices to an interleaved stereo buffer.
void MixVoices(AudioMixer& mixer, float* output, std::size_t frames);

// ---- shared state ---------------------------------------------------------

struct HGE::Impl {
    SDL_Window* window{};
    SDL_GLContext glContext{};
    bool videoInitialized{};
    bool closed{};                  // the main loop ended; the window outlives it
    bool drawing{};                 // inside DrawFrame, which can't be entered again
    std::uint64_t applicationStart{};
    std::uint64_t frameStart{};
    std::uint64_t fpsStart{};
    Uint64 frameEnd{};
    int unpacedFrames{};
    std::map<hgeBoolState, bool> boolStates;
    std::map<hgeFuncState, hgeCallback> callbacks;
    std::map<hgeIntState, int> intStates{
        {HGE_SCREENWIDTH, 800},
        {HGE_SCREENHEIGHT, 600},
        {HGE_SCREENBPP, 32},
        {HGE_SAMPLERATE, 44100},
        {HGE_FXVOLUME, 100},
        {HGE_MUSVOLUME, 100},
        {HGE_STREAMVOLUME, 100},
        {HGE_FPS, HGEFPS_VSYNC},
        {HGE_BORDER_WIDTH, 5}
    };
    std::map<hgeStringState, std::string> stringStates;
    std::vector<std::string> draggedFiles;
    std::string errorMessage;
    std::mt19937 random{std::random_device{}()};
    std::array<bool, 256> currentKeys{};
    std::array<bool, 256> previousKeys{};
    std::array<bool, 256> pressedKeys{};
    std::array<bool, 256> releasedKeys{};
    std::unordered_set<int> imguiCapturedKeyCodes;
    std::array<bool, 3> imguiCapturedMouseButtons{};
    bool leftShift{};
    bool rightShift{};
    bool leftControl{};
    bool rightControl{};
    bool leftAlt{};
    bool rightAlt{};
    std::deque<hgeInputEvent> inputEvents;
    int inputChar{};
    int mouseX{};
    int mouseY{};
    int physicalMouseX{};
    int physicalMouseY{};
    int physicalMouseScreenX{};
    int physicalMouseScreenY{};
    int mouseWheel{};
    float wheelRemainder{};
    bool mouseOver{};
    bool imguiInitialized{};
    bool imguiOwnsCursor{};
    SDL_Cursor* imguiCursor{};
    bool imguiKeyboardCaptureOverride{};
    std::vector<int> sharedKeys;
    bool applicationFocused{};
    float delta{};
    int fps{};
    unsigned framesSinceFpsUpdate{};
    bool initialized{};
    AudioMixer audio;
    GraphicsState graphics;

#ifdef WAPMAP_ENABLE_IMGUI
    bool CapturePointer(SDL_Point position) const;
#endif
};

#endif
