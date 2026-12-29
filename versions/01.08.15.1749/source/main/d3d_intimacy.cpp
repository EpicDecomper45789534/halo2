/*
D3D_INTIMACY.CPP
*/

/* ---------- headers */

extern "C" {
#include "cseries/cseries.h"
#include "cseries/errors.h"
}

#include "main/d3d_intimacy.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\main\\d3d_intimacy.cpp"

/* ---------- types */

typedef void (__cdecl *vertical_blank_callback)(void const *data);

/* the device object of the Direct3D library */
namespace D3D
{
	class CDevice
	{
	public:
		byte unknown_0000[0x23AC];
		unsigned long interrupts;
		byte unknown_23B0[0x13C];
		vertical_blank_callback vblank_callback;
		byte unknown_24F0[0x28];
		unsigned long flip_count;
		byte unknown_251C[0x608];
		unsigned long vblank;
	};

	extern CDevice g_Device;
}

/* ---------- prototypes */

extern "C" void __cdecl main_vertical_blank_interrupt_handler(void const *data);

/* ---------- code */

extern "C" unsigned long *d3d_find_flipcount(
	void)
{
	unsigned long *flip_count = NULL;

	if (D3D::g_Device.interrupts != 1)
	{
		error(2, "### WARNING: direct3d context unreadable (interrupts 0x%08X != 0x00000001)...", D3D::g_Device.interrupts);
	}
	else if (D3D::g_Device.vblank_callback != main_vertical_blank_interrupt_handler)
	{
		error(2, "### WARNING: direct3d context unreadable (callback 0x%08X != 0x%08X)...", D3D::g_Device.vblank_callback, main_vertical_blank_interrupt_handler);
	}
	else if (D3D::g_Device.vblank > 0x10000)
	{
		error(2, "### WARNING: direct3d context unreadable (vblank 0x%08X greater than 0x00010000)...", D3D::g_Device.vblank);
	}
	else
	{
		flip_count = &D3D::g_Device.flip_count;
	}

	match_vassert(THIS_FILE, 53, flip_count, "### FATAL ERROR LOCATING DIRECT3D FLIPCOUNT, THIS IS HORRIBLY BAD");

	return flip_count;
}
