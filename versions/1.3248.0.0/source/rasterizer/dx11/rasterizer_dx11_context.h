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

struct ID3D11ShaderResourceView : ID3D11View
{
	virtual void GetDesc(D3D11_SHADER_RESOURCE_VIEW_DESC *) = 0;
};

struct ID3D11Asynchronous;
struct ID3D11Predicate;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct D3D11_VIEWPORT;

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
	virtual void VSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void VSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void Begin(ID3D11Asynchronous *) = 0;
	virtual void End(ID3D11Asynchronous *) = 0;
	virtual HRESULT GetData(ID3D11Asynchronous *, void *, UINT, UINT) = 0;
	virtual void SetPredication(ID3D11Predicate *, BOOL) = 0;
	virtual void GSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void GSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void OMSetRenderTargets(UINT, ID3D11RenderTargetView *const *, ID3D11DepthStencilView *) = 0;
	virtual void OMSetRenderTargetsAndUnorderedAccessViews(UINT, ID3D11RenderTargetView *const *, ID3D11DepthStencilView *, UINT, UINT, ID3D11UnorderedAccessView *const *, UINT const *) = 0;
	virtual void OMSetBlendState(ID3D11BlendState *, float const *, UINT) = 0;
	virtual void OMSetDepthStencilState(ID3D11DepthStencilState *, UINT) = 0;
	virtual void SOSetTargets(UINT, ID3D11Buffer *const *, UINT const *) = 0;
	virtual void DrawAuto(void) = 0;
	virtual void DrawIndexedInstancedIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void DrawInstancedIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void Dispatch(UINT, UINT, UINT) = 0;
	virtual void DispatchIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void RSSetState(ID3D11RasterizerState *) = 0;
	virtual void RSSetViewports(UINT, D3D11_VIEWPORT const *) = 0;
};

void **rasterizer_get_device_address(void);

inline ID3D11DeviceContext *rasterizer_get_context(void)
{
	return (ID3D11DeviceContext *)*rasterizer_get_device_address();
}
