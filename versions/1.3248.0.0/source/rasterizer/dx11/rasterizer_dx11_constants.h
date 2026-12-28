#pragma once

#include "rasterizer_dx11_context.h"
#include <xmmintrin.h>

template<unsigned int size>
class c_shader_constants
{
public:
	void initialize(void);
	bool set(unsigned int index, void const *values, unsigned int count);
	void copy(unsigned int index, void const *values, unsigned int count);
	bool update(void);
	void invalidate(void) { up_to_date = false; }
	ID3D11Buffer **get_buffer_address(void) { return &buffer; }

private:
	struct s_register
	{
		unsigned int x;
		unsigned int y;
		unsigned int z;
		unsigned int w;
	};
	s_register registers[size];
	ID3D11Buffer *buffer;
	bool up_to_date;
};

/* Takes the registers without a comparison. The name is a guess. */
template<unsigned int size>
inline void c_shader_constants<size>::copy(unsigned int index, void const *values, unsigned int count)
{
	s_register const *source = (s_register const *)values;

	for (unsigned int i = 0; i < count; i++)
	{
		_mm_storeu_ps((float *)&registers[index + i], _mm_loadu_ps((float const *)&source[i]));
	}
	up_to_date = up_to_date && count == 0;
}

extern c_shader_constants<256> g_vertex_shader_constants;
extern c_shader_constants<32> g_pixel_shader_constants;
