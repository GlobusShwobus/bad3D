#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include "Graphics/Common/Defs.h"

struct SerializedRootSignatureProduct
{
	Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature;
	Microsoft::WRL::ComPtr<ID3DBlob> root_blob;
};


class RootSignature
{
public:
	RootSignature(ID3D12Device* device, const std::wstring& file);

	RootSignature(SerializedRootSignatureProduct serialized_root_signature);

	ID3D12RootSignature* GetID3D12RootSignature() const noexcept {
		return mRootSig.Get();
	}

	uint32_t GetDescriptorTableBitMap() const noexcept {
		return mDescriptorTableBitMap;
	}

	uint32_t GetSamplerTableBitMap() const noexcept {
		return mSamplerTableBitMap;
	}

	uint32_t GetParameterCount() const noexcept {
		return mParameterCount;
	}

	uint32_t GetNumDescriptorsForTable(uint32_t root_index) const noexcept;

protected:

	void DeserializedInfoExtraction(const Microsoft::WRL::ComPtr<ID3DBlob>& blob);

private:
	Microsoft::WRL::ComPtr<ID3D12RootSignature> mRootSig;

	uint32_t mNumDescriptorsPerTable[ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX];
	uint32_t mDescriptorTableBitMap;
	uint32_t mSamplerTableBitMap;

	uint32_t mParameterCount;
};


class RootSignatureBuilder
{
public:

	RootSignatureBuilder()
		:mDwordCost(0), mRootCounter(0)
	{
	}

	uint32_t AddConstants(D3D12_SHADER_VISIBILITY shader_visibility, uint32_t shader_register, uint32_t num32BitValues, uint32_t register_space = 0U);
	uint32_t AddConstants(const D3D12_ROOT_PARAMETER1& constant);

	uint32_t AddDescriptor(D3D12_ROOT_PARAMETER_TYPE type, D3D12_SHADER_VISIBILITY shader_visibility, uint32_t shader_register, uint32_t register_space = 0U, D3D12_ROOT_DESCRIPTOR_FLAGS flags = D3D12_ROOT_DESCRIPTOR_FLAG_NONE);
	uint32_t AddDescriptor(const D3D12_ROOT_PARAMETER1& descriptor);

	uint32_t AddDescriptorTable(D3D12_SHADER_VISIBILITY shader_visibility, const std::vector<D3D12_DESCRIPTOR_RANGE1>& ranges);

	void AddStaticSampler(const D3D12_STATIC_SAMPLER_DESC& sampler);

	uint32_t GetSignatureCost() const noexcept {
		return mDwordCost;
	}

	uint32_t GetMaximumSignatureCost() const noexcept {
		return ROOT_SIGNATURE_DWORD_VALUE_MAX;
	}

	bool IsLimitReached() const noexcept {
		return GetSignatureCost() == GetMaximumSignatureCost();
	}

	uint32_t GetParameterCount() const noexcept {
		return mRootCounter;
	}

	SerializedRootSignatureProduct Build(ID3D12Device* device, const std::wstring& name, D3D12_ROOT_SIGNATURE_FLAGS flags) const;

private:

	uint32_t AddRegularParam(const D3D12_ROOT_PARAMETER1& param);

	struct RegularParam {
		D3D12_ROOT_PARAMETER1 param;
		uint32_t root_index;
	};

	struct RangeParam {
		std::vector<D3D12_DESCRIPTOR_RANGE1> range;
		D3D12_SHADER_VISIBILITY visiblity;
		uint32_t root_index;
	};

	std::vector<RegularParam> mRegularParams;
	std::vector<RangeParam> mRangeParams;
	std::vector<D3D12_STATIC_SAMPLER_DESC> mStaticSamplers;

	uint32_t mRootCounter;
	uint32_t mDwordCost;
};


void WriteBlobToFile(ID3DBlob* blob, const std::wstring& path);