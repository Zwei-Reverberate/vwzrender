#include <swapchain.h>
#include <log.h>
#include <algorithm>
#include <format>
#include <instance.h>
#include <surface.h>

bool isPreferredFormat(const VkSurfaceFormatKHR& format)
{
	return format.format == VK_FORMAT_B8G8R8A8_SRGB
		&& format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
}

VkCompositeAlphaFlagBitsKHR pickCompositeAlpha(VkCompositeAlphaFlagsKHR supported)
{
	const VkCompositeAlphaFlagBitsKHR candidates[] =
	{
		VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
		VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
		VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
	};
	for (const VkCompositeAlphaFlagBitsKHR candidate : candidates)
	{
		if ((supported & candidate) != 0)
		{
			return candidate;
		}
	}
	return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
}


zvk::Swapchain::~Swapchain()
{
	destroy();
}

bool zvk::Swapchain::create(VkDevice device, VkPhysicalDevice physicalDevice, VkSurfaceKHR surface,
	std::uint32_t graphicsFamily, std::uint32_t presentFamily, std::uint32_t width, std::uint32_t height)

{
	if (device == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE || surface == VK_NULL_HANDLE)
	{
		VWZ_LOG_ERROR("Swapchain::create: invalid parameters(device/physicalDevice/surface is null)");
		return false;
	}
	const bool rebuilding = (m_swapchain != VK_NULL_HANDLE);
	const VkExtent2D oldExtent = m_info.extent;

	VkSurfaceCapabilitiesKHR caps{};
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &caps);

	std::uint32_t formatCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
	std::vector<VkSurfaceFormatKHR> formats(formatCount);
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());

	std::uint32_t modeCount = 0;
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, nullptr);
	std::vector<VkPresentModeKHR> modes(modeCount);
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, modes.data());

	if (formats.empty() || modes.empty())
	{
		VWZ_LOG_ERROR("Failed to create swapchain: surface has no available formats or present modes");
		return false;
	}

	VkSurfaceFormatKHR chosen = formats[0];
	if (chosen.format == VK_FORMAT_UNDEFINED)
	{
		chosen.format = VK_FORMAT_B8G8R8A8_UNORM;
	}
	for (const VkSurfaceFormatKHR& candidate : formats)
	{
		if (isPreferredFormat(candidate))
		{
			chosen = candidate;
			break;
		}
	}

	VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
	if (std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_FIFO_KHR) == modes.end())
	{
		presentMode = modes[0];
	}

	VkExtent2D extent = caps.currentExtent;
	if (extent.width == 0xFFFFFFFFu)
	{
		extent.width = std::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
		extent.height = std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
	}

	std::uint32_t imageCount = caps.minImageCount + 1;
	if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount)
	{
		imageCount = caps.maxImageCount;
	}

	VkSwapchainCreateInfoKHR createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	createInfo.surface = surface;
	createInfo.minImageCount = imageCount;
	createInfo.imageFormat = chosen.format;
	createInfo.imageColorSpace = chosen.colorSpace;
	createInfo.imageExtent = extent;
	createInfo.imageArrayLayers = 1;
	createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	createInfo.preTransform = caps.currentTransform;
	createInfo.compositeAlpha = pickCompositeAlpha(caps.supportedCompositeAlpha);
	createInfo.presentMode = presentMode;
	createInfo.clipped = VK_TRUE;
	createInfo.oldSwapchain = m_swapchain;

	if (graphicsFamily != presentFamily)
	{
		const std::uint32_t families[] = { graphicsFamily, presentFamily };
		createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		createInfo.queueFamilyIndexCount = 2;
		createInfo.pQueueFamilyIndices = families;
	}
	else
	{
		createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}

	VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;
	const VkResult result = vkCreateSwapchainKHR(device, &createInfo, nullptr, &newSwapchain);
	if (result != VK_SUCCESS)
	{
		VWZ_LOG_ERROR("Failed to create swapchain: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	if (rebuilding)
	{
		for (const VkImageView view : m_views)
		{
			vkDestroyImageView(device, view, nullptr);
		}
		m_views.clear();
		vkDestroySwapchainKHR(device, m_swapchain, nullptr);
	}
	m_device = device;
	m_swapchain = newSwapchain;

	std::uint32_t actualCount = 0;
	vkGetSwapchainImagesKHR(device, m_swapchain, &actualCount, nullptr);
	m_images.resize(actualCount);
	vkGetSwapchainImagesKHR(device, m_swapchain, &actualCount, m_images.data());

	m_views.assign(m_images.size(), VK_NULL_HANDLE);
	for (std::size_t i = 0; i < m_images.size(); ++i)
	{
		VkImageViewCreateInfo viewInfo{};
		viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		viewInfo.image = m_images[i];
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.format = chosen.format;
		viewInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		const VkResult viewResult = vkCreateImageView(device, &viewInfo, nullptr, &m_views[i]);
		if (viewResult != VK_SUCCESS)
		{
			VWZ_LOG_ERROR("Failed to create swapchain image view: {} ({})", resultName(viewResult), static_cast<int>(viewResult));
			for (const VkImageView view : m_views)
			{
				if (view != VK_NULL_HANDLE)
				{
					vkDestroyImageView(device, view, nullptr);
				}
			}
			m_views.clear();
			vkDestroySwapchainKHR(device, m_swapchain, nullptr);
			m_swapchain = VK_NULL_HANDLE;
			m_images.clear();
			return false;
		}
	}

	m_info.format = chosen.format;
	m_info.colorSpace = chosen.colorSpace;
	m_info.presentMode = presentMode;
	m_info.extent = extent;
	m_info.imageCount = actualCount;

	if (rebuilding)
	{
		VWZ_LOG_INFO("Swapchain recreated: {}x{} -> {}x{}, images {}", oldExtent.width, oldExtent.height, extent.width, extent.height, actualCount);
	}
	else
	{
		VWZ_LOG_INFO("Swapchain ready: format {} + {} / mode {} / extent {}x{} / images {}",
			formatName(chosen.format), colorSpaceName(chosen.colorSpace),
			presentModeName(presentMode), extent.width, extent.height, actualCount);
	}
	VWZ_LOG_INFO("Swapchain image views created: {} (2D color attachment)", m_views.size());
	return true;
}

void zvk::Swapchain::destroy()
{
	for (const VkImageView view : m_views)
	{
		if (view != VK_NULL_HANDLE)
		{
			vkDestroyImageView(m_device, view, nullptr);
		}
	}
	m_views.clear();
	if (m_swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(m_device, m_swapchain, nullptr);
		m_swapchain = VK_NULL_HANDLE;
	}
	m_images.clear();
	m_info = SwapchainInfo{};
	m_device = VK_NULL_HANDLE;
}