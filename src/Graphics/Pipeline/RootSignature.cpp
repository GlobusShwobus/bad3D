#include "Graphics/Pipeline/RootSignature.h"

#include <assert.h>
#include <stdexcept>

#include "Graphics/Common/ThrowIfFailed.h"
#include "Graphics/Common/Defs.h"

static uint32_t ParamDWORDCost(const D3D12_ROOT_PARAMETER1& param)
{
	switch (param.ParameterType)
	{
	case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE:
		return 1;
	case D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS:
		return param.Constants.Num32BitValues;
	case D3D12_ROOT_PARAMETER_TYPE_CBV:
	case D3D12_ROOT_PARAMETER_TYPE_SRV:
	case D3D12_ROOT_PARAMETER_TYPE_UAV:
		return 2;
	}
	return 0; // never happens but...
}

void WriteBlobToFile(ID3DBlob* blob, const std::wstring& path)
{
	if (!blob)
		throw std::invalid_argument{ "blob nullptr" };

	ThrowIfFailed(
		D3DWriteBlobToFile(blob, path.c_str(), TRUE)
	);
}

RootSignature::RootSignature(ID3D12Device* device, const std::wstring& file)
	:mNumDescriptorsPerTable({})
	, mDescriptorTableBitMap(0)
	, mSamplerTableBitMap(0)
	, mParameterCount(0)
{
	if (!device)
		throw std::invalid_argument{ "Device nullptr" };

	Microsoft::WRL::ComPtr<ID3DBlob> blob;

	ThrowIfFailed(
		D3DReadFileToBlob(file.c_str(), &blob)
	);

	ThrowIfFailed(
		device->CreateRootSignature(
			0,
			blob->GetBufferPointer(),
			blob->GetBufferSize(),
			IID_PPV_ARGS(&mRootSig)
		)
	);

	DeserializedInfoExtraction(blob);
}

RootSignature::RootSignature(SerializedRootSignatureProduct serialized_root_signature)
	:mRootSig(serialized_root_signature.root_signature)
	, mNumDescriptorsPerTable({})
	, mDescriptorTableBitMap(0)
	, mSamplerTableBitMap(0)
	, mParameterCount(0)
{
	if (!mRootSig)
		throw std::invalid_argument{ "nullptr root sig" };

	DeserializedInfoExtraction(serialized_root_signature.root_blob);
}

uint32_t RootSignature::GetNumDescriptorsForTable(uint32_t root_index) const noexcept
{
	assert(root_index < mParameterCount);
	return mNumDescriptorsPerTable[root_index];
}

void RootSignature::DeserializedInfoExtraction(const Microsoft::WRL::ComPtr<ID3DBlob>& blob)
{
	if (!blob)
		throw std::invalid_argument{ "nullptr blob" };

	// read the layout of the blob
	Microsoft::WRL::ComPtr<ID3D12VersionedRootSignatureDeserializer> deser;
	ThrowIfFailed(
		D3D12CreateVersionedRootSignatureDeserializer(
			blob->GetBufferPointer(),
			blob->GetBufferSize(),
			IID_PPV_ARGS(&deser)
		)
	);

	// extract root sig desc
	const D3D12_VERSIONED_ROOT_SIGNATURE_DESC* versioned = nullptr;

	ThrowIfFailed(
		deser->GetRootSignatureDescAtVersion(D3D_ROOT_SIGNATURE_VERSION_1_1, &versioned)
	);

	const D3D12_ROOT_SIGNATURE_DESC1& desc = versioned->Desc_1_1;

	if (desc.NumParameters > ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX)
		throw std::invalid_argument{ "invalid root parameter count" };


	mParameterCount = desc.NumParameters;
	mSamplerTableBitMap = 0;
	mDescriptorTableBitMap = 0;

	// iterate over the whole top level root signature description
	// the class only caches info if the parameter is a table, otherwise descriptors are inlined
	// the positions of tables in the parameter array are stored as bits in bit maps (the tables may also be 2 different kinds)
	for (uint32_t param = 0; param < mParameterCount; param++)
	{
		const D3D12_ROOT_PARAMETER1& root_param = desc.pParameters[param];

		if (root_param.ParameterType != D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE)
			continue; // inline CBV/SRV/UAV and root constants do no need descriptors

		const D3D12_ROOT_DESCRIPTOR_TABLE1& root_table = root_param.DescriptorTable;

		// keep track of sampler descriptor tables separately from CBV_SRV_UAV descriptor tables
		if (root_table.pDescriptorRanges->RangeType == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER)
			mSamplerTableBitMap |= (1u << param);
		else
			mDescriptorTableBitMap |= (1u << param);

		for (uint32_t table_range = 0; table_range < root_table.NumDescriptorRanges; ++table_range) {
			// the description allocations should be contiguous
			assert(root_table.pDescriptorRanges[table_range].OffsetInDescriptorsFromTableStart == D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND);
			mNumDescriptorsPerTable[param] += root_table.pDescriptorRanges[table_range].NumDescriptors;
		}
	}
}

uint32_t RootSignatureBuilder::AddConstants(D3D12_SHADER_VISIBILITY shader_visibility, uint32_t shader_register, uint32_t num32BitValues, uint32_t register_space)
{
	D3D12_ROOT_PARAMETER1 desc{};
	desc.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	desc.ShaderVisibility = shader_visibility;
	desc.Constants.Num32BitValues = num32BitValues;
	desc.Constants.ShaderRegister = shader_register;
	desc.Constants.RegisterSpace = register_space;

	return AddConstants(desc);
}

uint32_t RootSignatureBuilder::AddConstants(const D3D12_ROOT_PARAMETER1& constant)
{
	if (constant.ParameterType != D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS)
		throw std::invalid_argument{ "invalid parameter type" };

	return AddRegularParam(constant);
}

uint32_t RootSignatureBuilder::AddDescriptor(D3D12_ROOT_PARAMETER_TYPE type, D3D12_SHADER_VISIBILITY shader_visibility, uint32_t shader_register, uint32_t register_space, D3D12_ROOT_DESCRIPTOR_FLAGS flags)
{
	D3D12_ROOT_PARAMETER1 desc{};
	desc.ParameterType = type;
	desc.ShaderVisibility = shader_visibility;
	desc.Descriptor.RegisterSpace = register_space;
	desc.Descriptor.ShaderRegister = shader_register;
	desc.Descriptor.Flags = flags;
	return AddDescriptor(desc);
}

uint32_t RootSignatureBuilder::AddDescriptor(const D3D12_ROOT_PARAMETER1& descriptor)
{
	if (descriptor.ParameterType != D3D12_ROOT_PARAMETER_TYPE_CBV &&
		descriptor.ParameterType != D3D12_ROOT_PARAMETER_TYPE_SRV &&
		descriptor.ParameterType != D3D12_ROOT_PARAMETER_TYPE_UAV)
	{
		throw std::invalid_argument{ "invalid parameter type" };
	}
	return AddRegularParam(descriptor);
}

uint32_t RootSignatureBuilder::AddDescriptorTable(D3D12_SHADER_VISIBILITY shader_visibility, const std::vector<D3D12_DESCRIPTOR_RANGE1>& ranges)
{
	if (ranges.empty())
		throw std::invalid_argument{ "empty ranges not allowed" };

	if (mRootCounter >= ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX)
		throw std::length_error{ "more than 32 root parameters (bitmask limit)" };

	if (mDwordCost + 1 > ROOT_SIGNATURE_DWORD_VALUE_MAX) // +1 for table value
		throw std::length_error{ "root signature exceeds 64 DWORDs" };
	mDwordCost += 1;

	auto root_index = mRootCounter;

	mRangeParams.emplace_back(
		RangeParam{ ranges, shader_visibility, mRootCounter++ }
	);

	return root_index;
}

void RootSignatureBuilder::AddStaticSampler(const D3D12_STATIC_SAMPLER_DESC& sampler)
{
	// two static samplers may not share register+space with overlapping visibility
	for (const auto& e : mStaticSamplers)
	{
		const bool same_slot = e.ShaderRegister == sampler.ShaderRegister && e.RegisterSpace == sampler.RegisterSpace;
		const bool overlap = e.ShaderVisibility == D3D12_SHADER_VISIBILITY_ALL
			|| sampler.ShaderVisibility == D3D12_SHADER_VISIBILITY_ALL
			|| e.ShaderVisibility == sampler.ShaderVisibility;
		if (same_slot && overlap)
			throw std::invalid_argument{ "static sampler register/space already in use" };
	}
	mStaticSamplers.push_back(sampler);
}

SerializedRootSignatureProduct RootSignatureBuilder::Build(ID3D12Device* device, const std::wstring& name, D3D12_ROOT_SIGNATURE_FLAGS flags) const
{
	if (!device)
		throw std::invalid_argument{ "Device nullptr" };

	// extract params data
	std::vector<D3D12_ROOT_PARAMETER1> param_array(mRootCounter);

	// first copy over the basic shit
	for (const auto& rparam : mRegularParams)
		param_array[rparam.root_index] = rparam.param;

	// secondly copy over the table shit
	for (const auto& rparam : mRangeParams) {
		D3D12_ROOT_PARAMETER1 param{};
		param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		param.ShaderVisibility = rparam.visiblity;
		param.DescriptorTable.NumDescriptorRanges = uint32_t(rparam.range.size());
		param.DescriptorTable.pDescriptorRanges = rparam.range.data();

		param_array[rparam.root_index] = param;
	}

	D3D12_ROOT_SIGNATURE_DESC1 root_desc{};
	root_desc.NumParameters = static_cast<uint32_t>(param_array.size());
	root_desc.pParameters = param_array.data();
	root_desc.NumStaticSamplers = static_cast<uint32_t>(mStaticSamplers.size());
	root_desc.pStaticSamplers = mStaticSamplers.data();
	root_desc.Flags = flags;

	// serialize
	D3D12_VERSIONED_ROOT_SIGNATURE_DESC versioned{};
	versioned.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
	versioned.Desc_1_1 = root_desc;

	Microsoft::WRL::ComPtr<ID3DBlob> blob, error;
	HRESULT hr = D3D12SerializeVersionedRootSignature(&versioned, &blob, &error);
	if (FAILED(hr) && error)
		OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));

	ThrowIfFailed(hr);

	Microsoft::WRL::ComPtr<ID3D12RootSignature> root_sig;
	ThrowIfFailed(
		device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root_sig))
	);

	root_sig->SetName(name.c_str());

	return SerializedRootSignatureProduct{
		std::move(root_sig),
		std::move(blob)
	};
}

uint32_t RootSignatureBuilder::AddRegularParam(const D3D12_ROOT_PARAMETER1& param)
{
	if (mRootCounter >= ROOT_SIGNATURE_ROOT_PARAMETER_COUNT_MAX)
		throw std::length_error{ "more than 32 root parameters (bitmask limit)" };

	const uint32_t param_cost = ParamDWORDCost(param);
	if (mDwordCost + param_cost > ROOT_SIGNATURE_DWORD_VALUE_MAX)
		throw std::length_error{ "root signature exceeds 64 DWORDs" };
	mDwordCost += param_cost;

	auto root_index = mRootCounter;

	mRegularParams.emplace_back(
		RegularParam{ param, mRootCounter++ }
	);

	return root_index;
}
