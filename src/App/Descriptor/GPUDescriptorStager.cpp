#include <App/Descriptor/GPUDescriptorStager.h>

#include <assert.h>
#include <stdexcept>

#include "D3D12/CommandList.h"
#include "App/Pipeline/RootSignature.h"
#include "App/Common/ThrowIfFailed.h"

GPUDescriptorStager::GPUDescriptorStager(
	Device& device,
	D3D12_DESCRIPTOR_HEAP_TYPE type,
	UINT numDescriptorsPerHeap = 1024
)
	: mDevice(device)
	, mGPUHeapType(type)
	, mGPUHeapSize(numDescriptorsPerHeap)
	, mIncrementSize(UNINITALIZED_UINT32)
	, mRootTableBitMap(UNINITALIZED_UINT32)
	, mStaleTableBitMap(UNINITALIZED_UINT32)
	, mRootParameterCount(UNINITALIZED_UINT32)
	, mRootSignatureParsed(false)
	, mCurrentGPUHandle{ UNINITALIZED_UINT64 }
	, mCurrentCPUHandle{ UNINITALIZED_UINT64 }
	, mCurrentHeapFreeHandles(0)
{
	// the only two GPU visible type heaps
	if (mGPUHeapType != D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV &&
		mGPUHeapType != D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER) {
		throw std::invalid_argument{ "Invalid heap type for GPU visible heaps" };
	}

	mIncrementSize = mDevice.GetDescriptorHandleIncrementSize(mGPUHeapType);

	mStagedHandles = std::make_unique<D3D12_CPU_DESCRIPTOR_HANDLE[]>(mGPUHeapSize);
}

void GPUDescriptorStager::StageDescriptors(
	UINT root_table_index,
	UINT offset_in_table,
	UINT num_descriptors,
	const D3D12_CPU_DESCRIPTOR_HANDLE srcDesc
)
{
	if (!mRootSignatureParsed)
		throw std::runtime_error{"operations without parsing a root signature are invalid"};

	if (root_table_index >= mRootParameterCount || 
		!(mRootTableBitMap & (1u << root_table_index)))
		throw std::out_of_range{"root_table_index is not a valid table in the root signature"};

	RootParameter& rootparameter = mRootParams[root_table_index];

	if ((offset_in_table + num_descriptors) > rootparameter.size)
		throw std::length_error{ "number of descriptors exeeds the number expected by the tabelerino" };

	// keep in mind since the table cache is mapped to the handle cache, the handle cache is written here as well
	D3D12_CPU_DESCRIPTOR_HANDLE* dstDescriptor = (rootparameter.begin + offset_in_table);
	for (UINT i = 0; i < num_descriptors; ++i)
		dstDescriptor[i].ptr = srcDesc.ptr + (SIZE_T(i) * mIncrementSize);

	// Set the root parameter index bit to make sure the descriptor table at that index is bound to the command list.
	mStaleTableBitMap |= (1 << root_table_index);
}

void GPUDescriptorStager::CommitStagedDescriptors(CommandList& commandList, std::function<void(ID3D12GraphicsCommandList*, UINT, D3D12_GPU_DESCRIPTOR_HANDLE)> setfunc)
{
	if (!mRootSignatureParsed)
		throw std::runtime_error{ "operations without parsing a root signature are invalid" };

	// Compute the number of descriptors that need to be copied 
	uint32_t numDescriptorsToCommit = ComputeStaleDescriptorCount();

	// if nothing to do
	if (numDescriptorsToCommit == 0)
		return;

	// if the current heap is null or not enough space in it, request a new one and importantly (re)set the descriptor heap
	if (!mCurrentHeap || mCurrentHeapFreeHandles < numDescriptorsToCommit)
	{
		mCurrentHeap = RequestDescriptorHeap();
		mCurrentCPUHandle = mCurrentHeap->GetCPUDescriptorHandleForHeapStart();
		mCurrentGPUHandle = mCurrentHeap->GetGPUDescriptorHandleForHeapStart();
		mCurrentHeapFreeHandles = mGPUHeapSize;

		commandList.set_descriptor_heap(mGPUHeapType, mCurrentHeap.Get());

		// when changing the heap, all descriptors must be copied over, obviously because the new heap is new
		mStaleTableBitMap = mRootTableBitMap;
	}

	// copy staged descriptors to the shader visible heap and set the graphics/compute root descriptor table
	for (uint32_t bits = mStaleTableBitMap; bits != 0; bits &= bits - 1) {
		DWORD index;
		_BitScanForward(&index, bits);

		const uint32_t srcSize = mRootParams[index].size;
		D3D12_CPU_DESCRIPTOR_HANDLE* srcHandle = mRootParams[index].begin;

		uint32_t destSizes[] = { srcSize };
		D3D12_CPU_DESCRIPTOR_HANDLE destHandles[] = { mCurrentCPUHandle };
	
		mDevice->CopyDescriptors(
			1,             // how many destinations
			destHandles,   // destinations
			destSizes,     // sizes of all destinations, here this number must be == how many destinations
			srcSize,       // source size
			srcHandle,	   // source source
			nullptr,       // if many sources then sizes of sources
			mGPUHeapType   // type
		);

		setfunc(commandList.get_graphics_command_list(), static_cast<UINT>(index), mCurrentGPUHandle);
		mCurrentCPUHandle.ptr = mCurrentCPUHandle.ptr + (static_cast<uint64_t>(srcSize) * mIncrementSize);
		mCurrentGPUHandle.ptr = mCurrentGPUHandle.ptr + (static_cast<uint64_t>(srcSize) * mIncrementSize);
		mCurrentHeapFreeHandles -= srcSize;
	}

	// everything is commited
	mStaleTableBitMap = 0;
}

void GPUDescriptorStager::CommitForDraw(CommandList& commandList)
{
	CommitStagedDescriptors(commandList, &ID3D12GraphicsCommandList::SetGraphicsRootDescriptorTable);
}

void GPUDescriptorStager::CommitForDispatch(CommandList& commandList)
{
	CommitStagedDescriptors(commandList, &ID3D12GraphicsCommandList::SetComputeRootDescriptorTable);
}

D3D12_GPU_DESCRIPTOR_HANDLE GPUDescriptorStager::CopyDescriptor(CommandList& commandList, D3D12_CPU_DESCRIPTOR_HANDLE cpu_descriptor)
{
	if (!mRootSignatureParsed)
		throw std::runtime_error{ "operations without parsing a root signature are invalid" };

	if (!mCurrentHeap || mCurrentHeapFreeHandles < 1)
	{
		mCurrentHeap = RequestDescriptorHeap();
		mCurrentCPUHandle = mCurrentHeap->GetCPUDescriptorHandleForHeapStart();
		mCurrentGPUHandle = mCurrentHeap->GetGPUDescriptorHandleForHeapStart();
		mCurrentHeapFreeHandles = mGPUHeapSize;

		commandList.set_descriptor_heap(mGPUHeapType, mCurrentHeap.Get());

		// When updating the descriptor heap on the command list, all descriptor
		// tables must be (re)recopied to the new descriptor heap (not just
		// the stale descriptor tables).
		mStaleTableBitMap = mRootTableBitMap;
	}

	D3D12_GPU_DESCRIPTOR_HANDLE hGPU = mCurrentGPUHandle;
	mDevice->CopyDescriptorsSimple(
		1,
		mCurrentCPUHandle,
		cpu_descriptor,
		mGPUHeapType
	);

	mCurrentCPUHandle.ptr = mCurrentCPUHandle.ptr + (1ull * mIncrementSize);
	mCurrentGPUHandle.ptr = mCurrentGPUHandle.ptr + (1ull * mIncrementSize);
	mCurrentHeapFreeHandles -= 1;

	return hGPU;
}

void GPUDescriptorStager::ParseRootSignature(const RootSignature& rootsig)
{
	// clean out the previous layout
	
	//for (RootParameter& param : mRootParams)
	//	param.Reset();
	//
	//std::fill_n(mStagedHandles.get(), mGPUHeapSize, D3D12_CPU_DESCRIPTOR_HANDLE{ 0 });

	mStaleTableBitMap = 0;

	mRootTableBitMap = (mGPUHeapType == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
		? rootsig.GetDescriptorTableBitMap()
		: rootsig.GetSamplerTableBitMap();

	mRootParameterCount = rootsig.GetParameterCount();

	uint32_t offset = 0;
	for (uint32_t bits = mRootTableBitMap; bits != 0; bits &= bits - 1) { // brian kernighan's bit manip trick
		DWORD index;
		_BitScanForward(&index, bits);

		const UINT num_descriptors = rootsig.GetNumDescriptorsForTable(index);

		if (num_descriptors > mGPUHeapSize - offset)
			throw std::length_error{ "past the end" };

		mRootParams[index].size = num_descriptors;
		mRootParams[index].begin = mStagedHandles.get() + offset;
		offset += num_descriptors;
	}

	mRootSignatureParsed = true;
}

void GPUDescriptorStager::Reset()
{
	mReusableHeaps = mAllHeaps;
	mCurrentHeap.Reset();
	mCurrentCPUHandle = { UNINITALIZED_UINT64 };
	mCurrentGPUHandle = { UNINITALIZED_UINT64 };
	mCurrentHeapFreeHandles = 0;
	mRootTableBitMap = 0;
	mStaleTableBitMap = 0;

	// reset the table cache (whole thing, not just param count)
	for (int i = 0; i < ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX; i++)
		mRootParams[i].Reset();
}

Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> GPUDescriptorStager::RequestDescriptorHeap()
{
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap;

	if (!mReusableHeaps.empty())
	{
		descriptorHeap = mReusableHeaps.front();
		mReusableHeaps.pop();
	}
	else {
		descriptorHeap = mDevice.CreateDescriptorHeap(mGPUHeapType, mGPUHeapSize, true);
		mAllHeaps.push(descriptorHeap);
	}

	return descriptorHeap;
}

uint32_t GPUDescriptorStager::ComputeStaleDescriptorCount() const
{	
	// compute the numer of handles that need to be updated
	uint32_t num_stale_descriptors = 0;
	for (uint32_t bits = mStaleTableBitMap; bits != 0; bits &= bits - 1) {
		DWORD index;
		_BitScanForward(&index, bits);
		num_stale_descriptors += mRootParams[index].size;
	}

	return num_stale_descriptors;
}
