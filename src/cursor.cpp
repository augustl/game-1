#include "render.hpp"
#include <memory>
#include <span>
#include <string_view>

// Keep the artwork in logical pixels. SDL composites the cursor separately
// so the pointer stays responsive while a frame is rendering.
static constexpr std::string_view arrow[]{
    "##",
    "###",
    "#WW#",
    "#WWW#",
    "#WWWW#",
    "#WWWWW#",
    "#WWWWWW#",
    "#WWWWWWW#",
    "#WWWWWWWW#",
    "#WWWWWWWWW#",
    "#WWWWWWWWWW#",
    "#WWWWWWWWWWW#",
    "#WWWWWWWWWWWW#",
    "#WWWWWSSSSSSSS#",
    "#WWWWSS#########",
    "#WWWS#OO#",
    "#WWS##OOO#",
    "#WS# #YOO#",
    "#S#   #YOO#",
    "##    #YOO#",
    "#      #YO#",
    "       ###",
};

static constexpr std::string_view glove[]{
    "       ####",
    "      #WWWS#",
    "      #WWWS#",
    "      #WWWS#",
    "      #SSSS#",
    "      #WWWS#",
    "      #WWWS#",
    "      #WWWS####",
    "      #WWWS#WWS###",
    "      #WWWS#WWS#WS##",
    "  ### #WWWS#WWS#WS#S#",
    " #WWS##WWWS#WWS#WS#S#",
    " #WWW#WWWWWSSWSSSS#S#",
    "  #WSWWWWWWWWWWWWSSS#",
    "  #SWWWWWWWWWWWWWSSS#",
    "   #WWWWWWSSSSSWWSSS#",
    "    #WWWWW#####WWSS#",
    "    #SWWWWSSSSSWWSS#",
    "     #SWWWWWWWWWSS#",
    "      #SSSSSSSSSS#",
    "      ############",
    "      #YOOOOOOOOO#",
    "      #YOOOWWWOOO#",
    "      #YOOOOOOOOO#",
    "      ############",
};

static SDL_Cursor *makeCursor(std::span<const std::string_view> rows, int tip) {
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    Surface image(SDL_CreateSurface(24,26,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
    check(bool(image));
    for (size_t y = 0; y < rows.size(); ++y) {
        for (size_t x = 0; x < rows[y].size(); ++x) {
            SDL_Color c;
            switch (rows[y][x]) {
            case '#': c = {12,22,29,255}; break;
            case 'W': c = {255,252,234,255}; break;
            case 'S': c = {161,185,188,255}; break;
            case 'O': c = {255,119,34,255}; break;
            case 'Y': c = {255,204,90,255}; break;
            default: continue;
            }
            check(SDL_WriteSurfacePixel(image.get(),int(x),int(y),c.r,c.g,c.b,c.a));
        }
    }
    Surface retina(SDL_ScaleSurface(image.get(),48,52,SDL_SCALEMODE_NEAREST),SDL_DestroySurface);
    check(bool(retina));
    check(SDL_AddSurfaceAlternateImage(image.get(),retina.get()));
    return SDL_CreateColorCursor(image.get(),tip,0);
}

void openCursors(Display *d) {
    d->arrow = makeCursor(arrow,0);
    d->glove = makeCursor(glove,8);
}
