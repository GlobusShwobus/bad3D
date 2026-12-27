#pragma once

#include <d3d12.h>

template <typename T, D3D12_PIPELINE_STATE_SUBOBJECT_TYPE TypeValue>
struct alignas(void*) PipelineStateSubobject
{
	PipelineStateSubobject() = default;

	PipelineStateSubobject(const T& value)
		: object(value) {
	}

	PipelineStateSubobject& operator=(const T& value) {
		object = value;
		return *this;
	}

	D3D12_PIPELINE_STATE_SUBOBJECT_TYPE Type = TypeValue;
	T object{};
};

static constexpr D3D12_RASTERIZER_DESC RasterizerSolidBackCull() noexcept 
{
	D3D12_RASTERIZER_DESC desc = {};
	desc.FillMode = D3D12_FILL_MODE_SOLID;
	desc.CullMode = D3D12_CULL_MODE_BACK; // clockwise is front
	desc.DepthClipEnable = TRUE;          // zero-init would disable clipping
	D3D12_RASTERIZER_DESC ass{};
	return desc;
}

static constexpr D3D12_INPUT_ELEMENT_DESC InputElementPosition(
	UINT                       semantic_index,
	DXGI_FORMAT                format,
	UINT                       input_slot = 0U,
	UINT                       aligned_byte_offset = D3D12_APPEND_ALIGNED_ELEMENT,
	D3D12_INPUT_CLASSIFICATION input_class = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	UINT                       instance_step_rate = 0U
) noexcept
{
	return D3D12_INPUT_ELEMENT_DESC{ "POSITION",  semantic_index , format , input_slot , aligned_byte_offset , input_class , instance_step_rate };
}

static constexpr D3D12_INPUT_ELEMENT_DESC InputElementColor(
	UINT                       semantic_index,
	DXGI_FORMAT                format,
	UINT                       input_slot = 0U,
	UINT                       aligned_byte_offset = D3D12_APPEND_ALIGNED_ELEMENT,
	D3D12_INPUT_CLASSIFICATION input_class = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	UINT                       instance_step_rate = 0U
) noexcept
{
	return D3D12_INPUT_ELEMENT_DESC{ "COLOR",  semantic_index , format , input_slot , aligned_byte_offset , input_class , instance_step_rate };
}

namespace PSO
{
	using ROOT_SIGNATURE = PipelineStateSubobject<
		ID3D12RootSignature*, 
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE
	>;

	using INPUT_LAYOUT = PipelineStateSubobject<
		D3D12_INPUT_LAYOUT_DESC,
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT
	>;

	using PRIMITIVE_TOPOLOGY = PipelineStateSubobject<
		D3D12_PRIMITIVE_TOPOLOGY_TYPE, 
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY
	>;

	using VERTEX_SHADER = PipelineStateSubobject<
		D3D12_SHADER_BYTECODE,
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS
	>;

	using PIXEL_SHADER = PipelineStateSubobject<
		D3D12_SHADER_BYTECODE, 
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS
	>;

	using DSV_FORMAT = PipelineStateSubobject<
		DXGI_FORMAT, 
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT
	>;

	using RTV_FORMATS = PipelineStateSubobject<
		D3D12_RT_FORMAT_ARRAY, 
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS
	>;

	using RASTERIZER = PipelineStateSubobject<
		D3D12_RASTERIZER_DESC,
		D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER
	>;
}