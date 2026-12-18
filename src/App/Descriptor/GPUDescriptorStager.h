#pragma once

#include <cstdint>
#include <memory>
#include <queue>
#include <functional>

#include <d3d12.h>
#include <wrl/client.h>

#include "App/Engine/Device.h"
#include "Tools/ViewPtr.h"
#include "App/Common/Defs.h"

class CommandList;
class RootSignature;

class GPUDescriptorStager
{
public:

    GPUDescriptorStager(
        Device& device,
        D3D12_DESCRIPTOR_HEAP_TYPE type, 
        UINT numDescriptorsPerHeap = 1024);

    void StageDescriptors(UINT root_table_index, UINT offset_in_table, UINT num_descriptors, const D3D12_CPU_DESCRIPTOR_HANDLE srcDesc);

    void CommitForDraw(CommandList& commandList);
    void CommitForDispatch(CommandList& commandList);

    D3D12_GPU_DESCRIPTOR_HANDLE CopyDescriptor(CommandList& commandList, D3D12_CPU_DESCRIPTOR_HANDLE cpu_descriptor);

    void ParseRootSignature(const RootSignature& rootsig);

    // reset used descriptors. This should only be done only when the command queue is not referencing any descs.
    void Reset();

private:

    void CommitStagedDescriptors(CommandList& commandList, std::function<void(ID3D12GraphicsCommandList*, UINT, D3D12_GPU_DESCRIPTOR_HANDLE)> setfunc);

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> RequestDescriptorHeap();

    // Compute the number of stale descriptors that need to be copied
    // to GPU visible descriptor heap.
    uint32_t ComputeStaleDescriptorCount() const;

    //A structure that represents a descriptor table entry in the root signature.
    struct RootParameter
    {
        RootParameter()
            :size(0), begin(nullptr)
        { }

        void Reset() {
            size = 0;
            begin = nullptr;
        }

        uint32_t size;
        D3D12_CPU_DESCRIPTOR_HANDLE* begin;
    };

    Device& mDevice;

    // data for creating new GPU heaps + stride
    D3D12_DESCRIPTOR_HEAP_TYPE mGPUHeapType;
    uint32_t                   mGPUHeapSize;
    uint32_t                   mIncrementSize;

    // staged CPU side descriptor handles
    std::unique_ptr<D3D12_CPU_DESCRIPTOR_HANDLE[]> mStagedHandles;

    // root signature representation
    RootParameter mRootParams[ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX];
    uint32_t mRootTableBitMap;
    uint32_t mStaleTableBitMap;
    uint32_t mRootParameterCount;
    bool mRootSignatureParsed;

    // heaps
    std::queue<Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>> mAllHeaps;
    std::queue<Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>> mReusableHeaps;

    // current
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mCurrentHeap;
    D3D12_GPU_DESCRIPTOR_HANDLE mCurrentGPUHandle;
    D3D12_CPU_DESCRIPTOR_HANDLE mCurrentCPUHandle;
    uint32_t                    mCurrentHeapFreeHandles;
};