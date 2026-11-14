#include <SDL2/SDL.h>
#include <stdio.h>
int main(void) {
    SDL_version v;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_GetVersion(&v);
    printf("SDL %d.%d.%d\n", v.major, v.minor, v.patch);
    SDL_Quit();
    return 0;
}
