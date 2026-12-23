#pragma once
#include "render.hpp"
#include <vector>
// Active glass in the cab's 1280 by 720 instrument layout.
inline constexpr SDL_FRect forkScreen{96, 290, 288, 324};
std::vector<SDL_Vertex> prepareHud(const Scene &, Overlay, int, int);
