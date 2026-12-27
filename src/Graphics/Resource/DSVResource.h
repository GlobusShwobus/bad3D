#pragma once

#include <d3d12.h>

#include "Graphics/Engine/GraphicsEngine.h"
#include "Graphics/Resource/GPUResource.h"
#include "Graphics/Descriptor/CPUDescriptorRange.h"

class DSVResource {
public:

    explicit DSVResource(GraphicsEngine& gfx, uint32_t width, uint32_t height) 
        :mGFX(gfx),mWidth(width), mHeight(height)
    {
        Resize(width, height);
    }

    // caller guarantees the GPU is no longer using the old buffer
    void Resize(uint32_t width, uint32_t height) {
        D3D12_HEAP_PROPERTIES heap_property = {};
        heap_property.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap_property.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
        heap_property.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
        heap_property.CreationNodeMask = 1;
        heap_property.VisibleNodeMask = 1;

        D3D12_RESOURCE_DESC resource_desc = {};
        resource_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        resource_desc.Alignment = 0;          // runtime picks (64 KB here)
        resource_desc.Width = width;
        resource_desc.Height = height;
        resource_desc.DepthOrArraySize = 1;
        resource_desc.MipLevels = 1;          // 0 would allocate a full mip chain
        resource_desc.Format = DXGI_FORMAT_D32_FLOAT;
        resource_desc.SampleDesc.Count = 1;   // zero-init gives 0, which is invalid
        resource_desc.SampleDesc.Quality = 0;
        resource_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        resource_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        D3D12_CLEAR_VALUE optimizedClearValue = {};
        optimizedClearValue.Format = DXGI_FORMAT_D32_FLOAT;
        optimizedClearValue.DepthStencil = { 1.0f, 0 };

        mResource = mGFX.CreateCommitedResource(
            heap_property,
            D3D12_HEAP_FLAG_NONE,
            resource_desc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &optimizedClearValue
        );


        if (mDescriptor.IsNull()) // on first call
            mDescriptor = mGFX.RequestCPUVisibleDescriptors(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1);
        
        D3D12_DEPTH_STENCIL_VIEW_DESC view = {};
        view.Format = DXGI_FORMAT_D32_FLOAT;
        view.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        view.Texture2D.MipSlice = 0;
        view.Flags = D3D12_DSV_FLAG_NONE;

        mGFX.GetDevice()->CreateDepthStencilView(mResource.GetID3D12Resource(), &view, mDescriptor.GetHandle(0));
   
        mWidth = width;
        mHeight = height;
    }

    uint32_t GetWidth() const noexcept {
        return mWidth;
    }

    uint32_t GetHeight() const noexcept {
        return mHeight;
    }

    ID3D12Resource* GetID3D12Resource() const noexcept {
        return mResource.GetID3D12Resource();
    }

    D3D12_CPU_DESCRIPTOR_HANDLE DSV() const noexcept {
        return mDescriptor.GetHandle(0);
    }

private:
    GraphicsEngine& mGFX;
    GPUResource mResource;
    uint32_t mWidth;
    uint32_t mHeight;
    CPUDescriptorRange mDescriptor;
};