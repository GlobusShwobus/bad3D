#include "Demo/Demo.h"

#include <algorithm>

#include "Graphics/Engine/GraphicsEngine.h"
#include "Graphics/Engine/CommandQueue.h"
#include "Graphics/Engine/CommandList.h"
#include "Graphics/Pipeline/PipelineStateSubobject.h"
#include "Graphics/Engine/FrameContext.h"

#include "Common/ThrowIfFailed.h"
#include "Demo/Mesh.h"

CUBE::CUBE(GraphicsEngine& gfx, uint32_t client_width, uint32_t client_height)
	:mGFXQueue(gfx.GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT))
    , mDepthBuffer(gfx, client_width, client_height)
{
    LoadContent(gfx);
}

CUBE::~CUBE() {
	mGFXQueue.Flush();
	UnloadContent();
}

void CUBE::Update(double delta)
{
    if (mInit) {
        mAge += delta;

        // update the model matrix
        float angle = static_cast<float>(mAge * 90.0);
        const DirectX::XMVECTOR rotationAxis = DirectX::XMVectorSet(0, 1, 1, 0);
        DirectX::XMMATRIX rotation = DirectX::XMMatrixRotationAxis(rotationAxis, DirectX::XMConvertToRadians(angle));

        mModelMatrix = rotation;

        // Update the view matrix.
        const DirectX::XMVECTOR eyePosition = DirectX::XMVectorSet(camX, camY, camZ, 1);
        const DirectX::XMVECTOR focusPoint = DirectX::XMVectorSet(0, 0, 0, 1);
        const DirectX::XMVECTOR upDirection = DirectX::XMVectorSet(0, 1, 0, 0);
        mViewMatrix = DirectX::XMMatrixLookAtLH(eyePosition, focusPoint, upDirection);

        // update the proj matrix
        // note: the depth buffer is the size size as the window client size, but since i don't store the window here just do this instead.
        // doesn't matter for now
        UINT client_width = mDepthBuffer.GetWidth();
        UINT client_height = mDepthBuffer.GetHeight();

        client_height = 1 > client_height ? 1 : client_height;
        float aspectRatio = client_width / static_cast<float>(client_height);

        mProjectionMatrix = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(mFOV), aspectRatio, 0.1f, 100.0f);
    }
}

void CUBE::Render(const FrameContext& context)
{
    if (mInit) {
        // find a command list either via render window helper or caching queue directly, makes not a lot of difference atm (later queue should accept batch work)
        auto command_list = mGFXQueue.GetCommandList();

        // clear DSV
        command_list->ClearDSV(mDepthBuffer, D3D12_CLEAR_FLAG_DEPTH);

        // set pipe and root
        command_list->SetPipelineState(mPipelineState.Get());
        command_list->SetGraphicsRootSignature(*mRootSignature);

        // set input assembler topology
        command_list->SetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        // rasteriser state
        command_list->SetViewports({ mViewport }); // doesn't have to be set each frame, but the way i have it now it requires more command queues to do so fuck it
        command_list->SetScissorRects({ mScissorRect });// doesn't have to be set each frame, but the way i have it now it requires more command queues to do so fuck it
        
        // output merger state - if using swap chain back buffer, changes every frame
        command_list->SetRenderTarget(context.RTVResource,context.RTVHandle, mDepthBuffer.GetID3D12Resource(), mDepthBuffer.DSV());

        // haven't made it past this point

        // root constants
        const UINT matrix_32bit_value_count = sizeof(DirectX::XMMATRIX) / sizeof(UINT); //16
        command_list->SetGraphics32BitConstants(0, matrix_32bit_value_count, &mViewMatrix);
        command_list->SetGraphics32BitConstants(1, matrix_32bit_value_count, &mProjectionMatrix);
        command_list->SetGraphics32BitConstants(2, matrix_32bit_value_count, &mModelMatrix);

        // THIS STUFF IS PER OBJECT
        int modelMatrixIndex = 0;//THIS IS JUST A DEMO WHO GIVES A FUCK
        for (const auto& mesh : *mMesh) {
            command_list->SetVertexBuffer(0, mesh.vertex_view.GetView());
            command_list->SetIndexBuffer(mesh.index_view.GetView());
            command_list->DrawIndexed(mesh.index_view.GetElementCount(), 1, 0, 0, 0);
        }

        // submit work. execute is called by present, so don't call it manually
        mGFXQueue.SubmitCommandList(std::move(command_list));
    }
}

void CUBE::OnResize(uint32_t width, uint32_t height)
{
    mDepthBuffer.Resize(width, height);

    mViewport = { 0.0f, 0.0f, float(width), float(height), 0.0f, 1.0f };
    mScissorRect = D3D12_RECT(0, 0, LONG(width), LONG(height));
    // also rebuild the projection here if it isn't done every frame
}

void CUBE::OnEvent(const Event& event)
{
    switch (event.type)
    {
    case Event::Type::WINDOW_DESTROY:
        mInit = false;
        break;
    case Event::Type::KEY_DOWN:
        mKb.Set(event.key.key, true);
        if (event.key.key == Key::F11 && !event.key.repeat)
        {
            // not possible here
            // mFullscreen = !mFullscreen;
            // mWindow->toggle_fullscreen(mFullscreen);
        }
        break;

    case Event::Type::KEY_UP:
        mKb.Set(event.key.key, false);
        break;

    case Event::Type::FOCUS_LOST:
        mKb.ReleaseAll();
        break;

    case Event::Type::MOUSE_WHEEL:
        // apply immediately, so there's no per-frame delta to reset
        mFOV = std::clamp(mFOV + event.wheel.delta, 1.0f, 179.0f);
        break;

    default:
        break;
    }
}

void CUBE::LoadContent(GraphicsEngine& gfx)
{
    // prepare the cube vertex and index buffer, initializing Mesh
    // this function also immediately executes the copy queue and stalls the cpu until it is done.
    PrepareBuffers(gfx);

    // load the root signature from file: alternative is also to build and compile the root signature, but since it is pre-compiled, it works too
    // also it is not a basic Microsoft::WRL::ComPtr<ID3D12RootSignature>. It also caches the table/sampler bitmasks.
    mRootSignature = std::make_unique<RootSignature>(gfx.GetDevice().GetID3D12Device(), L"DemoCubeRootSig.bin");

    // pipeline state
    Microsoft::WRL::ComPtr<ID3DBlob> vertexShaderBlob;
    ThrowIfFailed(
        D3DReadFileToBlob(L"DemoCube2VS.cso", &vertexShaderBlob)
    );

    Microsoft::WRL::ComPtr<ID3DBlob> pixelShaderBlob;
    ThrowIfFailed(
        D3DReadFileToBlob(L"DemoCube2PS.cso", &pixelShaderBlob)
    );

    D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
        InputElementPosition(0, DXGI_FORMAT_R32G32B32_FLOAT),
        InputElementColor(0, DXGI_FORMAT_R32G32B32_FLOAT),
    };

    D3D12_RT_FORMAT_ARRAY rtvFormats = {};
    rtvFormats.NumRenderTargets = 1;
    rtvFormats.RTFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;

    struct PipelineStateStream
    {
        PSO::ROOT_SIGNATURE pRootSignature;
        PSO::INPUT_LAYOUT InputLayout;
        PSO::PRIMITIVE_TOPOLOGY PrimitiveTopologyType;
        PSO::RASTERIZER Rasterizer;
        PSO::VERTEX_SHADER VS;
        PSO::PIXEL_SHADER PS;
        PSO::DSV_FORMAT DSVFormat;
        PSO::RTV_FORMATS RTVFormats;
    } pipelineStateStream;

    pipelineStateStream.pRootSignature = mRootSignature->GetID3D12RootSignature();
    pipelineStateStream.InputLayout = { inputLayout, _countof(inputLayout) };
    pipelineStateStream.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pipelineStateStream.Rasterizer = RasterizerSolidBackCull();
    pipelineStateStream.VS = { vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize() };
    pipelineStateStream.PS = { pixelShaderBlob->GetBufferPointer(), pixelShaderBlob->GetBufferSize() };
    pipelineStateStream.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pipelineStateStream.RTVFormats = rtvFormats;

    D3D12_PIPELINE_STATE_STREAM_DESC pipelineStateStreamDesc = {
        sizeof(PipelineStateStream), &pipelineStateStream
    };

    ThrowIfFailed(
        gfx.GetDevice()->CreatePipelineState(&pipelineStateStreamDesc, IID_PPV_ARGS(&mPipelineState))
    );

    // Clear color will probably be set with the command list - so leave it out for now
    // mRenderWindow->set_clear_color(color[0], color[1], color[2], color[3]);

    // scissor rect is responsible for culling any pixels that are not within the dimensions of the RT
    mScissorRect = D3D12_RECT{ 0,0,LONG_MAX, LONG_MAX };

    // viewport rect is responsible for saying where to write to but it should not be outside the RT
    // also the depth buffer width/height is the same as client windows width height - currently i write like this because demo does not store the main window. idk how it will work out eventually
    // but atm it's fine
    mViewport = D3D12_VIEWPORT{ 0.0f, 0.0f, static_cast<float>(mDepthBuffer.GetWidth()), static_cast<float>(mDepthBuffer.GetHeight()), 0.0f, 1.0f };

    // represents the vertical vield of view of the camera (it looks like a cone but not really, it kind of scales shit instead)
    mFOV = 45.0f;
    camX = 0;
    camY = 0;
    camZ = -10;

    mInit = true;
}

void CUBE::UnloadContent()
{
    mInit = false;
    mGFXQueue.Flush();

    mRootSignature.reset();
    mMesh.reset();
    mPipelineState.Reset();
}

void CUBE::PrepareBuffers(GraphicsEngine& gfx)
{
    auto& copy_queue = gfx.GetCommandQueue(D3D12_COMMAND_LIST_TYPE_COPY);
    auto command_list = copy_queue.GetCommandList();

    // vertex buffer
    auto verticies = CUBE_VERTICIES();
    const UINT vertex_size = sizeof(VertexPosColor);
    const UINT vertex_bytes = verticies.size() * vertex_size;

    D3D12_HEAP_PROPERTIES vb_heap = {};
    vb_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    vb_heap.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    vb_heap.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    vb_heap.CreationNodeMask = 1;
    vb_heap.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC vb_desc = {};
    vb_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    vb_desc.Alignment = 0;
    vb_desc.Width = vertex_bytes;   // size in bytes
    vb_desc.Height = 1;
    vb_desc.DepthOrArraySize = 1;
    vb_desc.MipLevels = 1;
    vb_desc.Format = DXGI_FORMAT_UNKNOWN;
    vb_desc.SampleDesc.Count = 1;
    vb_desc.SampleDesc.Quality = 0;
    vb_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;   // required for buffers
    vb_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    GPUResource vertex_buffer = gfx.CreateCommitedResource(
        vb_heap,
        D3D12_HEAP_FLAG_NONE,
        vb_desc,
        D3D12_RESOURCE_STATE_COMMON
    );

    // index buffer
    auto indecies = CUBE_INDECIES();
    const UINT index_size = sizeof(WORD);
    const UINT index_bytes = indecies.size() * index_size;
    const DXGI_FORMAT index_buffer_format = DXGI_FORMAT_R16_UINT;


    D3D12_HEAP_PROPERTIES ib_heap = vb_heap;
    D3D12_RESOURCE_DESC ib_desc = vb_desc;
    ib_desc.Width = index_bytes;

    GPUResource index_buffer = gfx.CreateCommitedResource(
        ib_heap,
        D3D12_HEAP_FLAG_NONE,
        ib_desc,
        D3D12_RESOURCE_STATE_COMMON
    );

    // mesh
    mMesh = std::make_unique<Mesh>(std::move(vertex_buffer), std::move(index_buffer));

    // need to use the command list here to copy the buffer data using dynamic upload buffer
    mMesh->add_submesh(0, vertex_bytes, vertex_size,
        0, index_bytes, index_buffer_format);

    command_list->CopyBuffer(mMesh->vertex_buffer(), 0, verticies.data(), vertex_bytes);
    command_list->CopyBuffer(mMesh->index_buffer(), 0, indecies.data(), index_bytes);

    // keep the tracker in step with the decay to COMMON
    command_list->TransitionBarrier(mMesh->vertex_buffer(), D3D12_RESOURCE_STATE_COMMON);
    command_list->TransitionBarrier(mMesh->index_buffer(), D3D12_RESOURCE_STATE_COMMON);

    copy_queue.SubmitCommandList(std::move(command_list));
    const auto fence_value = copy_queue.Execute();
    copy_queue.WaitUntilCompletion(fence_value);
}

void CUBE::UpdateCamera()
{
    if (mKb.IsDown(Key::W)) ++camY;
    if (mKb.IsDown(Key::S)) --camY;
    if (mKb.IsDown(Key::A)) --camX;
    if (mKb.IsDown(Key::D)) ++camX;
    if (mKb.IsDown(Key::E)) ++camZ;
    if (mKb.IsDown(Key::Q)) --camZ;
}