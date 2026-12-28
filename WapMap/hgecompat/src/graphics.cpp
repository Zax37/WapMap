/*
** WapMap HGE compatibility layer: 2D renderer on OpenGL 3
** HGE-derived interface portions are covered by ../LICENSE.txt.
*/
#include "hge_internal.h"
#include "rgbaImage.h"

#include <SDL3/SDL_opengl.h>

#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "../../third_party/stb_image.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>

namespace {

#define WAPMAP_GL_FUNCTIONS(X)                                  \
    X(PFNGLCREATESHADERPROC, CreateShader)                      \
    X(PFNGLSHADERSOURCEPROC, ShaderSource)                      \
    X(PFNGLCOMPILESHADERPROC, CompileShader)                    \
    X(PFNGLGETSHADERIVPROC, GetShaderiv)                        \
    X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog)              \
    X(PFNGLDELETESHADERPROC, DeleteShader)                      \
    X(PFNGLCREATEPROGRAMPROC, CreateProgram)                    \
    X(PFNGLATTACHSHADERPROC, AttachShader)                      \
    X(PFNGLBINDATTRIBLOCATIONPROC, BindAttribLocation)          \
    X(PFNGLLINKPROGRAMPROC, LinkProgram)                        \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv)                      \
    X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog)            \
    X(PFNGLDELETEPROGRAMPROC, DeleteProgram)                    \
    X(PFNGLUSEPROGRAMPROC, UseProgram)                          \
    X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)          \
    X(PFNGLUNIFORM1IPROC, Uniform1i)                            \
    X(PFNGLUNIFORM4FPROC, Uniform4f)                            \
    X(PFNGLGENBUFFERSPROC, GenBuffers)                          \
    X(PFNGLDELETEBUFFERSPROC, DeleteBuffers)                    \
    X(PFNGLBINDBUFFERPROC, BindBuffer)                          \
    X(PFNGLBUFFERDATAPROC, BufferData)                          \
    X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays)                \
    X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays)          \
    X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray)                \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray)\
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer)        \
    X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers)                \
    X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers)          \
    X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer)                \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D)      \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus)  \
    X(PFNGLBLENDEQUATIONPROC, BlendEquation)                    \
    X(PFNGLACTIVETEXTUREPROC, ActiveTexture)                    \
    X(PFNGLGENERATEMIPMAPPROC, GenerateMipmap)

struct GraphicsDevice {
#define WAPMAP_GL_MEMBER(type, name) type name{};
    WAPMAP_GL_FUNCTIONS(WAPMAP_GL_MEMBER)
#undef WAPMAP_GL_MEMBER
    PFNGLBINDSAMPLERPROC BindSampler{};     // optional, OpenGL 3.3
    bool ready{};
    GLuint program{};
    GLint projection{-1};
    GLint additive{-1};
    GLuint vertexArray{};
    GLuint vertexBuffer{};
    GLuint whiteTexture{};
    GLint maxTextureSize{};
} device;

constexpr std::size_t maxBatchedVertices = 60000;

// D3D9 pixel centres sit on integers, and HGE compensates by moving everything
// half a pixel up and left. Filled quads then cover exactly the pixels between
// their edges, as in OpenGL. A line on integer coordinates however runs along
// the border between two pixels, and D3D9 resolves the tie to the upper/left
// one. The nudge makes OpenGL resolve it the same way.
constexpr float lineNudge = 1.f / 64.f;

const char* const vertexShader = R"(#version 130
in vec2 position;
in vec2 textureCoordinates;
in vec4 color;
uniform vec4 projection;
out vec2 uv;
out vec4 diffuse;
void main() {
    uv = textureCoordinates;
    diffuse = color.bgra;
    gl_Position = vec4(position * projection.xy + projection.zw, 0.0, 1.0);
}
)";

const char* const fragmentShader = R"(#version 130
uniform sampler2D image;
uniform int additive;
in vec2 uv;
in vec4 diffuse;
out vec4 result;
void main() {
    vec4 texel = texture(image, uv);
    result = additive != 0 ? vec4(texel.rgb + diffuse.rgb, texel.a * diffuse.a)
                           : texel * diffuse;
}
)";

GLuint CompileShader(const GLenum type, const char* source, std::string& error) {
    const GLuint shader = device.CreateShader(type);
    device.ShaderSource(shader, 1, &source, nullptr);
    device.CompileShader(shader);
    GLint compiled{};
    device.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled) return shader;
    char log[1024]{};
    device.GetShaderInfoLog(shader, sizeof(log), nullptr, log);
    error = std::string("Could not compile a shader: ") + log;
    device.DeleteShader(shader);
    return 0;
}

bool CreateProgram(std::string& error) {
    const GLuint vertex = CompileShader(GL_VERTEX_SHADER, vertexShader, error);
    if (!vertex) return false;
    const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentShader, error);
    if (!fragment) {
        device.DeleteShader(vertex);
        return false;
    }
    device.program = device.CreateProgram();
    device.AttachShader(device.program, vertex);
    device.AttachShader(device.program, fragment);
    device.BindAttribLocation(device.program, 0, "position");
    device.BindAttribLocation(device.program, 1, "textureCoordinates");
    device.BindAttribLocation(device.program, 2, "color");
    device.LinkProgram(device.program);
    device.DeleteShader(vertex);
    device.DeleteShader(fragment);
    GLint linked{};
    device.GetProgramiv(device.program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024]{};
        device.GetProgramInfoLog(device.program, sizeof(log), nullptr, log);
        error = std::string("Could not link the sprite shader: ") + log;
        return false;
    }
    device.projection = device.GetUniformLocation(device.program, "projection");
    device.additive = device.GetUniformLocation(device.program, "additive");
    device.UseProgram(device.program);
    device.Uniform1i(device.GetUniformLocation(device.program, "image"), 0);
    device.UseProgram(0);
    return true;
}

// ARGB DWORDs are B, G, R, A in memory, which OpenGL can read without conversion.
constexpr GLenum pixelFormat = GL_BGRA;
constexpr GLenum pixelType = GL_UNSIGNED_INT_8_8_8_8_REV;

GLuint CreateNativeTexture(const GLint format, const int width, const int height,
                           const DWORD* pixels, const bool smooth, const bool mipmap) {
    while (glGetError() != GL_NO_ERROR) {}
    GLuint handle{};
    glGenTextures(1, &handle);
    glBindTexture(GL_TEXTURE_2D, handle);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    const GLint filter = smooth ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    mipmap ? (smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST) : filter);
    // Direct3D wraps texture coordinates by default; tiled backgrounds rely on it.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, pixelFormat, pixelType, pixels);
    if (mipmap) device.GenerateMipmap(GL_TEXTURE_2D);
    const bool failed = glGetError() != GL_NO_ERROR;
    glBindTexture(GL_TEXTURE_2D, 0);
    if (failed) {
        glDeleteTextures(1, &handle);
        return 0;
    }
    return handle;
}

bool IsValidTextureSize(const int width, const int height) {
    return device.ready && width > 0 && height > 0 &&
           width <= device.maxTextureSize && height <= device.maxTextureSize;
}

SDL_Point GetTargetSize(const GraphicsState& graphics) {
    if (graphics.target) {
        return {graphics.target->texture.width, graphics.target->texture.height};
    }
    SDL_Point size{};
    if (graphics.window) SDL_GetWindowSizeInPixels(graphics.window, &size.x, &size.y);
    return size;
}

void ResetClipping(GraphicsState& graphics) {
    const auto size = GetTargetSize(graphics);
    graphics.clip = {0, 0, size.x, size.y};
}

void ApplyScissor(const GraphicsState& graphics, const ClipRect& clip, const int targetHeight) {
    // Render targets keep their first row at texture coordinate 0, like D3D.
    // The window's framebuffer has its origin at the bottom.
    glScissor(clip.left, graphics.target ? clip.top : targetHeight - clip.bottom,
              clip.right - clip.left, clip.bottom - clip.top);
}

void DiscardBatch(GraphicsState& graphics) {
    graphics.vertices.clear();
    graphics.commands.clear();
}

void Flush(GraphicsState& graphics) {
    if (!graphics.sceneOpen || !device.ready || graphics.commands.empty()) {
        DiscardBatch(graphics);
        return;
    }
    const auto size = GetTargetSize(graphics);
    device.BindVertexArray(device.vertexArray);
    device.BindBuffer(GL_ARRAY_BUFFER, device.vertexBuffer);
    device.BufferData(GL_ARRAY_BUFFER,
                      static_cast<GLsizeiptr>(graphics.vertices.size() * sizeof(GraphicsVertex)),
                      graphics.vertices.data(), GL_STREAM_DRAW);
    device.UseProgram(device.program);
    const float scaleX = 2.f / static_cast<float>(size.x);
    const float scaleY = 2.f / static_cast<float>(size.y);
    if (graphics.target) {
        device.Uniform4f(device.projection, scaleX, scaleY, -1.f, -1.f);
    } else {
        device.Uniform4f(device.projection, scaleX, -scaleY, -1.f, 1.f);
    }

    GLuint boundTexture = 0;
    int appliedBlend = -1;
    ClipRect appliedClip{-1, -1, -1, -1};
    for (const auto& command : graphics.commands) {
        if (!(command.clip == appliedClip)) {
            ApplyScissor(graphics, command.clip, size.y);
            appliedClip = command.clip;
        }
        const GLuint texture = command.texture ? command.texture->handle : device.whiteTexture;
        if (texture != boundTexture) {
            glBindTexture(GL_TEXTURE_2D, texture);
            boundTexture = texture;
        }
        if (command.blend != appliedBlend) {
            glBlendFunc(GL_SRC_ALPHA,
                        (command.blend & BLEND_ALPHABLEND) ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
            device.Uniform1i(device.additive, (command.blend & BLEND_COLORADD) ? 1 : 0);
            appliedBlend = command.blend;
        }
        glDrawArrays(command.lines ? GL_LINES : GL_TRIANGLES, static_cast<GLint>(command.first),
                     static_cast<GLsizei>(command.count));
    }
    DiscardBatch(graphics);
}

// Returns false when the clip region is empty and nothing would be visible.
bool PrepareBatch(GraphicsState& graphics, const HTEXTURE texture, const int blend,
                  const bool lines, const std::size_t vertexCount) {
    if (graphics.clip.left >= graphics.clip.right || graphics.clip.top >= graphics.clip.bottom) {
        return false;
    }
    if (graphics.vertices.size() + vertexCount > maxBatchedVertices) {
        Flush(graphics);
    }
    if (!graphics.commands.empty()) {
        const auto& last = graphics.commands.back();
        if (last.texture == texture && last.blend == blend && last.lines == lines &&
            last.clip == graphics.clip) {
            return true;
        }
    }
    graphics.commands.push_back({texture, blend, lines, graphics.clip, graphics.vertices.size(), 0});
    return true;
}

void AddVertex(GraphicsState& graphics, float x, float y, const float u, const float v,
               const DWORD color, const float nudge = 0.f) {
    if (graphics.transformed) {
        const auto& m = graphics.transform;
        const float transformedX = m[0] * x + m[2] * y + m[4];
        y = m[1] * x + m[3] * y + m[5];
        x = transformedX;
    }
    graphics.vertices.push_back({x - nudge, y - nudge, u, v, color});
    ++graphics.commands.back().count;
}

bool ResolveLockBounds(const int textureWidth, const int textureHeight, const int left,
                       const int top, int& width, int& height) {
    width = width == 0 ? textureWidth - left : width;
    height = height == 0 ? textureHeight - top : height;
    return left >= 0 && top >= 0 && width > 0 && height > 0 &&
           left <= textureWidth - width && top <= textureHeight - height;
}

std::vector<unsigned char> ReadFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream) return {};
    const auto size = stream.tellg();
    if (size <= 0) return {};
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(bytes.data()), size)) return {};
    return bytes;
}

}

std::optional<RgbaImage> DecodeImage(const void* data, const std::size_t size) {
    if (!data || !size || size > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return std::nullopt;
    }
    int width{}, height{}, components{};
    auto* pixels = stbi_load_from_memory(static_cast<const stbi_uc*>(data), static_cast<int>(size),
                                         &width, &height, &components, 4);
    if (!pixels) return std::nullopt;
    RgbaImage image(width, height);
    std::copy_n(pixels, image.bytes.size(), image.bytes.begin());
    stbi_image_free(pixels);
    return image;
}

bool CreateGraphicsDevice(std::string& error) {
    DestroyGraphicsDevice();
#define WAPMAP_GL_LOAD(type, name)                                              \
    device.name = reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));    \
    if (!device.name) {                                                         \
        error = "OpenGL 3.0 is required, but gl" #name " is not available.";    \
        return false;                                                           \
    }
    WAPMAP_GL_FUNCTIONS(WAPMAP_GL_LOAD)
#undef WAPMAP_GL_LOAD
    GLint major{}, minor{};
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    if (major > 3 || (major == 3 && minor >= 3)) {
        device.BindSampler =
            reinterpret_cast<PFNGLBINDSAMPLERPROC>(SDL_GL_GetProcAddress("glBindSampler"));
    }
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &device.maxTextureSize);
    if (!CreateProgram(error)) return false;

    device.GenVertexArrays(1, &device.vertexArray);
    device.BindVertexArray(device.vertexArray);
    device.GenBuffers(1, &device.vertexBuffer);
    device.BindBuffer(GL_ARRAY_BUFFER, device.vertexBuffer);
    device.EnableVertexAttribArray(0);
    device.EnableVertexAttribArray(1);
    device.EnableVertexAttribArray(2);
    constexpr GLsizei stride = sizeof(GraphicsVertex);
    device.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride,
                               reinterpret_cast<void*>(offsetof(GraphicsVertex, x)));
    device.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride,
                               reinterpret_cast<void*>(offsetof(GraphicsVertex, u)));
    device.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride,
                               reinterpret_cast<void*>(offsetof(GraphicsVertex, color)));
    device.BindVertexArray(0);

    constexpr DWORD white = 0xFFFFFFFF;
    device.whiteTexture = CreateNativeTexture(GL_RGBA8, 1, 1, &white, false, false);
    if (!device.whiteTexture) {
        error = "OpenGL could not create a texture.";
        return false;
    }
    device.ready = true;
    return true;
}

void DestroyGraphicsDevice() {
    if (device.whiteTexture) glDeleteTextures(1, &device.whiteTexture);
    if (device.vertexBuffer) device.DeleteBuffers(1, &device.vertexBuffer);
    if (device.vertexArray) device.DeleteVertexArrays(1, &device.vertexArray);
    if (device.program) device.DeleteProgram(device.program);
    device = {};
}

void ClearBackbuffer(const GraphicsState& graphics) {
    if (!device.ready) return;
    const auto size = GetTargetSize(graphics);
    device.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, size.x, size.y);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
}

#ifdef WAPMAP_ENABLE_IMGUI
void UseTextureFilters(ImDrawData* drawData) {
    const auto callback = ImGui::GetPlatformIO().DrawCallback_SetSamplerFromTex;
    if (!drawData || !callback) return;
    for (auto* list : drawData->CmdLists) {
        if (list->CmdBuffer.empty()) continue;
        // The sampler stays selected for the rest of this viewport.
        ImDrawCmd command = list->CmdBuffer.front();
        command.ElemCount = 0;
        command.UserCallback = callback;
        command.UserCallbackData = nullptr;
        command.UserCallbackDataSize = 0;
        command.UserCallbackDataOffset = -1;
        list->CmdBuffer.push_front(command);
        return;
    }
}
#endif

bool HGE::Gfx_BeginScene(HTARGET target) {
    auto& state = *impl_;
    auto& graphics = state.graphics;
    if (graphics.sceneOpen) {
        state.errorMessage = "A graphics scene is already open.";
        return false;
    }
    if (!device.ready || (!target && !graphics.window)) {
        state.errorMessage = "Cannot begin a scene without an open window.";
        return false;
    }
    DiscardBatch(graphics);
    graphics.target = target;
    graphics.sceneOpen = true;
    // A new pass must not inherit the previous GUI's scissor or transform, nor
    // any OpenGL state changed by ImGui in between.
    ResetClipping(graphics);
    graphics.transformed = false;
    const auto size = GetTargetSize(graphics);
    device.BindFramebuffer(GL_FRAMEBUFFER, target ? target->framebuffer : 0);
    glViewport(0, 0, size.x, size.y);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    device.BlendEquation(GL_FUNC_ADD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    device.ActiveTexture(GL_TEXTURE0);
    if (device.BindSampler) device.BindSampler(0, 0);
    return true;
}

void HGE::Gfx_EndScene() {
    auto& graphics = impl_->graphics;
    Flush(graphics);
    if (graphics.sceneOpen && graphics.target) {
        device.BindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    graphics.sceneOpen = false;
    graphics.target = nullptr;
}

void HGE::Gfx_Clear(const DWORD color) {
    auto& graphics = impl_->graphics;
    Flush(graphics);
    if (!graphics.sceneOpen) return;
    ApplyScissor(graphics, graphics.clip, GetTargetSize(graphics).y);
    glClearColor(GETR(color) / 255.f, GETG(color) / 255.f, GETB(color) / 255.f, GETA(color) / 255.f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void HGE::Gfx_FlushBuffer() {
    Flush(impl_->graphics);
}

void HGE::Gfx_RenderLine(const float x1, const float y1, const float x2, const float y2,
                         const DWORD color, const float) {
    auto& graphics = impl_->graphics;
    if (!graphics.sceneOpen || !PrepareBatch(graphics, nullptr, BLEND_DEFAULT, true, 2)) {
        return;
    }
    AddVertex(graphics, x1, y1, 0.f, 0.f, color, lineNudge);
    AddVertex(graphics, x2, y2, 0.f, 0.f, color, lineNudge);
}

void HGE::Gfx_RenderTriple(const hgeTriple* triple) {
    auto& graphics = impl_->graphics;
    if (!graphics.sceneOpen || !triple ||
        !PrepareBatch(graphics, triple->tex, triple->blend, false, 3)) {
        return;
    }
    for (const auto& vertex : triple->v) {
        AddVertex(graphics, vertex.x, vertex.y, vertex.tx, vertex.ty, vertex.col);
    }
}

void HGE::Gfx_RenderQuad(const hgeQuad* quad, const bool filled) {
    auto& graphics = impl_->graphics;
    if (!graphics.sceneOpen || !quad) {
        return;
    }
    const auto& v = quad->v;
    if (!filled) {
        // As in HGE: one colour, and the first line also covers the corner pixel.
        Gfx_RenderLine(v[0].x - 1, v[0].y, v[1].x, v[1].y, v[0].col);
        Gfx_RenderLine(v[1].x, v[1].y, v[2].x, v[2].y, v[0].col);
        Gfx_RenderLine(v[2].x, v[2].y, v[3].x, v[3].y, v[0].col);
        Gfx_RenderLine(v[3].x, v[3].y, v[0].x, v[0].y, v[0].col);
        return;
    }
    if (!PrepareBatch(graphics, quad->tex, quad->blend, false, 6)) return;
    for (const int index : {0, 1, 2, 2, 3, 0}) {
        AddVertex(graphics, v[index].x, v[index].y, v[index].tx, v[index].ty, v[index].col);
    }
}

void HGE::Gfx_SetClipping(const int x, const int y, const int width, const int height) {
    auto& graphics = impl_->graphics;
    ResetClipping(graphics);
    if (width <= 0 || height <= 0) return;
    const auto size = GetTargetSize(graphics);
    auto& clip = graphics.clip;
    clip.left = std::clamp(x, 0, size.x);
    clip.top = std::clamp(y, 0, size.y);
    clip.right = std::clamp(x + width, clip.left, size.x);
    clip.bottom = std::clamp(y + height, clip.top, size.y);
}

void HGE::Gfx_GetClipping(int* x, int* y, int* width, int* height) {
    // HGE reports the effective bounds, including after SetClipping() resets
    // to the full target. Selection borders use these bounds for each slice.
    const auto& clip = impl_->graphics.clip;
    if (x) *x = clip.left;
    if (y) *y = clip.top;
    if (width) *width = clip.right - clip.left;
    if (height) *height = clip.bottom - clip.top;
}

void HGE::Gfx_SetTransform(const float x, const float y, const float dx, const float dy,
                           const float rotation, const float hscale, const float vscale) {
    auto& graphics = impl_->graphics;
    // HGE uses vscale == 0 as the identity sentinel and clockwise-negative rotation.
    graphics.transformed = vscale != 0.f;
    if (!graphics.transformed) return;
    const float cosine = std::cos(-rotation), sine = std::sin(-rotation);
    auto& m = graphics.transform;
    m[0] = cosine * hscale;
    m[1] = sine * hscale;
    m[2] = -sine * vscale;
    m[3] = cosine * vscale;
    m[4] = x + dx - (m[0] * x + m[2] * y);
    m[5] = y + dy - (m[1] * x + m[3] * y);
}

HTARGET HGE::Target_Create(const int width, const int height, const bool) {
    if (!IsValidTextureSize(width, height)) {
        impl_->errorMessage = "Unsupported render-target dimensions.";
        return nullptr;
    }
    auto target = std::make_unique<TargetEntry>();
    // HGE targets are X8R8G8B8: blending must not leave holes in their alpha.
    target->texture.handle = CreateNativeTexture(GL_RGB8, width, height, nullptr,
                                                 System_GetState(HGE_TEXTUREFILTER), false);
    if (!target->texture.handle) {
        impl_->errorMessage = "OpenGL could not create the render target.";
        return nullptr;
    }
    target->texture.width = width;
    target->texture.height = height;
    target->texture.renderTarget = true;
    target->surface.target = target.get();

    GLint previous{};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    device.GenFramebuffers(1, &target->framebuffer);
    device.BindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
    device.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                target->texture.handle, 0);
    const bool complete = device.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete) {
        const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (scissor) glEnable(GL_SCISSOR_TEST);
    }
    device.BindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
    if (!complete) {
        device.DeleteFramebuffers(1, &target->framebuffer);
        glDeleteTextures(1, &target->texture.handle);
        impl_->errorMessage = "OpenGL does not support this render target.";
        return nullptr;
    }
    return target.release();
}

void HGE::Target_Free(HTARGET target) {
    if (!target) {
        return;
    }
    auto& graphics = impl_->graphics;
    Flush(graphics);
    if (graphics.target == target) {
        Gfx_EndScene();
    }
    if (device.ready) {
        device.DeleteFramebuffers(1, &target->framebuffer);
        glDeleteTextures(1, &target->texture.handle);
    }
    delete target;
}

HTEXTURE HGE::Target_GetTexture(HTARGET target) {
    return target ? &target->texture : nullptr;
}

HSURFACE HGE::Target_GetSurface(HTARGET target) {
    return target ? &target->surface : nullptr;
}

DWORD* HGE::Surface_Lock(HSURFACE surface, const bool, const int left, const int top,
                         int width, int height) {
    if (!surface || !surface->target || !device.ready) {
        return nullptr;
    }
    const auto& texture = surface->target->texture;
    if (!ResolveLockBounds(texture.width, texture.height, left, top, width, height)) {
        return nullptr;
    }
    Flush(impl_->graphics);
    GLint previous{};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    device.BindFramebuffer(GL_FRAMEBUFFER, surface->target->framebuffer);
    surface->pixels.resize(static_cast<std::size_t>(texture.width) *
                           static_cast<std::size_t>(texture.height));
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, texture.width, texture.height, pixelFormat, pixelType, surface->pixels.data());
    device.BindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
    return surface->pixels.data() + static_cast<std::size_t>(top) * texture.width + left;
}

HTEXTURE HGE::Texture_Create(const int width, const int height) {
    if (!IsValidTextureSize(width, height)) {
        impl_->errorMessage = "Unsupported texture dimensions.";
        return nullptr;
    }
    auto texture = std::make_unique<TextureEntry>();
    texture->handle = CreateNativeTexture(GL_RGBA8, width, height, nullptr,
                                          System_GetState(HGE_TEXTUREFILTER), false);
    if (!texture->handle) {
        impl_->errorMessage = "OpenGL could not create the texture.";
        return nullptr;
    }
    texture->width = width;
    texture->height = height;
    texture->blank = true;
    return texture.release();
}

HTEXTURE HGE::Texture_Load(const char* filename, const DWORD size, const bool mipmap) {
    if (!filename) {
        impl_->errorMessage = "Texture source cannot be null.";
        return nullptr;
    }
    std::vector<unsigned char> file;
    if (!size) file = ReadFile(std::filesystem::path(filename));
    const auto image = size ? DecodeImage(filename, size) : DecodeImage(file.data(), file.size());
    if (!image || !IsValidTextureSize(image->width, image->height)) {
        impl_->errorMessage = "Could not load the texture.";
        return nullptr;
    }
    std::vector<DWORD> pixels(static_cast<std::size_t>(image->width) * image->height);
    for (std::size_t index = 0; index < pixels.size(); ++index) {
        const auto* rgba = image->bytes.data() + index * 4;
        pixels[index] = ARGB(rgba[3], rgba[0], rgba[1], rgba[2]);
    }
    auto texture = std::make_unique<TextureEntry>();
    texture->handle = CreateNativeTexture(GL_RGBA8, image->width, image->height, pixels.data(),
                                          System_GetState(HGE_TEXTUREFILTER), mipmap);
    if (!texture->handle) {
        impl_->errorMessage = "OpenGL could not create the texture.";
        return nullptr;
    }
    texture->width = image->width;
    texture->height = image->height;
    return texture.release();
}

void HGE::Texture_Free(HTEXTURE texture) {
    if (!texture || texture->renderTarget) {
        return;
    }
    Flush(impl_->graphics);
    if (device.ready) glDeleteTextures(1, &texture->handle);
    delete texture;
}

int HGE::Texture_GetWidth(HTEXTURE texture, bool) {
    return texture ? texture->width : 0;
}

int HGE::Texture_GetHeight(HTEXTURE texture, bool) {
    return texture ? texture->height : 0;
}

unsigned int HGE::Texture_GetNativeHandle(HTEXTURE texture) const {
    return texture ? texture->handle : 0;
}

DWORD* HGE::Texture_Lock(HTEXTURE texture, const bool readOnly, const int left, const int top,
                         int width, int height) {
    if (!texture || texture->locked || !device.ready || (!readOnly && texture->renderTarget) ||
        !ResolveLockBounds(texture->width, texture->height, left, top, width, height)) {
        return nullptr;
    }
    if (!texture->pixelsCached) {
        const auto count = static_cast<std::size_t>(texture->width) *
                           static_cast<std::size_t>(texture->height);
        texture->pixels.assign(count, 0);
        if (!texture->blank) {
            Flush(impl_->graphics);
            glBindTexture(GL_TEXTURE_2D, texture->handle);
            glPixelStorei(GL_PACK_ALIGNMENT, 4);
            glGetTexImage(GL_TEXTURE_2D, 0, pixelFormat, pixelType, texture->pixels.data());
        }
        // The GPU changes render targets behind the copy's back.
        texture->pixelsCached = !texture->renderTarget;
    }
    texture->lockLeft = left;
    texture->lockTop = top;
    texture->lockWidth = width;
    texture->lockHeight = height;
    texture->lockReadOnly = readOnly;
    texture->locked = true;
    return texture->pixels.data() + static_cast<std::size_t>(top) * texture->width + left;
}

void HGE::Texture_Unlock(HTEXTURE texture) {
    if (!texture || !texture->locked) {
        return;
    }
    texture->locked = false;
    if (!texture->lockReadOnly && device.ready) {
        Flush(impl_->graphics);
        if (texture->blank) {
            // The rest of a new texture is undefined until its first upload.
            texture->lockLeft = texture->lockTop = 0;
            texture->lockWidth = texture->width;
            texture->lockHeight = texture->height;
            texture->blank = false;
        }
        glBindTexture(GL_TEXTURE_2D, texture->handle);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, texture->width);
        glTexSubImage2D(GL_TEXTURE_2D, 0, texture->lockLeft, texture->lockTop, texture->lockWidth,
                        texture->lockHeight, pixelFormat, pixelType,
                        texture->pixels.data() +
                            static_cast<std::size_t>(texture->lockTop) * texture->width +
                            texture->lockLeft);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    if (!texture->pixelsCached) {
        texture->pixels.clear();
    }
}
