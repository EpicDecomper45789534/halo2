#pragma once

/* The body of the setter, for the files in which the compiler expands it. The others only call it. */

#include "rasterizer_dx11_constants.h"

template<unsigned int size>
inline bool c_shader_constants<size>::set(unsigned int index, void const *values, unsigned int count)
{
	s_register const *source = (s_register const *)values;

	match_assert(RASTERIZER_DX11_H, 228, index < size && index + count <= size);

	s_register *destination = &registers[index];

	for (int i = 0; i < count; i++)
	{
		if ((destination[i].data[0] ^ source[i].data[0]) |
			(destination[i].data[1] ^ source[i].data[1]) |
			(destination[i].data[2] ^ source[i].data[2]) |
			(destination[i].data[3] ^ source[i].data[3]))
		{
			unsigned int remaining = count - i;

			source = &source[i];
			destination = &registers[index + i];
			for (unsigned int j = 0; j < remaining; j++)
			{
				_mm_storeu_ps((float *)&destination[j], _mm_loadu_ps((float const *)&source[j]));
			}
			up_to_date = up_to_date && remaining == 0;
			return true;
		}
	}

	return false;
}
