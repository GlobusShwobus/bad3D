#include "Demo/Demo.h"

#include <algorithm>

#include "Graphics/Engine/GraphicsEngine.h"

CUBE::CUBE(GraphicsEngine& gfx)
	:mGFXQueue(gfx.GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT))
{
    LoadContent(gfx);
}

CUBE::~CUBE() {
	mGFXQueue.Flush();
	UnloadContent();
}

void CUBE::OnResize(uint32_t width, uint32_t height)
{
    //mGFXQueue.Flush(); // not 100% correct. the whole GFX should flush. I think. IDFK actually.

    // width = std::max(1, width);
    // height = std::max(1, height);

    // resize screen dependent resources
    // create depth buffer

    D3D12_CLEAR_VALUE optimizedClearValue = {};
    optimizedClearValue.Format = DXGI_FORMAT_D32_FLOAT;
    optimizedClearValue.DepthStencil = { 1.0f,0 };

    D3D12_HEAP_PROPERTIES heap_property = easy::heap_property_default();
    D3D12_RESOURCE_DESC resource_desc = easy::resource_desc_texture2d(width, height, DXGI_FORMAT_D32_FLOAT, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

    mDepthBuffer = create_commited_resource(
        mDevice.get(),
        heap_property,
        resource_desc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        D3D12_HEAP_FLAG_NONE,
        &optimizedClearValue
    );

    // update the depth stencil view
    D3D12_DEPTH_STENCIL_VIEW_DESC dsv_view = easy::resource_view_textured2d_DSV(DXGI_FORMAT_D32_FLOAT, 0);

    mDevice->CreateDepthStencilView(mDepthBuffer.Get(), &dsv_view, mDSVHeap->GetCPUDescriptorHandleForHeapStart());
}

void CUBE::OnEvent(const Event& event)
{
    switch (event.type)
    {
    case Event::Type::KEY_DOWN:
        mKb.Set(event.key.key, true);
        if (event.key.key == Key::F11 && !event.key.repeat)
        {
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

void CUBE::UpdateCamera()
{
    if (mKb.IsDown(Key::W)) ++camY;
    if (mKb.IsDown(Key::S)) --camY;
    if (mKb.IsDown(Key::A)) --camX;
    if (mKb.IsDown(Key::D)) ++camX;
    if (mKb.IsDown(Key::E)) ++camZ;
    if (mKb.IsDown(Key::Q)) --camZ;
}