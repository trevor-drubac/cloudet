/* A stand-in for nhc.exe: a Windows 95 style program that uses the same API
 * calls the game does, to test the runtime without any game file.  It logs
 * "ok <name>" / "FAIL <name>" and draws a moving test picture.
 * Built with i686-w64-mingw32-gcc and no C library start-up. */
#define DIRECTDRAW_VERSION 0x0200
#define DIRECTSOUND_VERSION 0x0300
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>

__declspec(dllimport) int __stdcall SmackTest(const int *v, int n, int (__stdcall *cb)(int));

static int fails;
static void check(const char *name, int ok)
{
    char b[200];
    wsprintfA(b, "%s %s", ok ? "ok  " : "FAIL", name);
    OutputDebugStringA(b);
    if (!ok) fails++;
}

static volatile int ticks, clicks, chars, active, keys, click_x, click_y, last_char;
static void CALLBACK on_timer(UINT id, UINT m, DWORD_PTR u, DWORD_PTR a, DWORD_PTR b) { (void)id; (void)m; (void)a; (void)b; ticks += (int)u; }
static DWORD WINAPI loader(void *p) { *(int *)p = 1234; return 0; }
static int __stdcall twice(int v) { return 2 * v; }

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ACTIVATEAPP: active = (int)wp; return 0;
    case WM_LBUTTONDOWN: clicks++; click_x = LOWORD(lp); click_y = HIWORD(lp); return 0;
    case WM_CHAR: chars++; last_char = (int)wp; return 0;
    case WM_KEYDOWN: keys++; return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static unsigned rnd = 1;
static unsigned rand32(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 16; }

static void test_cpu(void)
{
    /* enough different code for a compiler to produce: 64-bit, division, floating point, shifts, tables */
    unsigned long long h = 14695981039346656037ull;
    volatile double x = 1.5;
    int i;
    for (i = 0; i < 1000; i++) {
        h = (h ^ (rand32() & 255)) * 1099511628211ull;
        x = x * 1.0009765625 + 1.0 / (i + 1);
        if (i % 7 == 3) h += (unsigned)(int)(x * 100.0);
        h = h << (i & 7) | h >> (64 - (i & 7) - (i % 8 == 0));
    }
    char b[80];
    wsprintfA(b, "cpu hash %08x%08x x*1000 %d", (unsigned)(h >> 32), (unsigned)h, (int)(x * 1000));
    OutputDebugStringA(b);
    check("cpu hash", (unsigned)(h >> 32) == EXPECT_HI && (unsigned)h == EXPECT_LO);
}

static void test_files(void)
{
    static const char data[] = "The quick brown clay fox";
    char b[64];
    DWORD n = 0;
    HANDLE h = CreateFileA("C:\\NEVERHOOD\\test.tmp", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    check("create file", h != INVALID_HANDLE_VALUE);
    WriteFile(h, data, sizeof data, &n, NULL);
    check("write file", n == sizeof data);
    check("seek", SetFilePointer(h, 4, NULL, FILE_BEGIN) == 4);
    n = 0;
    ReadFile(h, b, 5, &n, NULL);
    b[5] = 0;
    check("read file", n == 5 && b[0] == 'q' && b[4] == 'k');
    CloseHandle(h);
    h = CreateFileA("d:\\data\\a.blb", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);   /* on disc as DATA/A.BLB */
    check("open CD file in any case", h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    check("missing file", CreateFileA("D:\\DATA\\NOPE.BLB", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == 2);
    WIN32_FIND_DATAA fd;
    int count = 0;
    h = FindFirstFileA("D:\\DATA\\*.BLB", &fd);
    if (h != INVALID_HANDLE_VALUE) { do count++; while (FindNextFileA(h, &fd)); FindClose(h); }
    check("find files", count == 3);
}

static void test_registry(void)
{
    HKEY k;
    DWORD disp, n = 64, type, runs = 0;
    char b[64];
    LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\DreamWorks Interactive\\Neverhood", 0, KEY_READ, &k);
    check("open game key", r == 0);
    r = RegQueryValueExA(k, "Data Drive", NULL, &type, (BYTE *)b, &n);
    check("data drive", r == 0 && type == REG_SZ && b[0] == 'D');
    RegCloseKey(k);
    RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Test", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp);
    n = 4;
    RegQueryValueExA(k, "Runs", NULL, &type, (BYTE *)&runs, &n);
    runs++;
    check("save value", RegSetValueExA(k, "Runs", 0, REG_DWORD, (BYTE *)&runs, 4) == 0);
    RegCloseKey(k);
    wsprintfA(b, "runs so far: %u", runs);
    OutputDebugStringA(b);
}

void __stdcall start(void)
{
    WNDCLASSA wc;
    IDirectDraw *dd;
    IDirectDrawSurface *front, *back, *sprite;
    IDirectDrawPalette *pal;
    IDirectSound *ds;
    IDirectSoundBuffer *sb;
    DDSURFACEDESC sd;
    DDSCAPS caps;
    DDCOLORKEY key = { 0, 0 };
    PALETTEENTRY pe[256];
    MSG msg;
    int i, x, y, frame = 0, v[8], loaded = 0;
    DWORD t0, tid;

    test_cpu();
    test_files();
    test_registry();
    for (i = 0; i < 8; i++) v[i] = i;
    check("dll call with callback", SmackTest(v, 8, twice) == 56);
    CloseHandle(CreateThread(NULL, 0, loader, &loaded, 0, &tid));
    check("loader thread", loaded == 1234);

    ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc = proc;
    wc.lpszClassName = "Test";
    RegisterClassA(&wc);
    HWND h = CreateWindowExA(8, "Test", "Test", WS_POPUP, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    ShowWindow(h, SW_SHOW);

    check("DirectDrawCreate", DirectDrawCreate(NULL, &dd, NULL) == DD_OK);
    IDirectDraw_SetCooperativeLevel(dd, h, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    IDirectDraw_SetDisplayMode(dd, 640, 480, 8);
    ZeroMemory(&sd, sizeof sd);
    sd.dwSize = sizeof sd;
    sd.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    sd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    sd.dwBackBufferCount = 1;
    check("primary surface", IDirectDraw_CreateSurface(dd, &sd, &front, NULL) == DD_OK);
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    IDirectDrawSurface_GetAttachedSurface(front, &caps, &back);
    for (i = 0; i < 256; i++) { pe[i].peRed = (BYTE)i; pe[i].peGreen = (BYTE)(i < 128 ? 2 * i : 510 - 2 * i); pe[i].peBlue = (BYTE)(255 - i); pe[i].peFlags = 0; }
    pe[1].peRed = 255; pe[1].peGreen = 0; pe[1].peBlue = 0;
    IDirectDraw_CreatePalette(dd, DDPCAPS_8BIT | DDPCAPS_ALLOW256, pe, &pal, NULL);
    IDirectDrawSurface_SetPalette(front, pal);
    ZeroMemory(&sd, sizeof sd);
    sd.dwSize = sizeof sd;
    sd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    sd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    sd.dwWidth = sd.dwHeight = 64;
    IDirectDraw_CreateSurface(dd, &sd, &sprite, NULL);
    IDirectDrawSurface_SetColorKey(sprite, DDCKEY_SRCBLT, &key);
    check("lock sprite", IDirectDrawSurface_Lock(sprite, NULL, &sd, DDLOCK_WAIT, NULL) == DD_OK);
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++)
        ((BYTE *)sd.lpSurface)[y * sd.lPitch + x] = (BYTE)((x - 32) * (x - 32) + (y - 32) * (y - 32) < 900 ? 1 : 0);
    IDirectDrawSurface_Unlock(sprite, NULL);

    if (DirectSoundCreate(NULL, &ds, NULL) == DS_OK) {
        WAVEFORMATEX wf = { WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0 };
        DSBUFFERDESC bd;
        void *p1, *p2;
        DWORD n1, n2, p, w;
        ZeroMemory(&bd, sizeof bd);
        bd.dwSize = 20;
        bd.dwBufferBytes = 22050;
        bd.lpwfxFormat = &wf;
        IDirectSound_CreateSoundBuffer(ds, &bd, &sb, NULL);
        IDirectSoundBuffer_Lock(sb, 0, 22050, &p1, &n1, &p2, &n2, 0);
        for (i = 0; i < (int)n1 / 2; i++) ((short *)p1)[i] = (short)((i / 25) & 1 ? 4000 : -4000);
        IDirectSoundBuffer_Unlock(sb, p1, n1, p2, n2);
        IDirectSoundBuffer_Play(sb, 0, 0, DSBPLAY_LOOPING);
        t0 = timeGetTime();
        while (timeGetTime() - t0 < 200) Sleep(10);
        IDirectSoundBuffer_GetCurrentPosition(sb, &p, &w);
        check("sound plays", p > 0);
        IDirectSoundBuffer_Stop(sb);
    } else check("DirectSoundCreate", 0);

    timeSetEvent(20, 0, on_timer, 1, TIME_PERIODIC);
    t0 = timeGetTime();
    for (;;) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        /* a full-screen software effect: about what movie decoding costs */
        IDirectDrawSurface_Lock(back, NULL, &sd, DDLOCK_WAIT, NULL);
        for (y = 0; y < 480; y++) {
            BYTE *d = (BYTE *)sd.lpSurface + y * sd.lPitch;
            for (x = 0; x < 640; x++) d[x] = (BYTE)(2 + (((x + frame) ^ y) & 0xf8) % 250);
        }
        IDirectDrawSurface_Unlock(back, NULL);
        IDirectDrawSurface_BltFast(back, (DWORD)(clicks ? click_x - 32 : 288), (DWORD)(clicks ? click_y - 32 : 208), sprite, NULL, DDBLTFAST_SRCCOLORKEY);
        IDirectDrawSurface_Flip(front, NULL, DDFLIP_WAIT);
        frame++;
        if (timeGetTime() - t0 > RUN_MS) break;
    }
    {
        char b[160];
        wsprintfA(b, "frames %d in %d ms, timer ticks %d, clicks %d at %d,%d, keys %d, chars %d (last %d), active %d",
                  frame, timeGetTime() - t0, ticks, clicks, click_x, click_y, keys, chars, last_char, active);
        OutputDebugStringA(b);
        check("timer", ticks > 20);
    }
done:
    OutputDebugStringA(fails ? "RESULT: FAILED" : "RESULT: all passed");
    ExitProcess((UINT)fails);
}

void *memset(void *d, int c, size_t n) { volatile char *p = d; while (n--) *p++ = (char)c; return d; }
