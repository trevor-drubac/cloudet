/* Stand-in for smackw32.dll: exports, relocations, a call back into the exe. */
#include <windows.h>
static int bias = 0;
static int *pbias = &bias;     /* needs a relocation */
BOOL WINAPI DllEntry(HINSTANCE h, DWORD why, void *r) { (void)h; (void)r; if (why == 1) *pbias = 0; return TRUE; }
__declspec(dllexport) int __stdcall SmackTest(const int *v, int n, int (__stdcall *cb)(int))
{
    int s = *pbias;
    while (n--) s += cb(*v++);
    return s;
}
