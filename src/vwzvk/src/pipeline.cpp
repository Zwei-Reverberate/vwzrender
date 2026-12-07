#include <pipeline.h>
#include <instance.h>
#include <surface.h>
#include <log.h>

#include <format>
#include <string>

zvk::ShaderModule::~ShaderModule()
{
	destroy();
}

bool zvk::ShaderModule::create(VkDevice device, const std::uint32_t* code, std::size_t size)
{
	if (device == VK_NULL_HANDLE || code == nullptr || size < 4 || (size % 4) != 0)
	{
		VWZ_LOG_ERROR("ShaderModule::create: invalid parameters(device null / code null / size not a positive multiple of 4)");
		return false;
	}
	if (m_module != VK_NULL_HANDLE)
	{
		VWZ_LOG_WARN("ShaderModule::create: module already exists, destroying old module first");
		destroy();
	}

	VkShaderModuleCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	createInfo.codeSize = size;
	createInfo.pCode = code;

	const VkResult result = vkCreateShaderModule(device, &createInfo, nullptr, &m_module);
	if (result != VK_SUCCESS)
	{
		m_module = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create shader module: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	m_device = device;
	VWZ_LOG_INFO("Shader module created: {} bytes of SPIR-V", size);
	return true;
}

void zvk::ShaderModule::destroy()
{
	if (m_module != VK_NULL_HANDLE)
	{
		vkDestroyShaderModule(m_device, m_module, nullptr);
		m_module = VK_NULL_HANDLE;
	}
	m_device = VK_NULL_HANDLE;
}

zvk::GraphicsPipeline::~GraphicsPipeline()
{
	destroy();
}

bool zvk::GraphicsPipeline::create(VkDevice device, const ShaderModule& vert, const ShaderModule& frag,
	VkFormat colorFormat,
	std::span<const VkVertexInputBindingDescription> bindings,
	std::span<const VkVertexInputAttributeDescription> attributes,
	VkFormat depthFormat,
	std::span<const VkDescriptorSetLayout> setLayouts,
	const PipelineOptions& options,
	VkPipelineCache pipelineCache)
{
	if (device == VK_NULL_HANDLE || !vert.isValid() || !frag.isValid()
		|| (colorFormat == VK_FORMAT_UNDEFINED && !options.depthOnly)
		|| (options.depthOnly && depthFormat == VK_FORMAT_UNDEFINED))
	{
		VWZ_LOG_ERROR("GraphicsPipeline::create: invalid parameters(device / shader modules / color format)");
		return false;
	}
	if (options.extraColorFormats.size() > 3)
	{
		VWZ_LOG_ERROR("GraphicsPipeline::create: too many extra color attachments({} > 3)",
			options.extraColorFormats.size());
		return false;
	}
	for (const VkFormat extraFormat : options.extraColorFormats)
	{
		if (extraFormat == VK_FORMAT_UNDEFINED)
		{
			VWZ_LOG_ERROR("GraphicsPipeline::create: extra color format is UNDEFINED");
			return false;
		}
	}
	if (m_pipeline != VK_NULL_HANDLE)
	{
		VWZ_LOG_WARN("GraphicsPipeline::create: pipeline already exists, destroying old pipeline first");
		destroy();
	}

	VkPipelineShaderStageCreateInfo stages[2]{};
	stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	stages[0].module = vert.handle();
	stages[0].pName = "main";
	stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	stages[1].module = frag.handle();
	stages[1].pName = "main";

	VkPipelineVertexInputStateCreateInfo vertexInput{};
	vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vertexInput.vertexBindingDescriptionCount = static_cast<std::uint32_t>(bindings.size());
	vertexInput.pVertexBindingDescriptions = bindings.empty() ? nullptr : bindings.data();
	vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());
	vertexInput.pVertexAttributeDescriptions = attributes.empty() ? nullptr : attributes.data();

	VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
	inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

	VkPipelineViewportStateCreateInfo viewportState{};
	viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewportState.viewportCount = 1;
	viewportState.scissorCount = 1;
	// pViewports/pScissors stay null: they are dynamic states, set at record time

	VkPipelineRasterizationStateCreateInfo raster{};
	raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	raster.polygonMode = VK_POLYGON_MODE_FILL;
	raster.cullMode = VK_CULL_MODE_NONE;
	raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
	raster.lineWidth = 1.0f;
	if (options.depthBias)
	{
		raster.depthBiasEnable = VK_TRUE;
	}

	VkPipelineMultisampleStateCreateInfo multisample{};
	multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

	VkPipelineDepthStencilStateCreateInfo depthStencil{};
	depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	if (depthFormat != VK_FORMAT_UNDEFINED)
	{
		depthStencil.depthTestEnable = VK_TRUE;
		depthStencil.depthWriteEnable = VK_TRUE;
		depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
	}

	const std::uint32_t colorCount = options.depthOnly
		? 0u : static_cast<std::uint32_t>(1 + options.extraColorFormats.size());
	VkPipelineColorBlendAttachmentState blendAttachments[4]{};
	for (std::uint32_t i = 0; i < colorCount; ++i)
	{
		blendAttachments[i].blendEnable = VK_FALSE;
		blendAttachments[i].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
			| VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
	}

	VkPipelineColorBlendStateCreateInfo blend{};
	blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	blend.attachmentCount = colorCount;
	blend.pAttachments = colorCount > 0 ? blendAttachments : nullptr;

	VkPushConstantRange pushRange{};
	pushRange.stageFlags = options.pushConstantStages;
	pushRange.offset = 0;
	pushRange.size = options.pushConstantSize;
	VkPipelineLayoutCreateInfo layoutInfo{};
	layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layoutInfo.setLayoutCount = static_cast<std::uint32_t>(setLayouts.size());
	layoutInfo.pSetLayouts = setLayouts.empty() ? nullptr : setLayouts.data();
	layoutInfo.pushConstantRangeCount = options.pushConstantSize > 0 ? 1u : 0u;
	layoutInfo.pPushConstantRanges = options.pushConstantSize > 0 ? &pushRange : nullptr;
	const VkResult layoutResult = vkCreatePipelineLayout(device, &layoutInfo, nullptr, &m_layout);
	if (layoutResult != VK_SUCCESS)
	{
		m_layout = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create pipeline layout: {} ({})", resultName(layoutResult), static_cast<int>(layoutResult));
		return false;
	}

	VkFormat colorFormats[4]{};
	if (!options.depthOnly)
	{
		colorFormats[0] = colorFormat;
		for (std::size_t i = 0; i < options.extraColorFormats.size(); ++i)
		{
			colorFormats[i + 1] = options.extraColorFormats[i];
		}
	}
	VkPipelineRenderingCreateInfo renderingInfo{};
	renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
	renderingInfo.colorAttachmentCount = colorCount;
	renderingInfo.pColorAttachmentFormats = options.depthOnly ? nullptr : colorFormats;
	renderingInfo.depthAttachmentFormat = depthFormat;

	VkDynamicState dynamicStates[] = {
		VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS
	};
	VkPipelineDynamicStateCreateInfo dynamicState{};
	dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamicState.dynamicStateCount = options.depthBias ? 3u : 2u;
	dynamicState.pDynamicStates = dynamicStates;

	VkGraphicsPipelineCreateInfo pipelineInfo{};
	pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	pipelineInfo.pNext = &renderingInfo; // dynamic rendering: the color formats declared here must match the attachments at record time
	pipelineInfo.stageCount = 2;
	pipelineInfo.pStages = stages;
	pipelineInfo.pVertexInputState = &vertexInput;
	pipelineInfo.pInputAssemblyState = &inputAssembly;
	pipelineInfo.pViewportState = &viewportState;
	pipelineInfo.pRasterizationState = &raster;
	pipelineInfo.pMultisampleState = &multisample;
	pipelineInfo.pDepthStencilState = &depthStencil;
	pipelineInfo.pColorBlendState = &blend;
	pipelineInfo.pDynamicState = &dynamicState;
	pipelineInfo.layout = m_layout;

	const VkResult result = vkCreateGraphicsPipelines(
		device, pipelineCache, 1, &pipelineInfo, nullptr, &m_pipeline);
	if (result != VK_SUCCESS)
	{
		m_pipeline = VK_NULL_HANDLE;
		vkDestroyPipelineLayout(device, m_layout, nullptr);
		m_layout = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create graphics pipeline: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	m_device = device;
	const std::string vertexInputNote = bindings.empty()
		? std::string("no vertex buffer")
		: std::format("{} bindings / {} attributes", bindings.size(), attributes.size());
	const std::string depthNote = depthFormat == VK_FORMAT_UNDEFINED
		? std::string()
		: std::format("depth {} / ", formatName(depthFormat));
	const std::string setNote = setLayouts.empty()
		? std::string()
		: std::format("{} set layouts / ", setLayouts.size());
	const std::string colorNote = options.depthOnly
		? std::string("no color attachment(depth only)")
		: (options.extraColorFormats.empty()
			? std::format("color format {}", formatName(colorFormat))
			: std::format("color format {} + {} extra attachments(MRT)",
				formatName(colorFormat), options.extraColorFormats.size()));
	const std::string biasNote = options.depthBias
		? std::string(" + dynamic depth bias")
		: std::string();
	VWZ_LOG_INFO("Graphics pipeline created: 2 stages(vertex+fragment) / triangle list / {} / {}{}dynamic viewport/scissor / dynamic rendering {}{}",
		vertexInputNote, depthNote, setNote, colorNote, biasNote);
	return true;
}

void zvk::GraphicsPipeline::destroy()
{
	// The pipeline is derived from the layout, so it goes first
	if (m_pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(m_device, m_pipeline, nullptr);
		m_pipeline = VK_NULL_HANDLE;
	}
	if (m_layout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(m_device, m_layout, nullptr);
		m_layout = VK_NULL_HANDLE;
	}
	m_device = VK_NULL_HANDLE;
}

zvk::ComputePipeline::~ComputePipeline()
{
	destroy();
}

bool zvk::ComputePipeline::create(VkDevice device, const ShaderModule& comp,
	std::span<const VkDescriptorSetLayout> setLayouts,
	std::uint32_t pushConstantSize,
	VkPipelineCache pipelineCache)
{
	if (device == VK_NULL_HANDLE || !comp.isValid())
	{
		VWZ_LOG_ERROR("ComputePipeline::create: invalid parameters(device or shader module)");
		return false;
	}
	if (m_pipeline != VK_NULL_HANDLE)
	{
		VWZ_LOG_WARN("ComputePipeline::create: pipeline already exists, destroying old pipeline first");
		destroy();
	}

	VkPushConstantRange pushRange{};
	pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
	pushRange.offset = 0;
	pushRange.size = pushConstantSize;
	VkPipelineLayoutCreateInfo layoutInfo{};
	layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	layoutInfo.setLayoutCount = static_cast<std::uint32_t>(setLayouts.size());
	layoutInfo.pSetLayouts = setLayouts.empty() ? nullptr : setLayouts.data();
	layoutInfo.pushConstantRangeCount = pushConstantSize > 0 ? 1u : 0u;
	layoutInfo.pPushConstantRanges = pushConstantSize > 0 ? &pushRange : nullptr;
	const VkResult layoutResult = vkCreatePipelineLayout(device, &layoutInfo, nullptr, &m_layout);
	if (layoutResult != VK_SUCCESS)
	{
		m_layout = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create pipeline layout: {} ({})", resultName(layoutResult), static_cast<int>(layoutResult));
		return false;
	}

	VkComputePipelineCreateInfo pipelineInfo{};
	pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
	pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	pipelineInfo.stage.module = comp.handle();
	pipelineInfo.stage.pName = "main";
	pipelineInfo.layout = m_layout;

	const VkResult result = vkCreateComputePipelines(
		device, pipelineCache, 1, &pipelineInfo, nullptr, &m_pipeline);
	if (result != VK_SUCCESS)
	{
		m_pipeline = VK_NULL_HANDLE;
		vkDestroyPipelineLayout(device, m_layout, nullptr);
		m_layout = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create compute pipeline: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	m_device = device;
	const std::string setNote = setLayouts.empty()
		? std::string()
		: std::format("{} set layouts / ", setLayouts.size());
	const std::string pushNote = pushConstantSize > 0
		? std::format("push constants {} bytes(COMPUTE) / ", pushConstantSize)
		: std::string();
	VWZ_LOG_INFO("Compute pipeline created: single stage(compute) / {}{}vkCmdDispatch driven",
		setNote, pushNote);
	return true;
}

void zvk::ComputePipeline::destroy()
{
	if (m_pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(m_device, m_pipeline, nullptr);
		m_pipeline = VK_NULL_HANDLE;
	}
	if (m_layout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(m_device, m_layout, nullptr);
		m_layout = VK_NULL_HANDLE;
	}
	m_device = VK_NULL_HANDLE;
}
