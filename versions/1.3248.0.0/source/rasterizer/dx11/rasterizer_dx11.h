#pragma once

#include <windows.h>

// D3D11 declarations used by the original engine.
enum D3D11_USAGE
{
	D3D11_USAGE_DYNAMIC = 2
};

enum
{
	D3D11_BIND_VERTEX_BUFFER = 1,
	D3D11_CPU_ACCESS_WRITE = 0x10000
};

struct D3D11_BUFFER_DESC
{
	unsigned int ByteWidth;
	D3D11_USAGE Usage;
	unsigned int BindFlags;
	unsigned int CPUAccessFlags;
	unsigned int MiscFlags;
	unsigned int StructureByteStride;
};

struct D3D11_SUBRESOURCE_DATA;
struct ID3D11Buffer : IUnknown {};
struct ID3D11Device : IUnknown
{
	STDMETHOD(CreateBuffer)(D3D11_BUFFER_DESC const *, D3D11_SUBRESOURCE_DATA const *, ID3D11Buffer **) = 0;
};

ID3D11Device **rasterizer_get_d3d_device(void);
#define global_d3d (*rasterizer_get_d3d_device())
extern void (*rasterizer_d3d_call_begin)(char const *file, long line);
extern void (*rasterizer_d3d_call_end)(void);
void rasterizer_dx11_error(HRESULT result, char const *message, ...);
