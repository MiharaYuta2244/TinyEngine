#pragma once
#include "DirectXCommon.h"
#include "SrvManager.h"

class RenderTexture {
public:
	// デストラクタ
	~RenderTexture();

	void Initialize(DirectXCommon* dx, SrvManager* srv, uint32_t width, uint32_t height, Vector4 clearColor = {0.2f, 0.2f, 0.2f, 1.0f});
	void BeginRender(DirectXCommon* dx);
	void EndRender(DirectXCommon* dx);

	uint32_t GetSRVIndexColor() const { return srvIndexColor_; }
	uint32_t GetSRVIndexDepth() const { return srvIndexDepth_; }
	D3D12_CPU_DESCRIPTOR_HANDLE GetRTV() const { return rtvHandle_; }
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSV() const { return dsvHandle_; }

private:
	DirectXCommon* dxCommon_ = nullptr;
	SrvManager* srvManager_ = nullptr;
	Vector4 clearColor_{};

	Microsoft::WRL::ComPtr<ID3D12Resource> resourceColor_;
	Microsoft::WRL::ComPtr<ID3D12Resource> resourceDepth_;

	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle_;
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle_;

	uint32_t rtvIndex_ = 0;
	uint32_t dsvIndex_ = 0;

	uint32_t srvIndexColor_ = 0;
	uint32_t srvIndexDepth_ = 0;

	D3D12_VIEWPORT viewport_{};
	D3D12_RECT scissorRect_{};
};
