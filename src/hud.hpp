#pragma once
#include "render.hpp"
#include <vector>
// Supersample the 1280 by 720 sheet so small labels survive projection.
inline constexpr int faceScale = 2;
std::vector<SDL_Vertex> instrumentFaces(const Scene &, bool gear);
inline constexpr SDL_FRect forkScreen{96, 290, 288, 324};
std::vector<SDL_Vertex> prepareHud(const Scene &, Overlay, int, int);
