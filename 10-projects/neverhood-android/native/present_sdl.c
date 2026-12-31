/* Presentation on an SDL renderer (OpenGL ES on Android), in place of the
 * upstream Direct3D 9 one: palette -> RGB, whole-number enlargement with sharp
 * pixels, then a smooth fit to the screen at 4:3. */
#include <windows.h>
#include <SDL.h>
#include "rt.h"

extern SDL_Window *shim_window;
int opt_fullscreen = 1;
static SDL_Renderer *ren;
static SDL_Texture *tex, *big;
static int big_k;

void settings_load(void) {}
int present_menu_command(int id) { (void)id; return 0; }
void present_fps(double fps) { (void)fps; }
void present_set_fullscreen(int on)
{
    opt_fullscreen = on;
    SDL_SetWindowFullscreen(shim_window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

int present_init(HWND h)
{
    (void)h;
    if (!shim_window) rt_fatal("cannot create the window: %s", SDL_GetError());
    ren = SDL_CreateRenderer(shim_window, -1, 0);
    if (!ren) rt_fatal("cannot create the renderer: %s", SDL_GetError());
    SDL_RendererInfo i;
    if (!SDL_GetRendererInfo(ren, &i)) rt_log("renderer %s\n", i.name);
    return 1;
}

void present_dest_rect(int cw, int ch, int *dx, int *dy, int *dw, int *dh)
{
    int w = cw, h = cw * 3 / 4;
    if (h > ch) { h = ch; w = ch * 4 / 3; }
    *dw = w; *dh = h;
    *dx = (cw - w) / 2; *dy = (ch - h) / 2;
}

int present_rgb(const u8 *pix, const u32 *pal)
{
    int ow, oh;
    SDL_Rect d;
    void *dst;
    int pitch;
    if (SDL_GetRendererOutputSize(ren, &ow, &oh)) return 1;
    present_dest_rect(ow, oh, &d.x, &d.y, &d.w, &d.h);
    if (!tex) {
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, 640, 480);
        if (!tex) return 1;
        SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
    }
    /* a DirectDraw palette entry is 00BBGGRR, ABGR8888 with alpha added */
    if (SDL_LockTexture(tex, NULL, &dst, &pitch)) return 1;
    for (int y = 0; y < 480; y++) {
        u32 *o = (u32 *)((u8 *)dst + y * pitch);
        for (int x = 0; x < 640; x++) o[x] = pal[pix[y * 640 + x]] | 0xff000000u;
    }
    SDL_UnlockTexture(tex);

    int k = (d.h + 479) / 480;
    if (k < 1) k = 1;
    if (k > 4) k = 4;
    if (k != big_k) {
        if (big) SDL_DestroyTexture(big);
        big = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, 640 * k, 480 * k);
        if (big) SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear);
        big_k = k;
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    if (big && !SDL_SetRenderTarget(ren, big)) {
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_SetRenderTarget(ren, NULL);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, big, NULL, &d);
    } else {
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, &d);
    }
    SDL_RenderPresent(ren);
    return 1;
}

/* test runs (NH_SHOTOUT): what is on the screen, as a BMP */
void present_shot(const char *path)
{
    int w, h;
    char p[1024];
    snprintf(p, sizeof p, "%s", path);
    for (char *c = p; *c; c++) if (*c == '\\') *c = '/';
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s && !SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch)) SDL_SaveBMP(s, p);
    SDL_FreeSurface(s);
}
