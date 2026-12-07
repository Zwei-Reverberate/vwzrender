#pragma once
#include <vulkan/vulkan.h>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <copymovepolicy.h>

namespace zvk
{
	class ShaderModule : private vwz::core::CopyMovePolicy<ShaderModule, true>
	{
	public:
		ShaderModule() = default;
		~ShaderModule();

		ShaderModule(ShaderModule&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_module(std::exchange(other.m_module, VK_NULL_HANDLE))
		{
		}

		ShaderModule& operator=(ShaderModule&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_module = std::exchange(other.m_module, VK_NULL_HANDLE);
			}
			return *this;
		}

		// code: SPIR-V word stream (embedded by the build), size in bytes and a multiple of 4
		bool create(VkDevice device, const std::uint32_t* code, std::size_t size);
		void destroy();

		bool isValid() const { return m_module != VK_NULL_HANDLE; }
		VkShaderModule handle() const { return m_module; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkShaderModule m_module = VK_NULL_HANDLE;
	};

	// Optional pipeline capabilities, all off by default:
	//  - depthOnly: pure-depth pipeline with no color attachment (shadow maps);
	//  - depthBias: dynamic depth bias (VK_DYNAMIC_STATE_DEPTH_BIAS), values set at record time;
	//  - pushConstantSize: push constant range in bytes (0 = none). The range's stage
	//    flags must match the stages that actually read it, or validation fails;
	//  - extraColorFormats: additional color attachments (fragment locations 1..N), at most 3.
	struct PipelineOptions
	{
		bool depthOnly = false;
		bool depthBias = false;
		std::uint32_t pushConstantSize = 0;
		VkShaderStageFlags pushConstantStages = VK_SHADER_STAGE_VERTEX_BIT;
		std::span<const VkFormat> extraColorFormats = {};
	};

	class GraphicsPipeline : private vwz::core::CopyMovePolicy<GraphicsPipeline, true>
	{
	public:
		GraphicsPipeline() = default;
		~GraphicsPipeline();

		GraphicsPipeline(GraphicsPipeline&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_pipeline(std::exchange(other.m_pipeline, VK_NULL_HANDLE))
			, m_layout(std::exchange(other.m_layout, VK_NULL_HANDLE))
		{
		}

		GraphicsPipeline& operator=(GraphicsPipeline&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_pipeline = std::exchange(other.m_pipeline, VK_NULL_HANDLE);
				m_layout = std::exchange(other.m_layout, VK_NULL_HANDLE);
			}
			return *this;
		}

		// Empty bindings/attributes = no vertex buffer (vertices hard-coded in the shader);
		// depthFormat UNDEFINED = no depth test; empty setLayouts = no descriptors.
		// Viewport/scissor are dynamic states: values are set at record time, so the
		// pipeline survives a swapchain recreation without being rebuilt.
		bool create(VkDevice device, const ShaderModule& vert, const ShaderModule& frag,
			VkFormat colorFormat,
			std::span<const VkVertexInputBindingDescription> bindings = {},
			std::span<const VkVertexInputAttributeDescription> attributes = {},
			VkFormat depthFormat = VK_FORMAT_UNDEFINED,
			std::span<const VkDescriptorSetLayout> setLayouts = {},
			const PipelineOptions& options = {},
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);
		void destroy();

		bool isValid() const { return m_pipeline != VK_NULL_HANDLE; }
		VkPipeline handle() const { return m_pipeline; }
		VkPipelineLayout layout() const { return m_layout; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkPipeline m_pipeline = VK_NULL_HANDLE;
		VkPipelineLayout m_layout = VK_NULL_HANDLE;
	};

	class ComputePipeline : private vwz::core::CopyMovePolicy<ComputePipeline, true>
	{
	public:
		ComputePipeline() = default;
		~ComputePipeline();

		ComputePipeline(ComputePipeline&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_pipeline(std::exchange(other.m_pipeline, VK_NULL_HANDLE))
			, m_layout(std::exchange(other.m_layout, VK_NULL_HANDLE))
		{
		}

		ComputePipeline& operator=(ComputePipeline&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_pipeline = std::exchange(other.m_pipeline, VK_NULL_HANDLE);
				m_layout = std::exchange(other.m_layout, VK_NULL_HANDLE);
			}
			return *this;
		}

		bool create(VkDevice device, const ShaderModule& comp,
			std::span<const VkDescriptorSetLayout> setLayouts = {},
			std::uint32_t pushConstantSize = 0,
			VkPipelineCache pipelineCache = VK_NULL_HANDLE);
		void destroy();

		bool isValid() const { return m_pipeline != VK_NULL_HANDLE; }
		VkPipeline handle() const { return m_pipeline; }
		VkPipelineLayout layout() const { return m_layout; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkPipeline m_pipeline = VK_NULL_HANDLE;
		VkPipelineLayout m_layout = VK_NULL_HANDLE;
	};
}
