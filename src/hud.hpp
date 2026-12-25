#pragma once
#include "render.hpp"
#include <vector>
// Supersample the 1980 by 1080 sheet so small labels survive projection.
inline constexpr int faceScale = 2;
std::vector<SDL_Vertex> instrumentFaces(const Scene &);
inline constexpr SDL_FRect forkScreen{1666, 30, 288, 324};
std::vector<SDL_Vertex> prepareHud(const Scene &, Overlay, int, int);
std::vector<SDL_Vertex> loadingPanel(LoadStage stage, int width, int height);
