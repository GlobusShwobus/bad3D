#pragma once

#include <DirectXMath.h>
#include <vector>
#include <memory>

#include "Demo/IScene.h"
#include "Demo/InputState.h"
#include "Graphics/Engine/CommandQueue.h"
#include "Graphics/Pipeline/RootSignature.h"
#include "Graphics/Resource/DSVResource.h"

#include "Graphics/Engine/FrameContext.h"

class Mesh;
class GraphicsEngine;

class CUBE final : public IScene
{
	struct VertexPosColor
	{
		DirectX::XMFLOAT3 Position;
		DirectX::XMFLOAT3 Color;
	};

public:

	CUBE(GraphicsEngine& gfx, uint32_t client_width, uint32_t client_height);
	~CUBE();

	const char* Name() const override {
		return "CubeDemo";
	}

	void Update(double delta) override;
	void Render(const FrameContext& context) override;

	void OnResize(uint32_t width, uint32_t height)override;
	void OnEvent(const Event& event) override;

protected:

	void LoadContent(GraphicsEngine& gfx) override;
	void UnloadContent() override;

	std::vector<VertexPosColor> CUBE_VERTICIES() {
		return std::vector<VertexPosColor>{
			{ DirectX::XMFLOAT3(-1.0f, -1.0f, -1.0f), DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f) }, // 0
			{ DirectX::XMFLOAT3(-1.0f,  1.0f, -1.0f), DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f) }, // 1
			{ DirectX::XMFLOAT3(1.0f,  1.0f, -1.0f),  DirectX::XMFLOAT3(1.0f, 1.0f, 0.0f) }, // 2
			{ DirectX::XMFLOAT3(1.0f, -1.0f, -1.0f),  DirectX::XMFLOAT3(1.0f, 0.0f, 0.0f) }, // 3
			{ DirectX::XMFLOAT3(-1.0f, -1.0f,  1.0f), DirectX::XMFLOAT3(0.0f, 0.0f, 1.0f) }, // 4
			{ DirectX::XMFLOAT3(-1.0f,  1.0f,  1.0f), DirectX::XMFLOAT3(0.0f, 1.0f, 1.0f) }, // 5
			{ DirectX::XMFLOAT3(1.0f,  1.0f,  1.0f),  DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f) }, // 6
			{ DirectX::XMFLOAT3(1.0f, -1.0f,  1.0f),  DirectX::XMFLOAT3(1.0f, 0.0f, 1.0f) }  // 7		
		};
	}
	std::vector<WORD> CUBE_INDECIES() {
		return std::vector<WORD>{
			0, 1, 2, 0, 2, 3,
				4, 6, 5, 4, 7, 6,
				4, 5, 1, 4, 1, 0,
				3, 2, 6, 3, 6, 7,
				1, 5, 6, 1, 6, 2,
				4, 0, 3, 4, 3, 7
		};
	}

	void PrepareBuffers(GraphicsEngine& gfx);
	void UpdateCamera();

private:

	CommandQueue& mGFXQueue;

	std::unique_ptr<RootSignature> mRootSignature;
	KeyboardState mKb;
	MouseState mMouse;

	DSVResource mDepthBuffer;

	// old shit
	std::unique_ptr<Mesh> mMesh;

	D3D12_VIEWPORT mViewport;
	D3D12_RECT mScissorRect;

	float mFOV;
	int camX;
	int camY;
	int camZ;

	DirectX::XMMATRIX mModelMatrix;
	DirectX::XMMATRIX mViewMatrix;
	DirectX::XMMATRIX mProjectionMatrix;

	FLOAT mClearColor[4] = { 1.0f, 0.0f, 0.0f, 1.0f };

	Microsoft::WRL::ComPtr<ID3D12PipelineState> mPipelineState;

	bool mRunning = false;
};