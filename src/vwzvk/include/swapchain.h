#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
#include <utility>
#include <vector>
#include <copymovepolicy.h>

namespace zvk
{
	struct SwapchainInfo
	{
		VkFormat format = VK_FORMAT_UNDEFINED;
		VkColorSpaceKHR colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
		VkExtent2D extent{ 0, 0 };
		std::uint32_t imageCount = 0;
	};

	class Swapchain : private vwz::core::CopyMovePolicy<Swapchain, true>
	{
	public:
		Swapchain() = default;
		~Swapchain();

		Swapchain(Swapchain&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_swapchain(std::exchange(other.m_swapchain, VK_NULL_HANDLE))
			, m_images(std::move(other.m_images))
			, m_views(std::move(other.m_views))
			, m_info(std::exchange(other.m_info, SwapchainInfo{}))
		{
		}

		Swapchain& operator=(Swapchain&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_swapchain = std::exchange(other.m_swapchain, VK_NULL_HANDLE);
				m_images = std::move(other.m_images);
				m_views = std::move(other.m_views);
				m_info = std::exchange(other.m_info, SwapchainInfo{});
			}
			return *this;
		}

		bool create(VkDevice device, VkPhysicalDevice physicalDevice, VkSurfaceKHR surface,
			std::uint32_t graphicsFamily, std::uint32_t presentFamily,
			std::uint32_t width, std::uint32_t height);
		void destroy();

		bool isValid() const { return m_swapchain != VK_NULL_HANDLE; }
		VkSwapchainKHR handle() const { return m_swapchain; }
		const SwapchainInfo& info() const { return m_info; }
		const std::vector<VkImage>& images() const { return m_images; }
		const std::vector<VkImageView>& imageViews() const { return m_views; }
		std::uint32_t imageCount() const { return m_info.imageCount; }
		VkFormat format() const { return m_info.format; }
		VkPresentModeKHR presentMode() const { return m_info.presentMode; }
		VkExtent2D extent() const { return m_info.extent; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
		std::vector<VkImage> m_images;
		std::vector<VkImageView> m_views;
		SwapchainInfo m_info{};
	};
}