#pragma once
#include "prepare.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstddef>
#include <vector>

constexpr int practicePixels = 1600 * 900;

inline float panelScale(int w, int h) {
    return std::min(w / 1180.f, h / 720.f);
}

struct Display {
    SDL_Window *window{};
    SDL_Cursor *arrow{}, *glove{};
    SDL_GPUDevice *gpu{};
    SDL_Renderer *renderer{};
    SDL_Texture *faces{}, *film{}, *feeds{}, *freightCam{}, *aisleCam{};
    SDL_GPUShader *washShader{};
    SDL_GPURenderState *wash{};
    std::shared_ptr<const Coating> uploaded{};
    bool filmReady{};
    SDL_Texture *atmosphere{}, *noise{};
    SDL_GPUSampler *skySampler{};
    SDL_Texture *heights{}, *detail{}, *scene{};
    SDL_GPUShader *heightShader{};
    SDL_GPURenderState *bake{};
    Vec mapCentre{}, detailCentre{};
    double mapWidth{};
    SDL_GPUShader *dustShader{};
    SDL_GPURenderState *dust{};
    SDL_GPUShader *weatherShader{};
    SDL_GPURenderState *weather{};
    SDL_GPUShader *bayShader{}, *feedShader{};
    SDL_GPURenderState *warehouse{}, *cameras{};
    SDL_GPUShader *cabinShader{}, *terrainShader{}, *deckShader{};
    SDL_GPURenderState *cabin{}, *terrain{}, *deckView{};
    SDL_Texture *layer{};
    std::vector<std::byte> cabinInputs;
    std::vector<SDL_Vertex> cabinFaces;
    bool interiorReady{};
    SDL_GPUShader *shader{}, *chaseShader{}, *interiorShader{};
    SDL_GPURenderState *world{}, *chase{}, *interior{};
    ~Display();
    Display() = default;
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;
};
enum class Screen { Play, Title, Pause, Help };
struct Overlay {
    Screen screen{};
    bool dev{}, scrubbing{}, unfocused{};
    View camera{};
    Switch knob{Switch::None};
    Switch heldButton{Switch::None};
    float detentMotion{};
    bool stepped{};
    Uint64 lookStart{};
    float lookMotion{};
    Uint8 drag{}; // The mouse button that owns the current drag, or zero.
    int selection{}, pressed{-1};
};

enum class WindowMode { Play, Capture, Benchmark };
enum class LoadStage { Displays, Landscape, Vehicles, Depot, World, Audio, FirstFrame };
bool open(Display &d, WindowMode mode);
bool loading(Display &d, LoadStage stage, const char *capture = nullptr);
void openCursors(Display &d);
void render(Display &d, const Scene &frame, Overlay ui, const char *capture = nullptr);
void check(bool ok);
