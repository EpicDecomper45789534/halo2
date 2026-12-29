#ifndef __RASTERIZER_XBOX_ERRORS_H__
#define __RASTERIZER_XBOX_ERRORS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

/* wants a boolean success and the XDK headers in the file that uses it */
#ifdef DEBUG
#define RASTERIZER_XBOX_CALL(call) \
	{ \
		HRESULT hr= call; \
		success= success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_error(hr, #call); \
		} \
	}
#else
#define RASTERIZER_XBOX_CALL(call) \
	do \
	{ \
		call; \
	} while (0)
#endif

/* ---------- prototypes */

void rasterizer_error(long hr, char const *format, ...);

#endif
