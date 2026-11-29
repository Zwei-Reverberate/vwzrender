#include <demo/demo7.h>
#include <demo/demo2.h>
#include <demo/demobudget.h>
#include <swapchain.h>
#include <sync.h>
#include <log.h>
#include <instance.h>
#include <surface.h>
#include <physicaldevice.h>
#include <device.h>
#include <command.h>

void demo::Demo7::runVkPresent()
{
	VWZ_LOG_INFO("");
	VWZ_LOG_INFO("---- 交换链与呈现(--vk-present) ----");

	zvk::InstanceConfig config{};
	config.appName = "VulkanBase";
	config.appVersion = VK_MAKE_API_VERSION(0, 0, 7, 0);
	zvk::Instance instance;
	if (!instance.create(config))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: instance=FAILED");
		return;
	}

	zwin::Application app{ 0, nullptr };
	bool resizeRequested = false;
	auto window = createDemoWindow("第 7 课：交换链与呈现", &resizeRequested);
	if (window == nullptr)
	{
		return;
	}

	const zwin::NativeWindow native = window->nativeWindow();
	zvk::Surface surface;
	if (!surface.create(instance.handle(), static_cast<HWND>(native.window), static_cast<HINSTANCE>(native.instance)))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: surface=FAILED");
		return;
	}
	VWZ_LOG_INFO("窗口就绪(显示) + Surface 就位");

	const std::vector<zvk::PhysicalDeviceInfo> devices = zvk::enumeratePhysicalDevices(instance.handle());
	zvk::DeviceSelection selection;
	if (!zvk::selectPhysicalDevice(surface.handle(), devices, selection))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: selection=FAILED");
		return;
	}
	zvk::Device device;
	if (!device.create(selection.handle, selection))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: device=FAILED");
		return;
	}
	const VkQueue graphicsQueue = device.graphicsQueue();
	const VkQueue presentQueue = device.presentQueue();
	VWZ_LOG_INFO("设备就绪: 图形族 [{}] / 呈现族 [{}]", selection.graphicsFamily, selection.presentFamily);

	zvk::Swapchain swapchain;
	if (!swapchain.create(device.handle(), selection.handle, surface.handle(),
		selection.graphicsFamily, selection.presentFamily, 1920, 1080))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: swapchain=FAILED");
		return;
	}

	// One render semaphore per swapchain image: a binary semaphore may only be re-signaled
	// after the image it was presented with has been re-acquired(its present wait completed).
	std::vector<zvk::Semaphore> renderSemaphores;
	const auto ensureRenderSemaphores = [&]() -> bool
	{
		if (renderSemaphores.size() == swapchain.imageCount())
		{
			return true;
		}
		device.waitIdle();
		for (zvk::Semaphore& semaphore : renderSemaphores)
		{
			semaphore.destroy();
		}
		renderSemaphores.clear();
		renderSemaphores.resize(swapchain.imageCount());
		for (zvk::Semaphore& semaphore : renderSemaphores)
		{
			if (!semaphore.create(device.handle()))
			{
				return false;
			}
		}
		return true;
	};
	if (!ensureRenderSemaphores())
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: sync=FAILED");
		return;
	}

	std::uint64_t frame = 0;
	std::uint64_t recreates = 0;
	std::uint64_t presents = 0;
	bool presentOk = true;
	bool firstFrameLogged = false;
	const auto recreateIfNeeded = [&]() -> bool
	{
		if (!resizeRequested)
		{
			return true;
		}
		resizeRequested = false;
		VkSurfaceCapabilitiesKHR caps{};
		vkGetPhysicalDeviceSurfaceCapabilitiesKHR(selection.handle, surface.handle(), &caps);
		if (caps.currentExtent.width == 0 || caps.currentExtent.height == 0)
		{
			return false;
		}
		if (caps.currentExtent.width == swapchain.extent().width && caps.currentExtent.height == swapchain.extent().height)
		{
			return true;
		}
		device.waitIdle();
		if (!swapchain.create(device.handle(), selection.handle, surface.handle(),
			selection.graphicsFamily, selection.presentFamily,
			caps.currentExtent.width, caps.currentExtent.height))
		{
			return false;
		}
		++recreates;
		return true;
	};

	constexpr std::uint32_t kFramesInFlight = 2;
	zvk::Fence fences[kFramesInFlight];
	zvk::Semaphore acquireSemaphores[kFramesInFlight];
	for (std::uint32_t i = 0; i < kFramesInFlight; ++i)
	{
		if (!fences[i].create(device.handle(), true)
			|| !acquireSemaphores[i].create(device.handle()))
		{
			VWZ_LOG_ERROR("VK-PRESENT SUMMARY: sync=FAILED");
			return;
		}
	}
	zvk::CommandPool pool;
	if (!pool.create(device.handle(), selection.graphicsFamily))
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: pool=FAILED");
		return;
	}
	const std::vector<VkCommandBuffer> cmdBuffers = pool.allocate(kFramesInFlight);
	if (cmdBuffers.size() != kFramesInFlight)
	{
		VWZ_LOG_ERROR("VK-PRESENT SUMMARY: cmdbuf=FAILED");
		return;
	}
	VWZ_LOG_INFO("同步与命令就绪: 帧在飞={} 围栏={} 信号量={}", kFramesInFlight, kFramesInFlight, kFramesInFlight + renderSemaphores.size());


	VWZ_LOG_INFO("帧循环开始({};ESC 退出)……", demo::demoLoopBudgetText());
	const auto loopStart = std::chrono::steady_clock::now();
	const auto loopBudget = demo::demoLoopBudget();

	while (window->processEvents())
	{
		if (std::chrono::steady_clock::now() - loopStart > loopBudget)
		{
			VWZ_LOG_INFO("  帧预算到,结束循环");
			break;
		}

		(void)recreateIfNeeded();
		if (!ensureRenderSemaphores())
		{
			presentOk = false;
			break;
		}
		const std::uint32_t slot = static_cast<std::uint32_t>(frame % kFramesInFlight);
		if (!fences[slot].wait())
		{
			presentOk = false;
			break;
		}

		std::uint32_t imageIndex = 0;
		VkResult result = vkAcquireNextImageKHR(device.handle(), swapchain.handle(), UINT64_MAX, acquireSemaphores[slot].handle(), VK_NULL_HANDLE, &imageIndex);
		if (result == VK_ERROR_OUT_OF_DATE_KHR)
		{
			resizeRequested = true;
			continue;
		}
		if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
		{
			VWZ_LOG_ERROR("  图像获取失败: {} ({})", zvk::resultName(result), static_cast<int>(result));
			presentOk = false;
			break;
		}
		if (result == VK_SUBOPTIMAL_KHR)
		{
			resizeRequested = true;
		}

		fences[slot].reset();

		const VkCommandBuffer cmd = cmdBuffers[slot];
		vkResetCommandBuffer(cmd, 0);
		VkCommandBufferBeginInfo beginInfo{};
		beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkBeginCommandBuffer(cmd, &beginInfo);

		const VkImage image = swapchain.images()[imageIndex];
		const VkImageSubresourceRange range{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

		VkImageMemoryBarrier toTransfer{};
		toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toTransfer.image = image;
		toTransfer.subresourceRange = range;
		toTransfer.srcAccessMask = 0;
		toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			0, 0, nullptr, 0, nullptr, 1, &toTransfer);

		const float drift = static_cast<float>(frame % 150) / 150.0f;
		VkClearColorValue clearColor{};
		clearColor.float32[0] = 0.25f + 0.10f * drift;
		clearColor.float32[1] = 0.55f + 0.20f * drift;
		clearColor.float32[2] = 0.95f - 0.10f * drift;
		clearColor.float32[3] = 1.0f;
		vkCmdClearColorImage(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clearColor, 1, &range);

		VkImageMemoryBarrier toPresent{};
		toPresent.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		toPresent.image = image;
		toPresent.subresourceRange = range;
		toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		toPresent.dstAccessMask = 0;
		vkCmdPipelineBarrier(cmd,
			VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
			0, 0, nullptr, 0, nullptr, 1, &toPresent);

		vkEndCommandBuffer(cmd);

		VkSubmitInfo submitInfo{};
		submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		const VkSemaphore waitSemaphores[] = { acquireSemaphores[slot].handle() };
		const VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_TRANSFER_BIT };
		submitInfo.waitSemaphoreCount = 1;
		submitInfo.pWaitSemaphores = waitSemaphores;
		submitInfo.pWaitDstStageMask = waitStages;
		submitInfo.commandBufferCount = 1;
		submitInfo.pCommandBuffers = &cmd;
		const VkSemaphore signalSemaphores[] = { renderSemaphores[imageIndex].handle() };
		submitInfo.signalSemaphoreCount = 1;
		submitInfo.pSignalSemaphores = signalSemaphores;
		result = vkQueueSubmit(graphicsQueue, 1, &submitInfo, fences[slot].handle());
		if (result != VK_SUCCESS)
		{
			VWZ_LOG_ERROR("  提交失败: {} ({})", zvk::resultName(result), static_cast<int>(result));
			presentOk = false;
			break;
		}

		VkPresentInfoKHR presentInfo{};
		presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = signalSemaphores;
		presentInfo.swapchainCount = 1;
		VkSwapchainKHR swapchains[] = { swapchain.handle() };
		presentInfo.pSwapchains = swapchains;
		presentInfo.pImageIndices = &imageIndex;
		result = vkQueuePresentKHR(presentQueue, &presentInfo);
		if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
		{
			resizeRequested = true;
		}
		else if (result != VK_SUCCESS)
		{
			VWZ_LOG_ERROR("  呈现失败: {} ({})", zvk::resultName(result), static_cast<int>(result));
			presentOk = false;
			break;
		}

		if (!firstFrameLogged)
		{
			firstFrameLogged = true;
			VWZ_LOG_INFO("  首帧呈现: 交换链图像 {} -> present 完成(首个 GPU 输出)", imageIndex);
		}
		++presents;
		++frame;
	}

	VWZ_LOG_INFO("  帧循环结束: 共呈现 {} 帧,重建 {} 次", presents, recreates);
	VWZ_LOG_INFO("校验层消息: {} 条错误 / {} 条警告", instance.errorCount(), instance.warningCount());
	VWZ_LOG_INFO("VK-PRESENT SUMMARY: swapchain={} format={} mode={} extent={}x{} images={} frames={} recreates={} present={} validation={}",
		swapchain.isValid() ? "OK" : "FAILED",
		zvk::formatName(swapchain.format()),
		zvk::presentModeName(swapchain.presentMode()),
		swapchain.extent().width, swapchain.extent().height,
		swapchain.imageCount(),
		presents, recreates,
		presentOk ? "OK" : "FAILED",
		instance.validationEnabled() ? "ON" : "OFF");

	VWZ_LOG_INFO("---- 收尾:按依赖逆序销毁 ----");
	device.waitIdle();
	for (std::uint32_t i = 0; i < kFramesInFlight; ++i)
	{
		fences[i].destroy();
		acquireSemaphores[i].destroy();
	}
	for (zvk::Semaphore& semaphore : renderSemaphores)
	{
		semaphore.destroy();
	}
	pool.destroy();
	swapchain.destroy();
	device.destroy();
	surface.destroy();
	window.reset();
	instance.destroy();
	VWZ_LOG_INFO("全部对象已销毁");
}

void demo::Demo7::runImpl()
{
	runVkPresent();
}