/* Functions of kernel32.dll that cl 19.00 (Visual C++ 2015) calls and wibo lacks. They go into ntdir.dll with those of tools/mcc_wibo/nt.c. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* The compiler asks for the path of a file it has open, and keeps the path it knows when it gets none. */
DWORD WINAPI final_path(HANDLE file, WCHAR *path, DWORD size, DWORD flags)
{
	SetLastError(ERROR_INVALID_FUNCTION);
	return 0;
}
