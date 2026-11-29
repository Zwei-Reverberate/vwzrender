#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
#include <utility>
#include <copymovepolicy.h>

namespace zvk
{
	class Fence : private vwz::core::CopyMovePolicy<Fence, true>
	{
	public:
		Fence() = default;
		~Fence();

		Fence(Fence&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_fence(std::exchange(other.m_fence, VK_NULL_HANDLE))
		{
		}

		Fence& operator=(Fence&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_fence = std::exchange(other.m_fence, VK_NULL_HANDLE);
			}
			return *this;
		}

		bool create(VkDevice device, bool signaled = false);
		void destroy();

		bool isValid() const { return m_fence != VK_NULL_HANDLE; }
		VkFence handle() const { return m_fence; }
		bool wait(std::uint64_t timeoutNs = UINT64_MAX) const;
		bool reset();

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkFence m_fence = VK_NULL_HANDLE;
	};

	class Semaphore : private vwz::core::CopyMovePolicy<Semaphore, true>
	{
	public:
		Semaphore() = default;
		~Semaphore();

		Semaphore(Semaphore&& other) noexcept
			: m_device(std::exchange(other.m_device, VK_NULL_HANDLE))
			, m_semaphore(std::exchange(other.m_semaphore, VK_NULL_HANDLE))
		{
		}

		Semaphore& operator=(Semaphore&& other) noexcept
		{
			if (this != &other)
			{
				destroy();
				m_device = std::exchange(other.m_device, VK_NULL_HANDLE);
				m_semaphore = std::exchange(other.m_semaphore, VK_NULL_HANDLE);
			}
			return *this;
		}

		bool create(VkDevice device);
		void destroy();

		bool isValid() const { return m_semaphore != VK_NULL_HANDLE; }
		VkSemaphore handle() const { return m_semaphore; }

	private:
		VkDevice m_device = VK_NULL_HANDLE;
		VkSemaphore m_semaphore = VK_NULL_HANDLE;
	};
}