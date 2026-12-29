#ifndef __BITMAPS_INLINES_H__
#define __BITMAPS_INLINES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define BITMAPS_INLINES_H "..\\bitmaps\\bitmaps_inlines.h"

/* ---------- inline code */

__inline unsigned long __cdecl real_argb_color_to_pixel32(real_argb_color const *color)
{
	real multiplier = 255.0f;
	long b, g, r, a;
	unsigned long result;

	match_vassert(BITMAPS_INLINES_H, 89, valid_real_argb_color((color)), csprintf(temporary,
		"%s: assert_valid_real_argb_color(%f, %f, %f, %f)", "color", color->alpha, color->red, color->green, color->blue));

	__asm
	{
		mov edx, color
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld dword ptr [edx + 12]
		fld multiplier
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp b
		fistp g
		fistp r
		fistp a
		mov edx, b
		mov ebx, g
		mov ecx, r
		mov eax, a
		shl ebx, 8
		shl ecx, 16
		shl eax, 24
		or edx, ebx
		or edx, ecx
		or edx, eax
		mov result, edx
	}

#ifdef DEBUG
	{
		unsigned long verify;

		__asm
		{
			mov edx, color
			fld dword ptr [edx]
			fld dword ptr [edx + 4]
			fld dword ptr [edx + 8]
			fld dword ptr [edx + 12]
			fld multiplier
			fmul st(4), st
			fmul st(3), st
			fmul st(2), st
			fmulp st(1), st
			fistp verify
			and verify, 0xFF
			mov edx, verify
			fistp verify
			and verify, 0xFF
			shl verify, 8
			or edx, verify
			fistp verify
			and verify, 0xFF
			shl verify, 16
			or edx, verify
			fistp verify
			shl verify, 24
			or edx, verify
			mov verify, edx
		}

		match_assert(BITMAPS_INLINES_H, 188, verify == result);
	}
#endif

	return result;
}

__inline unsigned long __cdecl real_rgb_color_to_pixel32(real_rgb_color const *color)
{
	real scale = 255.0f;
	unsigned long result;

	match_vassert(BITMAPS_INLINES_H, 201, valid_real_rgb_color((color)), csprintf(temporary,
		"%s: assert_valid_real_rgb_color(%f, %f, %f)", "color", color->red, color->green, color->blue));

	__asm
	{
		mov edx, color
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld scale
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, 0xFF
		mov edx, result
		fistp result
		and result, 0xFF
		shl result, 8
		or edx, result
		fistp result
		and result, 0xFF
		shl result, 16
		or edx, result
		mov result, edx
	}

	return result;
}

__inline unsigned long __cdecl real_a_rgb_color_to_pixel32(real alpha, real_rgb_color const *color)
{
	real scale = 255.0f;
	unsigned long result;

	match_assert(BITMAPS_INLINES_H, 243, alpha>=0.0f && alpha<=1.0f);
	match_vassert(BITMAPS_INLINES_H, 244, valid_real_rgb_color((color)), csprintf(temporary,
		"%s: assert_valid_real_rgb_color(%f, %f, %f)", "color", color->red, color->green, color->blue));

	__asm
	{
		fld alpha
		mov edx, color
		fld dword ptr [edx]
		fld dword ptr [edx + 4]
		fld dword ptr [edx + 8]
		fld scale
		fmul st(4), st
		fmul st(3), st
		fmul st(2), st
		fmulp st(1), st
		fistp result
		and result, 0xFF
		mov edx, result
		fistp result
		and result, 0xFF
		shl result, 8
		or edx, result
		fistp result
		and result, 0xFF
		shl result, 16
		or edx, result
		fistp result
		shl result, 24
		or edx, result
		mov result, edx
	}

	return result;
}

__inline unsigned long real_alpha_to_pixel32(real alpha)
{
	real scale = 255.0f;
	unsigned long result;

	match_assert(BITMAPS_INLINES_H, 291, alpha>=0.0f && alpha<=1.0f);

	__asm
	{
		fld alpha
		fld scale
		fmulp st(1), st
		fistp result
		shl result, 24
	}

	return result;
}

__inline unsigned long real_alpha_intensity_to_pixel32(real alpha, real intensity)
{
	real_argb_color color;

	match_assert(BITMAPS_INLINES_H, 319, alpha>=0.0f && alpha<=1.0f);
	match_assert(BITMAPS_INLINES_H, 320, intensity>=0.0f && intensity<=1.0f);

	color.alpha = alpha;
	color.red = intensity;
	color.green = intensity;
	color.blue = intensity;

	return real_argb_color_to_pixel32(&color);
}

#endif
