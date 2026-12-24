#pragma once

#include <d3d12.h>

struct FrameContext {
	ID3D12Resource* RTVResource;
	D3D12_CPU_DESCRIPTOR_HANDLE RTVHandle;
};