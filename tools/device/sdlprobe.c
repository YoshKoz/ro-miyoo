/* sdlprobe.c — the smallest runtime proof the startup gate asks for.
 *
 * It reports what SDL was built with (version, available video drivers), which
 * driver it actually opened, and whether one texture upload + present reached the
 * renderer. A driver *list* is not a working video path, so the gate only accepts
 * this probe if the opened driver is the pinned Miyoo backend and a frame reached
 * present. Exit codes name the first failing step; the caller keeps the log. Output is
 * flushed at exit, and this probe always exits on its own (no kill), so no setvbuf is needed.
 *
 * Build (same SDK as the game):
 *   arm-linux-gnueabihf-gcc -std=c99 -O2 tools/device/sdlprobe.c \
 *     -I$SDLC/install/include $SDLC/install/lib/libSDL2.a ... -o <pkg>/sdlprobe
 * Usage:
 *   sdlprobe            list drivers, open the backend, upload and present one frame
 *   sdlprobe --list     list drivers only (no SDL_Init, no window)
 */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

enum { EXIT_INIT = 2, EXIT_WINDOW = 3, EXIT_RENDERER = 4, EXIT_TEXTURE = 5, EXIT_FRAME = 6 };

int main(int argc, char **argv) {
    printf("SDLPROBE_V1\n");
    SDL_version v;
    SDL_GetVersion(&v);
    printf("probe version %d.%d.%d\n", v.major, v.minor, v.patch);

    int n = SDL_GetNumVideoDrivers();
    printf("probe drivers %d\n", n < 0 ? 0 : n);
    for (int i = 0; i < n; i++) printf("probe driver %d %s\n", i, SDL_GetVideoDriver(i));
    if (argc > 1 && strcmp(argv[1], "--list") == 0) return 0;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "probe init: %s\n", SDL_GetError());
        return EXIT_INIT;
    }
    const char *cur = SDL_GetCurrentVideoDriver();
    printf("probe current %s\n", cur ? cur : "none");

    SDL_Window *win = SDL_CreateWindow("ro probe", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320, 240, 0);
    if (!win) {
        fprintf(stderr, "probe window: %s\n", SDL_GetError());
        SDL_Quit();
        return EXIT_WINDOW;
    }
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) {
        fprintf(stderr, "probe renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return EXIT_RENDERER;
    }
    SDL_RendererInfo info;
    if (SDL_GetRendererInfo(ren, &info) == 0) printf("probe renderer %s\n", info.name);

    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, 320, 240);
    if (!tex) {
        fprintf(stderr, "probe texture: %s\n", SDL_GetError());
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return EXIT_TEXTURE;
    }
    static Uint16 pixels[320 * 240];
    for (size_t i = 0; i < sizeof pixels / sizeof pixels[0]; i++) pixels[i] = (Uint16)(0x0841 | (i & 0x1f));
    int frame_ok = SDL_UpdateTexture(tex, NULL, pixels, 320 * 2) == 0
                   && SDL_RenderClear(ren) == 0
                   && SDL_RenderCopy(ren, tex, NULL, NULL) == 0;
    if (frame_ok) SDL_RenderPresent(ren);
    printf("probe frame %d\n", frame_ok ? 1 : 0);
    printf("probe ok %d\n", frame_ok ? 1 : 0);

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    if (!frame_ok) {
        fprintf(stderr, "probe frame: %s\n", SDL_GetError());
        return EXIT_FRAME;
    }
    return 0;
}
