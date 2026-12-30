/* ole32.dll for wibo: what cl 19.00 (Visual C++ 2015) needs of it. New identifiers name temporary files, so two compilers that run at once
   must not get the same. The other two functions are those of tools/ole32.c. */
#include "../ole32.c"

unsigned long __stdcall GetCurrentProcessId(void);
unsigned long __stdcall GetTickCount(void);

long __stdcall CoCreateGuid(GUID *guid)
{
	static unsigned long number;
	int i;

	guid->data1 = ++number;
	guid->data2 = 0;
	guid->data3 = 0x4000;
	for (i = 0; i < 4; i++)
	{
		guid->data4[i] = (unsigned char)(GetCurrentProcessId() >> i * 8);
		guid->data4[4 + i] = (unsigned char)(GetTickCount() >> i * 8);
	}
	return 0;
}

long __stdcall CoInitialize(void *reserved)
{
	return 0;
}

void __stdcall CoUninitialize(void)
{
}
