/* Win32 calls of the upstream PC runtime on POSIX + SDL2 (see shim/windows.h). */
#include <windows.h>
#undef fopen
#undef exit
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <SDL.h>
#ifdef __ANDROID__
#include <SDL_system.h>
#endif

SDL_Window *shim_window;
static DWORD last_error;
DWORD GetLastError(void) { return last_error; }

__attribute__((constructor)) static void hints(void)
{
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");   /* Back = Esc */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
}

/* ---------------- memory, process, time ---------------- */
void *VirtualAlloc(void *addr, size_t size, DWORD type, DWORD prot)
{
    (void)type; (void)prot;
    if (addr) return addr;     /* a commit inside the reservation: already usable */
    /* everything is readable and writable from the start; the kernel backs
       pages when they are touched.  The tail keeps accesses that straddle the
       4 GB end inside the mapping. */
    void *p = mmap(NULL, size + 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}
void *AddVectoredExceptionHandler(ULONG_PTR first, PVECTORED_EXCEPTION_HANDLER h) { (void)first; (void)h; return NULL; }
HMODULE GetModuleHandleA(LPCSTR name) { (void)name; return NULL; }
UINT SetErrorMode(UINT mode) { (void)mode; return 0; }

/* the folder for the log, saves and game\ : the app's own external files folder */
DWORD GetModuleFileNameA(HMODULE m, LPSTR out, DWORD n)
{
    (void)m;
    const char *d = getenv("NH_HOME");
#ifdef __ANDROID__
    if (!d) d = SDL_AndroidGetExternalStoragePath();
    if (!d) d = SDL_AndroidGetInternalStoragePath();
#endif
    snprintf(out, n, "%s\\neverhood", d ? d : ".");
    return (DWORD)strlen(out);
}

/* the game quits from the middle of its code while the audio thread runs:
   leave without the C++ and library clean-up that would pull data from under it */
void shim_exit(int code)
{
    fflush(NULL);
    _exit(code);
}

void Sleep(DWORD ms) { SDL_Delay(ms); }
static uint64_t mono_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}
DWORD timeGetTime(void) { return (DWORD)(mono_ns() / 1000000u); }
BOOL QueryPerformanceFrequency(LARGE_INTEGER *v) { v->QuadPart = 1000000000; return 1; }
BOOL QueryPerformanceCounter(LARGE_INTEGER *v) { v->QuadPart = (int64_t)mono_ns(); return 1; }

/* ---------------- paths and files ---------------- */
/* DOS path -> existing path in any case; parts that do not exist are kept as given */
static void host_path(const char *in, char *out, size_t n)
{
    size_t o = 0;
    const char *p = in;
    out[0] = 0;
    if (*p == '\\' || *p == '/') { snprintf(out, n, "/"); o = 1; }
    while (*p) {
        while (*p == '\\' || *p == '/') p++;
        size_t l = strcspn(p, "\\/");
        if (!l) break;
        if (o + l + 2 > n) return;
        size_t start = o;
        if (o && out[o - 1] != '/') out[o++] = '/';
        size_t name = o;
        memcpy(out + o, p, l);
        out[o += l] = 0;
        if (access(out, F_OK) != 0) {
            char dir[PATH_MAX];
            snprintf(dir, sizeof dir, "%.*s", (int)name, out);
            DIR *d = opendir(start ? dir : ".");
            if (d) {
                struct dirent *e;
                while ((e = readdir(d)))
                    if (strlen(e->d_name) == l && !strncasecmp(e->d_name, p, l)) { memcpy(out + name, e->d_name, l); break; }
                closedir(d);
            }
        }
        p += l;
    }
}

FILE *shim_fopen(const char *path, const char *mode)
{
    char p[PATH_MAX];
    host_path(path, p, sizeof p);
    return fopen(p, mode);
}

#define H_FD(h) ((int)((intptr_t)(h) - 1))
HANDLE CreateFileA(LPCSTR name, DWORD access_, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE templ)
{
    (void)share; (void)sec; (void)flags; (void)templ;
    char p[PATH_MAX];
    host_path(name, p, sizeof p);
    int wr = (access_ & 0x40000000u) != 0, rd = (access_ & 0x80000000u) != 0;
    int fl = (wr ? (rd ? O_RDWR : O_WRONLY) : O_RDONLY) | O_CLOEXEC;
    switch (disp) {
    case 1: fl |= O_CREAT | O_EXCL; break;
    case 2: fl |= O_CREAT | O_TRUNC; break;
    case 4: fl |= O_CREAT; break;
    case 5: fl |= O_TRUNC; break;
    }
    int fd = open(p, fl, 0644);
    struct stat st;
    if (fd >= 0 && fstat(fd, &st) == 0 && S_ISDIR(st.st_mode)) { close(fd); fd = -1; errno = EACCES; }
    if (fd < 0) {
        last_error = errno == ENOENT ? ERROR_FILE_NOT_FOUND : errno == ENOTDIR ? 3 : errno == EEXIST ? ERROR_FILE_EXISTS : 5;
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)(intptr_t)(fd + 1);
}

BOOL ReadFile(HANDLE h, void *buf, DWORD n, DWORD *got, void *ov)
{
    (void)ov;
    DWORD o = 0;
    while (o < n) {
        ssize_t k = read(H_FD(h), (char *)buf + o, n - o);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) { last_error = 30; *got = o; return 0; }
        if (!k) break;
        o += (DWORD)k;
    }
    *got = o;
    return 1;
}

BOOL WriteFile(HANDLE h, const void *buf, DWORD n, DWORD *put, void *ov)
{
    (void)ov;
    DWORD o = 0;
    while (o < n) {
        ssize_t k = write(H_FD(h), (const char *)buf + o, n - o);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { last_error = 29; *put = o; return 0; }
        o += (DWORD)k;
    }
    *put = o;
    return 1;
}

DWORD SetFilePointer(HANDLE h, LONG lo, LONG *hi, DWORD whence)
{
    off_t off = hi ? (off_t)((uint64_t)(uint32_t)*hi << 32 | (uint32_t)lo) : (off_t)lo;
    off_t r = lseek(H_FD(h), off, whence == 1 ? SEEK_CUR : whence == 2 ? SEEK_END : SEEK_SET);
    if (r < 0) { last_error = 131; return INVALID_SET_FILE_POINTER; }
    last_error = 0;
    if (hi) *hi = (LONG)((uint64_t)r >> 32);
    return (DWORD)r;
}
BOOL CloseHandle(HANDLE h) { return close(H_FD(h)) == 0; }

BOOL CreateDirectoryA(LPCSTR path, void *sec)
{
    (void)sec;
    char p[PATH_MAX];
    host_path(path, p, sizeof p);
    return mkdir(p, 0755) == 0;
}

typedef struct { DIR *d; char dir[PATH_MAX], pat[260]; } Find;

static int wild(const char *p, const char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            while (*p == '*') p++;
            if (!*p) return 1;
            for (; *s; s++) if (wild(p, s)) return 1;
            return wild(p, s);
        }
        if (!*s || (*p != '?' && toupper((unsigned char)*p) != toupper((unsigned char)*s))) return 0;
    }
    return !*s;
}

static void unix_to_ft(int64_t t, FILETIME *ft)
{
    uint64_t v = (uint64_t)(t + 11644473600ll) * 10000000u;
    ft->dwLowDateTime = (DWORD)v;
    ft->dwHighDateTime = (DWORD)(v >> 32);
}

BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *fd)
{
    Find *f = h;
    struct dirent *e;
    while ((e = readdir(f->d))) {
        char full[PATH_MAX + 300];
        struct stat st;
        if (strlen(e->d_name) >= sizeof fd->cFileName || !wild(f->pat, e->d_name)) continue;
        snprintf(full, sizeof full, "%s/%s", f->dir, e->d_name);
        if (stat(full, &st)) continue;
        memset(fd, 0, sizeof *fd);
        fd->dwFileAttributes = S_ISDIR(st.st_mode) ? 0x10 : 0x20;
        unix_to_ft(st.st_mtime, &fd->ftLastWriteTime);
        fd->ftCreationTime = fd->ftLastAccessTime = fd->ftLastWriteTime;
        fd->nFileSizeLow = (DWORD)st.st_size;
        fd->nFileSizeHigh = (DWORD)((uint64_t)st.st_size >> 32);
        strcpy(fd->cFileName, e->d_name);
        return 1;
    }
    last_error = ERROR_NO_MORE_FILES;
    return 0;
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *fd)
{
    Find *f = calloc(1, sizeof *f);
    char d[PATH_MAX];
    snprintf(d, sizeof d, "%s", pattern);
    for (char *c = d; *c; c++) if (*c == '\\') *c = '/';
    char *s = strrchr(d, '/');
    snprintf(f->pat, sizeof f->pat, "%s", s ? s + 1 : d);
    if (!strcmp(f->pat, "*.*")) strcpy(f->pat, "*");
    if (s) *s = 0;
    host_path(s ? d : ".", f->dir, sizeof f->dir);
    f->d = opendir(f->dir);
    if (!f->d || !FindNextFileA(f, fd)) {
        last_error = f->d ? ERROR_FILE_NOT_FOUND : 3;
        if (f->d) closedir(f->d);
        free(f);
        return INVALID_HANDLE_VALUE;
    }
    return f;
}
BOOL FindClose(HANDLE h) { Find *f = h; closedir(f->d); free(f); return 1; }

struct ShimMmio { FILE *f; };
HMMIO mmioOpenA(LPSTR name, void *info, DWORD flags)
{
    (void)info;
    FILE *f = shim_fopen(name, flags & 0x1000 ? "w+b" : flags & 3 ? "r+b" : "rb");
    if (!f) return NULL;
    HMMIO h = malloc(sizeof *h);
    h->f = f;
    return h;
}
UINT mmioClose(HMMIO h, UINT flags) { (void)flags; fclose(h->f); free(h); return 0; }
LONG mmioRead(HMMIO h, HPSTR buf, LONG n) { return (LONG)fread(buf, 1, (size_t)n, h->f); }
LONG mmioWrite(HMMIO h, const char *buf, LONG n) { return (LONG)fwrite(buf, 1, (size_t)n, h->f); }
LONG mmioSeek(HMMIO h, LONG off, int whence) { return fseek(h->f, off, whence) ? -1 : (LONG)ftell(h->f); }

/* ---------------- strings: Latin-1 is close enough to code page 1252 ---------------- */
static int slen(const void *s, int n, int wide)
{
    if (n >= 0) return n;
    n = 0;
    if (wide) while (((const WCHAR *)s)[n]) n++; else n = (int)strlen(s);
    return n + 1;
}
static int up(int c) { return (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7) ? c - 32 : c; }
static int low(int c) { return (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7) ? c + 32 : c; }

int MultiByteToWideChar(UINT cp, DWORD fl, LPCSTR s, int n, LPWSTR out, int cap)
{
    (void)cp; (void)fl;
    n = slen(s, n, 0);
    if (!cap) return n;
    if (cap < n) { last_error = 122; return 0; }
    for (int i = 0; i < n; i++) out[i] = (BYTE)s[i];
    return n;
}
int WideCharToMultiByte(UINT cp, DWORD fl, LPCWSTR s, int n, LPSTR out, int cap, LPCSTR def, BOOL *used)
{
    (void)cp; (void)fl; (void)def;
    if (used) *used = 0;
    n = slen(s, n, 1);
    if (!cap) return n;
    if (cap < n) { last_error = 122; return 0; }
    for (int i = 0; i < n; i++) out[i] = s[i] < 256 ? (char)s[i] : '?';
    return n;
}
#define MAPCASE(c, fl) ((fl) & 0x200 ? up(c) : (fl) & 0x100 ? low(c) : (c))
int LCMapStringA(DWORD lc, DWORD fl, LPCSTR s, int n, LPSTR out, int cap)
{
    (void)lc;
    n = slen(s, n, 0);
    if (!cap) return n;
    if (cap < n) { last_error = 122; return 0; }
    for (int i = 0; i < n; i++) out[i] = (char)MAPCASE((BYTE)s[i], fl);
    return n;
}
int LCMapStringW(DWORD lc, DWORD fl, LPCWSTR s, int n, LPWSTR out, int cap)
{
    (void)lc;
    n = slen(s, n, 1);
    if (!cap) return n;
    if (cap < n) { last_error = 122; return 0; }
    for (int i = 0; i < n; i++) out[i] = s[i] < 256 ? (WCHAR)MAPCASE(s[i], fl) : s[i];
    return n;
}
#define COMPARE(T, wide) \
    (void)lc; \
    na = slen(a, na, wide) - (na < 0); nb = slen(b, nb, wide) - (nb < 0); \
    for (int i = 0; i < na && i < nb; i++) { \
        int x = (T)a[i], y = (T)b[i]; \
        if (fl & 1) { x = up(x); y = up(y); } \
        if (x != y) return x < y ? 1 : 3; \
    } \
    return na < nb ? 1 : na > nb ? 3 : 2;
int CompareStringA(DWORD lc, DWORD fl, LPCSTR a, int na, LPCSTR b, int nb) { COMPARE(BYTE, 0) }
int CompareStringW(DWORD lc, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb) { COMPARE(WCHAR, 1) }

static WORD ctype1(int c)
{
    WORD t = 0;
    if (c >= 256) return 0;
    if (up(c) != c || c == 0xdf || c == 0xff) t |= 0x102;     /* C1_ALPHA | C1_LOWER */
    if (low(c) != c) t |= 0x101;                              /* C1_ALPHA | C1_UPPER */
    if (c >= '0' && c <= '9') t |= 0x84;
    if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) t |= 0x80;
    if ((c >= 9 && c <= 13) || c == ' ' || c == 0xa0) t |= 8;
    if (c == ' ' || c == 9 || c == 0xa0) t |= 0x40;
    if (c < 32 || (c >= 127 && c < 160)) t |= 0x20;
    if ((c > 32 && c < 127 && !isalnum(c)) || (c > 160 && !(t & 0x100))) t |= 0x10;
    return t;
}
BOOL GetStringTypeW(DWORD type, LPCWSTR s, int n, LPWORD out)
{
    n = slen(s, n, 1);
    for (int i = 0; i < n; i++) { WORD t = type == 1 ? ctype1(s[i]) : 0; memcpy(out + i, &t, 2); }
    return 1;
}
BOOL GetStringTypeA(DWORD lc, DWORD type, LPCSTR s, int n, LPWORD out)
{
    (void)lc;
    n = slen(s, n, 0);
    for (int i = 0; i < n; i++) { WORD t = type == 1 ? ctype1((BYTE)s[i]) : 0; memcpy(out + i, &t, 2); }
    return 1;
}

/* ---------------- dates ---------------- */
static int64_t tz_offset(time_t t) { struct tm tm; localtime_r(&t, &tm); return tm.tm_gmtoff; }
DWORD GetTimeZoneInformation(LPTIME_ZONE_INFORMATION tz)
{
    memset(tz, 0, sizeof *tz);
    tz->Bias = (LONG)(-tz_offset(time(NULL)) / 60);
    return 0;      /* no daylight rule: Bias is today's offset */
}
void GetSystemTime(LPSYSTEMTIME st)
{
    struct timespec ts;
    struct tm t;
    clock_gettime(CLOCK_REALTIME, &ts);
    gmtime_r(&ts.tv_sec, &t);
    *st = (SYSTEMTIME){ (WORD)(t.tm_year + 1900), (WORD)(t.tm_mon + 1), (WORD)t.tm_wday, (WORD)t.tm_mday,
                        (WORD)t.tm_hour, (WORD)t.tm_min, (WORD)t.tm_sec, (WORD)(ts.tv_nsec / 1000000) };
}
BOOL SystemTimeToFileTime(const SYSTEMTIME *st, FILETIME *ft)
{
    struct tm t = { 0 };
    t.tm_year = st->wYear - 1900; t.tm_mon = st->wMonth - 1; t.tm_mday = st->wDay;
    t.tm_hour = st->wHour; t.tm_min = st->wMinute; t.tm_sec = st->wSecond;
    uint64_t v = ((uint64_t)(timegm(&t) + 11644473600ll) * 1000 + st->wMilliseconds) * 10000;
    ft->dwLowDateTime = (DWORD)v;
    ft->dwHighDateTime = (DWORD)(v >> 32);
    return 1;
}
static uint64_t ft64(const FILETIME *f) { return (uint64_t)f->dwHighDateTime << 32 | f->dwLowDateTime; }
BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st)
{
    uint64_t v = ft64(ft);
    time_t s = (time_t)(v / 10000000u) - 11644473600ll;
    struct tm t;
    gmtime_r(&s, &t);
    *st = (SYSTEMTIME){ (WORD)(t.tm_year + 1900), (WORD)(t.tm_mon + 1), (WORD)t.tm_wday, (WORD)t.tm_mday,
                        (WORD)t.tm_hour, (WORD)t.tm_min, (WORD)t.tm_sec, (WORD)(v / 10000 % 1000) };
    return 1;
}
BOOL FileTimeToLocalFileTime(const FILETIME *ft, FILETIME *out)
{
    uint64_t v = ft64(ft);
    v += (uint64_t)(tz_offset((time_t)(v / 10000000u) - 11644473600ll) * 10000000);
    out->dwLowDateTime = (DWORD)v;
    out->dwHighDateTime = (DWORD)(v >> 32);
    return 1;
}

/* ---------------- window and messages ---------------- */
struct ShimWnd { int unused; };
static struct ShimWnd the_window;
static WNDPROC wndproc;
#define QN 256
static MSG q[QN];
static int qh, qt, minimized;
static WPARAM buttons;

static void post(UINT m, WPARAM wp, LPARAM lp)
{
    if ((qt + 1) % QN == qh) return;
    q[qt] = (MSG){ .hwnd = &the_window, .message = m, .wParam = wp, .lParam = lp, .time = timeGetTime() };
    qt = (qt + 1) % QN;
}

WORD RegisterClassA(const WNDCLASSA *wc) { wndproc = wc->lpfnWndProc; return 1; }

HWND CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, void *param)
{
    (void)ex; (void)cls; (void)style; (void)x; (void)y; (void)parent; (void)menu; (void)inst; (void)param;
    Uint32 fl = SDL_WINDOW_RESIZABLE;
#ifdef __ANDROID__
    fl |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    if (getenv("NH_HIDDEN")) fl |= SDL_WINDOW_HIDDEN;
    shim_window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, fl);
    if (!shim_window) { fprintf(stderr, "window: %s\n", SDL_GetError()); return NULL; }
#ifdef __ANDROID__
    SDL_StopTextInput();
#endif
    return &the_window;
}

BOOL ShowWindow(HWND h, int cmd) { (void)h; (void)cmd; SDL_ShowWindow(shim_window); return 1; }
BOOL SetForegroundWindow(HWND h) { (void)h; SDL_RaiseWindow(shim_window); return 1; }
BOOL SetWindowPos(HWND h, HWND after, int x, int y, int w, int hh, UINT fl)
{ (void)h; (void)after; (void)x; (void)y; (void)fl; SDL_SetWindowSize(shim_window, w, hh); return 1; }
LONG GetWindowLongA(HWND h, int i) { (void)h; (void)i; return 0; }
BOOL IsIconic(HWND h) { (void)h; return minimized; }
BOOL AdjustWindowRect(RECT *r, DWORD style, BOOL menu) { (void)r; (void)style; (void)menu; return 1; }
BOOL InvalidateRect(HWND h, const RECT *r, BOOL erase) { (void)h; (void)r; (void)erase; post(WM_PAINT, 0, 0); return 1; }
HMENU GetMenu(HWND h) { (void)h; return NULL; }
BOOL GetClientRect(HWND h, RECT *r)
{
    int w = 640, hh = 480;
    (void)h;
    if (shim_window) SDL_GetWindowSize(shim_window, &w, &hh);
    *r = (RECT){ 0, 0, w, hh };
    return 1;
}
BOOL SystemParametersInfoA(UINT act, UINT u, void *p, UINT win)
{
    SDL_Rect b = { 0, 0, 1280, 960 };
    (void)act; (void)u; (void)win;
    SDL_GetDisplayUsableBounds(0, &b);
    *(RECT *)p = (RECT){ b.x, b.y, b.x + b.w, b.y + b.h };
    return 1;
}
LRESULT DefWindowProcA(HWND h, UINT m, WPARAM wp, LPARAM lp) { (void)h; (void)m; (void)wp; (void)lp; return 0; }

HICON LoadIconA(HINSTANCE i, LPCSTR n) { (void)i; (void)n; return NULL; }
HCURSOR LoadCursorA(HINSTANCE i, LPCSTR n) { (void)i; (void)n; return NULL; }
HCURSOR SetCursor(HCURSOR c) { SDL_ShowCursor(c ? SDL_ENABLE : SDL_DISABLE); return NULL; }
BOOL GetCursorPos(POINT *p) { *p = (POINT){ 0, 0 }; return 1; }
/* window.c calls this only so that Windows asks for the cursor again */
BOOL SetCursorPos(int x, int y)
{
    (void)x; (void)y;
    if (!wndproc(&the_window, WM_SETCURSOR, 0, HTCLIENT)) SDL_ShowCursor(SDL_ENABLE);
    return 1;
}
HWND SetCapture(HWND h) { SDL_CaptureMouse(SDL_TRUE); return h; }
BOOL ReleaseCapture(void) { SDL_CaptureMouse(SDL_FALSE); return 1; }

static int vk_of(SDL_Keycode k)
{
    if (k >= 'a' && k <= 'z') return k - 32;
    if ((k >= '0' && k <= '9') || k == ' ' || k == VK_BACK || k == VK_RETURN || k == 9 || k == VK_ESCAPE) return k;
    if (k >= SDLK_F1 && k <= SDLK_F12) return 0x70 + (k - SDLK_F1);
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) return 0x61 + (k - SDLK_KP_1);
    switch (k) {
    case SDLK_AC_BACK: return VK_ESCAPE;
    case SDLK_KP_ENTER: case SDLK_RETURN2: case SDLK_SELECT: return VK_RETURN;
    case SDLK_KP_0: return 0x60;
    case SDLK_DELETE: return 0x2e;
    case SDLK_LEFT: return 0x25;
    case SDLK_UP: return 0x26;
    case SDLK_RIGHT: return 0x27;
    case SDLK_DOWN: return 0x28;
    case SDLK_HOME: return 0x24;
    case SDLK_END: return 0x23;
    case SDLK_PAGEUP: return 0x21;
    case SDLK_PAGEDOWN: return 0x22;
    case SDLK_INSERT: return 0x2d;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return 0x10;
    case SDLK_LCTRL: case SDLK_RCTRL: return 0x11;
    case SDLK_LALT: case SDLK_RALT: return 0x12;
    case SDLK_PAUSE: return 0x13;
    case SDLK_MINUS: return 0xbd;
    case SDLK_EQUALS: return 0xbb;
    case SDLK_COMMA: return 0xbc;
    case SDLK_PERIOD: return 0xbe;
    }
    return 0;
}

static LPARAM mk(int x, int y) { return (LPARAM)((uint32_t)(x & 0xffff) | (uint32_t)(y & 0xffff) << 16); }

static void translate(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_QUIT: post(WM_CLOSE, 0, 0); break;
    case SDL_WINDOWEVENT:
        switch (e->window.event) {
        case SDL_WINDOWEVENT_FOCUS_GAINED: post(WM_ACTIVATEAPP, 1, 0); post(WM_PAINT, 0, 0); break;
        case SDL_WINDOWEVENT_FOCUS_LOST: post(WM_ACTIVATEAPP, 0, 0); break;
        case SDL_WINDOWEVENT_MINIMIZED: minimized = 1; break;
        case SDL_WINDOWEVENT_RESTORED: case SDL_WINDOWEVENT_SHOWN: minimized = 0; post(WM_PAINT, 0, 0); break;
        case SDL_WINDOWEVENT_EXPOSED: case SDL_WINDOWEVENT_SIZE_CHANGED: post(WM_PAINT, 0, 0); break;
        }
        break;
    case SDL_KEYDOWN: case SDL_KEYUP: {
        int down = e->type == SDL_KEYDOWN, k = e->key.keysym.sym;
        if (k == SDLK_F11) {     /* sent by the app's keyboard button */
            if (down) { if (SDL_IsTextInputActive()) SDL_StopTextInput(); else SDL_StartTextInput(); }
            break;
        }
        int vk = vk_of(k);
        if (!vk) break;
        post(down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, down ? (e->key.repeat ? 0x40000001 : 1) : (LPARAM)0xc0000001u);
        if (!down) break;
        /* characters: from SDL_TEXTINPUT when that is on, control characters always from here */
        if (vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE || vk == 9) post(WM_CHAR, (WPARAM)vk, 1);
        else if (!SDL_IsTextInputActive() && k >= 32 && k < 127) {
            int c = k;
            if (c >= 'a' && c <= 'z' && ((e->key.keysym.mod & KMOD_SHIFT) != 0) != ((e->key.keysym.mod & KMOD_CAPS) != 0)) c -= 32;
            post(WM_CHAR, (WPARAM)c, 1);
        }
        break;
    }
    case SDL_TEXTINPUT:
        for (const unsigned char *s = (const unsigned char *)e->text.text; *s; s++) {
            int c = *s;
            if (c >= 0xc2 && c <= 0xc3 && s[1]) c = (c & 3) << 6 | (*++s & 0x3f);    /* U+0080 - U+00FF */
            else if (c >= 0x80) continue;
            if (c >= 32) post(WM_CHAR, (WPARAM)c, 1);
        }
        break;
    case SDL_MOUSEMOTION: post(WM_MOUSEMOVE, buttons, mk(e->motion.x, e->motion.y)); break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
        int down = e->type == SDL_MOUSEBUTTONDOWN, b = e->button.button;
        UINT m = b == SDL_BUTTON_LEFT ? WM_LBUTTONDOWN : b == SDL_BUTTON_RIGHT ? WM_RBUTTONDOWN : b == SDL_BUTTON_MIDDLE ? WM_MBUTTONDOWN : 0;
        WPARAM bit = b == SDL_BUTTON_LEFT ? 1 : b == SDL_BUTTON_RIGHT ? 2 : 0x10;
        if (!m) break;
        buttons = down ? buttons | bit : buttons & ~bit;
        /* a tap has no motion before it: put the game's cursor there first */
        if (down) post(WM_MOUSEMOVE, buttons & ~bit, mk(e->button.x, e->button.y));
        post(m + !down, buttons, mk(e->button.x, e->button.y));
        break;
    }
    }
}

BOOL PeekMessageA(MSG *m, HWND h, UINT lo, UINT hi, UINT remove)
{
    SDL_Event e;
    (void)h; (void)lo; (void)hi;
    while ((qt + 8) % QN != qh && SDL_PollEvent(&e)) {
        translate(&e);
        if ((qt - qh + QN) % QN > QN - 16) break;
    }
    if (qh == qt) return 0;
    *m = q[qh];
    if (remove & PM_REMOVE) qh = (qh + 1) % QN;
    return 1;
}
BOOL TranslateMessage(const MSG *m) { (void)m; return 0; }
LRESULT DispatchMessageA(const MSG *m) { return wndproc(m->hwnd, m->message, m->wParam, m->lParam); }
DWORD MsgWaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms, DWORD mask)
{ (void)n; (void)h; (void)all; (void)mask; SDL_WaitEventTimeout(NULL, (int)ms); return 0; }

int MessageBoxA(HWND h, LPCSTR text, LPCSTR title, UINT type)
{
    static const struct { int n, id[3]; const char *t[3]; } sets[6] = {
        { 1, { 1 }, { "OK" } }, { 2, { 1, 2 }, { "OK", "Cancel" } }, { 3, { 3, 4, 5 }, { "Abort", "Retry", "Ignore" } },
        { 3, { 6, 7, 2 }, { "Yes", "No", "Cancel" } }, { 2, { 6, 7 }, { "Yes", "No" } }, { 2, { 4, 2 }, { "Retry", "Cancel" } } };
    int k = (type & 15) < 6 ? (int)(type & 15) : 0, hit = 0;
    SDL_MessageBoxButtonData b[3];
    (void)h;
    for (int i = 0; i < sets[k].n; i++)
        b[i] = (SDL_MessageBoxButtonData){ i == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0, sets[k].id[i], sets[k].t[i] };
    SDL_MessageBoxData d = { type & 0x10 ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, shim_window,
                             title ? title : "", text ? text : "", sets[k].n, b, NULL };
    if (SDL_ShowMessageBox(&d, &hit) < 0 || hit <= 0) return sets[k].id[sets[k].n - 1];
    return hit;
}
