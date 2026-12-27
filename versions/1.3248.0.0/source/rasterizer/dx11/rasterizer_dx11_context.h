#pragma once

#include "rasterizer_dx11.h"

struct ID3D11ShaderResourceView;
struct ID3D11VertexShader;
struct ID3D11SamplerState;
struct ID3D11InputLayout;
struct ID3D11ClassInstance;
struct ID3D11PixelShader;
struct ID3D11Resource;
enum { D3D11_MAP_READ = 1, D3D11_MAP_WRITE = 2 };

struct D3D11_MAPPED_SUBRESOURCE
{
	void *pData;
	UINT RowPitch;
	UINT DepthPitch;
};

struct ID3D11DeviceChild : IUnknown
{
	virtual void GetDevice(ID3D11Device **) = 0;
	virtual HRESULT GetPrivateData(REFGUID, UINT *, void *) = 0;
	virtual HRESULT SetPrivateData(REFGUID, UINT, void const *) = 0;
	virtual HRESULT SetPrivateDataInterface(REFGUID, IUnknown const *) = 0;
};

struct ID3D11PixelShader : ID3D11DeviceChild {};
struct ID3D11VertexShader : ID3D11DeviceChild {};

struct ID3D11Resource : ID3D11DeviceChild
{
	virtual void GetType(UINT *) = 0;
	virtual void SetEvictionPriority(UINT) = 0;
	virtual UINT GetEvictionPriority(void) = 0;
};

struct ID3D11View : ID3D11DeviceChild
{
	virtual void GetResource(ID3D11Resource **) = 0;
};

struct ID3D11ShaderResourceView : ID3D11View {};

struct ID3D11DeviceContext : ID3D11DeviceChild
{
	virtual void VSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void PSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void PSSetShader(ID3D11PixelShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void PSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void VSSetShader(ID3D11VertexShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void DrawIndexed(UINT, UINT, INT) = 0;
	virtual void Draw(UINT, UINT) = 0;
	virtual HRESULT Map(ID3D11Resource *, UINT, UINT, UINT, D3D11_MAPPED_SUBRESOURCE *) = 0;
	virtual void Unmap(ID3D11Resource *, UINT) = 0;
	virtual void PSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void IASetInputLayout(ID3D11InputLayout *) = 0;
	virtual void IASetVertexBuffers(UINT, UINT, ID3D11Buffer *const *, UINT const *, UINT const *) = 0;
	virtual void IASetIndexBuffer(ID3D11Buffer *, UINT, UINT) = 0;
	virtual void DrawIndexedInstanced(UINT, UINT, UINT, INT, UINT) = 0;
	virtual void DrawInstanced(UINT, UINT, UINT, UINT) = 0;
	virtual void GSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void GSSetShader(ID3D11GeometryShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void IASetPrimitiveTopology(UINT) = 0;
};

void **rasterizer_get_device_address(void);

inline ID3D11DeviceContext *rasterizer_get_context(void)
{
	return (ID3D11DeviceContext *)*rasterizer_get_device_address();
}
