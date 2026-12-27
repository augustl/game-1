#include "render.hpp"
#include <GLES3/gl3.h>
#include <emscripten/html5_webgl.h>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
GLuint shader(GLenum type, const char *source, const char *name) {
    auto id = glCreateShader(type);
    glShaderSource(id, 1, &source, nullptr);
    glCompileShader(id);
    GLint ok{};
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        std::array<char, 2048> log{};
        glGetShaderInfoLog(id, int(log.size()), nullptr, log.data());
        throw std::runtime_error(std::string(name) + " " + log.data());
    }
    return id;
}

GLuint program(const char *vertex, const char *fragment, const char *name) {
    auto id = glCreateProgram();
    for (auto stage : {shader(GL_VERTEX_SHADER, vertex, name), shader(GL_FRAGMENT_SHADER, fragment, name)}) {
        glAttachShader(id, stage);
        glDeleteShader(stage);
    }
    glLinkProgram(id);
    GLint ok{};
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        std::array<char, 2048> log{};
        glGetProgramInfoLog(id, int(log.size()), nullptr, log.data());
        throw std::runtime_error(std::string(name) + " " + log.data());
    }
    return id;
}

void bindTexture(unsigned unit, Texture *t) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, t->texture);
}
} // namespace

void openDevice(Display *d, WindowMode) {
    check(SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES));
    check(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3));
    check(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0));
    check(SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0));
    d->window = SDL_CreateWindow("Dock & Stock", 1280, 720, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    check(d->window);
    d->context = SDL_GL_CreateContext(d->window);
    check(d->context);
    auto context = emscripten_webgl_get_current_context();
    if (!emscripten_webgl_enable_extension(context, "EXT_color_buffer_float") &&
        !emscripten_webgl_enable_extension(context, "EXT_color_buffer_half_float"))
        throw std::runtime_error("This device cannot draw WebGL 2 floating-point textures.");

    glDisable(GL_DITHER);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glGenBuffers(1, &d->uniforms);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, d->uniforms);
    glGenBuffers(1, &d->vertices);
    glBindBuffer(GL_ARRAY_BUFFER, d->vertices);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(SDL_Vertex), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(SDL_Vertex),
                          reinterpret_cast<void *>(offsetof(SDL_Vertex, color)));
    d->triangles = program(R"(#version 300 es
        layout(location=0) in vec2 point;
        layout(location=1) in vec4 tint;
        uniform vec2 scale;
        out vec4 rgba;
        void main() {
            gl_Position = vec4(point * scale - sign(scale), 0., 1.);
            rgba = tint;
        })", R"(#version 300 es
        precision highp float;
        in vec4 rgba;
        out vec4 color;
        void main() { color = rgba; })", "Instruments");
    d->interiorReady = true; // SDL GPU alone needs a warm-up draw.
}

void closeDevice(Display *d) {
    if (d->context) {
        glDeleteProgram(d->triangles);
        glDeleteBuffers(1, &d->vertices);
        glDeleteBuffers(1, &d->uniforms);
        SDL_GL_DestroyContext(d->context);
    }
    if (d->window) SDL_DestroyWindow(d->window);
}

void outputSize(Display *d, int *w, int *h) {
    check(SDL_GetWindowSizeInPixels(d->window, w, h));
    d->width = *w;
    d->height = *h;
}

static void releaseTexture(Texture *t) {
    glDeleteFramebuffers(1, &t->framebuffer);
    glDeleteTextures(1, &t->texture);
}

Texture *texture(Display *, int w, int h, SDL_PixelFormat format, SDL_TextureAccess access) {
    auto t = std::make_unique<Texture>(Texture{w, h, format});
    glGenTextures(1, &t->texture);
    bindTexture(0, t.get());
    glTexStorage2D(GL_TEXTURE_2D, 1, format == SDL_PIXELFORMAT_RGBA64_FLOAT ? GL_RGBA16F : GL_RGBA8, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (access == SDL_TEXTUREACCESS_TARGET) {
        glGenFramebuffers(1, &t->framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, t->framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->texture, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            releaseTexture(t.get());
            throw std::runtime_error("Could not create WebGL 2 render target.");
        }
    }
    return t.release(); // Display owns the texture until destroy().
}

void destroy(Texture **t) {
    if (!*t) return;
    std::unique_ptr<Texture> owned(*t);
    *t = nullptr;
    releaseTexture(owned.get());
}

void upload(Texture *t, const SDL_Color *pixels) {
    bindTexture(0, t);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, t->w, t->h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

void load(Display *, Pass *p, const char *path, std::initializer_list<TextureBinding> textures) {
    std::unique_ptr<void, decltype(&SDL_free)> source(SDL_LoadFile(path, nullptr), SDL_free);
    check(bool(source));
    p->program = program(R"(#version 300 es
        void main() {
            vec2 p = vec2(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1.);
            gl_Position = vec4(p, 0., 1.);
        })", static_cast<const char *>(source.get()), path);
    glUseProgram(p->program);
    for (auto binding : textures) {
        p->samplers.push_back(binding.texture);
        glUniform1i(glGetUniformLocation(p->program, binding.name), p->samplers.size());
    }
}

void release(Display *, Pass *p) {
    if (p->program) glDeleteProgram(p->program);
}

void drawPass(Display *d, const Pass &p, Texture *source, Texture *target,
              const void *uniforms, unsigned bytes, bool) {
    glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
    glViewport(0, 0, target->w, target->h);
    glUseProgram(p.program);
    // Each pass has one std140 block. WebGL assigns it binding zero by default.
    glBindBuffer(GL_UNIFORM_BUFFER, d->uniforms);
    glBufferData(GL_UNIFORM_BUFFER, bytes, uniforms, GL_STREAM_DRAW);
    bindTexture(0, source);
    for (size_t i = 0; i < p.samplers.size(); ++i) bindTexture(i + 1, p.samplers[i]);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

// Row zero is the top of every game texture. Only flip Y at the canvas.
void geometry(Display *d, Texture *target, std::span<const SDL_Vertex> vertices) {
    int w = target ? target->w : d->width, h = target ? target->h : d->height;
    glBindFramebuffer(GL_FRAMEBUFFER, target ? target->framebuffer : 0);
    glViewport(0, 0, w, h);
    if (target) glClear(GL_COLOR_BUFFER_BIT);
    if (vertices.empty()) return;
    glUseProgram(d->triangles);
    glUniform2f(glGetUniformLocation(d->triangles, "scale"), 2.f/w, (target ? 2.f : -2.f)/h);
    glEnable(GL_BLEND);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBufferData(GL_ARRAY_BUFFER, vertices.size_bytes(), vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, vertices.size());
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisable(GL_BLEND);
}

void copyScene(Display *d, Texture *scene, const SDL_FRect *source, const SDL_FRect *dest) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, scene->framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    if (source && dest) {
        glBlitFramebuffer(source->x, source->y, source->x + source->w, source->y + source->h,
                          dest->x, d->height - dest->y, dest->x + dest->w, d->height - dest->y - dest->h,
                          GL_COLOR_BUFFER_BIT, GL_LINEAR);
    } else {
        glBlitFramebuffer(0, 0, scene->w, scene->h, 0, d->height, d->width, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
}

static void crosshairBar(std::span<SDL_Vertex, 6> vertices, float l, float t, float r, float b) {
    SDL_FColor red{1, 62.f/255, 37.f/255, 215.f/255};
    SDL_Vertex a{{l,t},red,{}}, c{{r,t},red,{}}, e{{l,b},red,{}}, f{{r,b},red,{}};
    vertices[0] = a;
    vertices[1] = vertices[4] = c;
    vertices[2] = vertices[3] = e;
    vertices[5] = f;
}

void crosshair(Display *d, SDL_FRect dest, float k) {
    float x = dest.x + dest.w/2, y = dest.y + dest.h/2;
    std::array<SDL_Vertex, 12> lines{};
    crosshairBar(std::span(lines).first<6>(), dest.x + 9*k, y, dest.x + dest.w - 9*k, y+1);
    crosshairBar(std::span(lines).last<6>(), x, y-6*k, x+1, y+6*k);
    geometry(d, nullptr, lines);
}

void present(Display *d, const char *) {
    check(SDL_GL_SwapWindow(d->window));
}
