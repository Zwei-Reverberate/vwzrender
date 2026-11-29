#include <sync.h>
#include <device.h>
#include <instance.h>
#include <log.h>

zvk::Fence::~Fence()
{
	destroy();
}

bool zvk::Fence::create(VkDevice device, bool signaled)
{
	if (device == VK_NULL_HANDLE)
	{
		VWZ_LOG_ERROR("Fence::create: invalid device");
		return false;
	}
	if (m_fence != VK_NULL_HANDLE)
	{
		VWZ_LOG_WARN("Fence::create: fence already exists, destroying old fence first");
		destroy();
	}

	VkFenceCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	// Created signaled: the first frame slot "pretends" a previous submit happened, so its first wait passes immediately
	createInfo.flags = signaled ? VK_FENCE_CREATE_SIGNALED_BIT : 0;
	const VkResult result = vkCreateFence(device, &createInfo, nullptr, &m_fence);
	if (result != VK_SUCCESS)
	{
		m_fence = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create fence: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	m_device = device;
	return true;
}

void zvk::Fence::destroy()
{
	if (m_fence != VK_NULL_HANDLE)
	{
		vkDestroyFence(m_device, m_fence, nullptr);
		m_fence = VK_NULL_HANDLE;
	}
	m_device = VK_NULL_HANDLE;
}

bool zvk::Fence::wait(std::uint64_t timeoutNs) const
{
	const VkResult result = vkWaitForFences(m_device, 1, &m_fence, VK_TRUE, timeoutNs);
	if (result != VK_SUCCESS)
	{
		VWZ_LOG_ERROR("Fence wait failed: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}
	return true;
}

bool zvk::Fence::reset()
{
	const VkResult result = vkResetFences(m_device, 1, &m_fence);
	if (result != VK_SUCCESS)
	{
		VWZ_LOG_ERROR("Fence reset failed: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}
	return true;
}

zvk::Semaphore::~Semaphore()
{
	destroy();
}

bool zvk::Semaphore::create(VkDevice device)
{
	if (device == VK_NULL_HANDLE)
	{
		VWZ_LOG_ERROR("Semaphore::create: invalid device");
		return false;
	}
	if (m_semaphore != VK_NULL_HANDLE)
	{
		VWZ_LOG_WARN("Semaphore::create: semaphore already exists, destroying old semaphore first");
		destroy();
	}

	VkSemaphoreCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	const VkResult result = vkCreateSemaphore(device, &createInfo, nullptr, &m_semaphore);
	if (result != VK_SUCCESS)
	{
		m_semaphore = VK_NULL_HANDLE;
		VWZ_LOG_ERROR("Failed to create semaphore: {} ({})", resultName(result), static_cast<int>(result));
		return false;
	}

	m_device = device;
	return true;
}

void zvk::Semaphore::destroy()
{
	if (m_semaphore != VK_NULL_HANDLE)
	{
		vkDestroySemaphore(m_device, m_semaphore, nullptr);
		m_semaphore = VK_NULL_HANDLE;
	}
	m_device = VK_NULL_HANDLE;
}