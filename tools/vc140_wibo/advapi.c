/* The part of advapi32.dll for wibo that is not the checksum: that of the MCC compiler, but for the random numbers. They name the temporary
   files, _CL_xxxxxxxx, and Ninja runs many compilers at once in one folder. */
#define CryptGenRandom same_numbers
#include "../mcc_wibo/etw.c"
#undef CryptGenRandom

unsigned long __stdcall GetCurrentProcessId(void);
unsigned long __stdcall GetTickCount(void);

int __stdcall CryptGenRandom(unsigned long provider, unsigned long size, byte *buffer)
{
	static unsigned long calls;
	unsigned long number = GetCurrentProcessId() * 2654435761u ^ GetTickCount() ^ ++calls << 24;
	unsigned long index;

	for (index = 0; index < size; index++)
	{
		buffer[index] = (byte)(number >> index % 4 * 8);
	}
	return 1;
}
