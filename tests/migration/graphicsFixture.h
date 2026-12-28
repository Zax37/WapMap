#pragma once
#include "hge_internal.h"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include <stdexcept>
#include <string>

// A hidden window supplies the OpenGL context; the tests draw to targets only.
class GraphicsFixture {
public:
    GraphicsFixture() {
        SDL_SetMainReady();
        if (!SDL_Init(SDL_INIT_VIDEO)) fail("SDL_Init");
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        window_ = SDL_CreateWindow("WapMap tests", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (!window_) fail("SDL_CreateWindow");
        context_ = SDL_GL_CreateContext(window_);
        if (!context_) fail("SDL_GL_CreateContext");
        std::string error;
        if (!CreateGraphicsDevice(error)) throw std::runtime_error(error);
    }
    ~GraphicsFixture() {
        DestroyGraphicsDevice();
        SDL_GL_DestroyContext(context_);
        SDL_DestroyWindow(window_);
        SDL_Quit();
    }
    GraphicsFixture(const GraphicsFixture&) = delete;
    GraphicsFixture& operator=(const GraphicsFixture&) = delete;

private:
    [[noreturn]] static void fail(const char* action) {
        throw std::runtime_error(std::string(action) + ": " + SDL_GetError());
    }
    SDL_Window* window_{};
    SDL_GLContext context_{};
};
