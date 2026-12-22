#include "Graphics/Resource/GPUResource.h"

#include <stdexcept>

#include "Graphics/Common/Defs.h"

GPUResource::GPUResource(
    Microsoft::WRL::ComPtr<ID3D12Resource> resource
)
    : mResource(resource)
    , mAddress{ UNINITALIZED_UINT64 }
{
    if (!mResource)
        throw std::invalid_argument("nullptr");

    mAddress = mResource->GetGPUVirtualAddress();
}