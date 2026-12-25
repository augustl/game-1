#pragma once
#include "prepare.hpp"
#include "graphics.hpp"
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
#ifdef __EMSCRIPTEN__
    SDL_GLContext context{};
    unsigned triangles{}, vertices{}, uniforms{};
    int width{}, height{};
#else
    SDL_GPUDevice *gpu{};
    SDL_Renderer *renderer{};
    SDL_GPUSampler *skySampler{};
#endif
    Texture *faces{}, *film{}, *feeds{}, *freightCam{}, *aisleCam{};
    Texture *atmosphere{}, *noise{}, *heights{}, *detail{}, *scene{}, *layer{};
    Pass bake, weather, dust, wash, warehouse, cameras, cabin, terrain, deckView, world, chase, interior;
    std::shared_ptr<const Coating> uploaded{};
    bool filmReady{};
    Vec mapCentre{}, detailCentre{};
    double mapWidth{};
    std::vector<std::byte> cabinInputs;
    std::vector<SDL_Vertex> cabinFaces;
    bool interiorReady{};
    ~Display();
    Display() = default;
    Display(const Display &) = delete;
    Display &operator=(const Display &) = delete;
};
enum class Screen { Play, Title, Pause, Help };
struct Overlay {
    Screen screen{};
    bool dev{}, scrubbing{}, unfocused{}, hideHud{};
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

enum class LoadStage { Displays, Landscape, Vehicles, Depot, World, Audio, FirstFrame };
bool open(Display &d, WindowMode mode);
bool loading(Display &d, LoadStage stage, const char *capture = nullptr);
void openCursors(Display &d);
void loadGraphics(Display &d, LoadStage stage);
void render(Display &d, const Scene &frame, Overlay ui, const char *capture = nullptr);
void check(bool ok);
