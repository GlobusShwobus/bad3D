#pragma once

#include <DirectXMath.h>
#include <vector>
#include <memory>

#include "Demo/IScene.h"
#include "Demo/InputState.h"
#include "Graphics/Engine/CommandQueue.h"
#include "Graphics/Pipeline/RootSignature.h"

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

	CUBE(GraphicsEngine& gfx);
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

	std::vector<VertexPosColor> cube_vertex();
	std::vector<WORD> cube_index();

	void PrepareBuffers();
	void UpdateCamera();

private:

	CommandQueue& mGFXQueue;

	std::unique_ptr<RootSignature> mRootSignature;
	KeyboardState mKb;
	MouseState mMouse;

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

	Microsoft::WRL::ComPtr<ID3D12Resource> mDepthBuffer;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> mPipelineState;
};