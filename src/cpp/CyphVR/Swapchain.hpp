#pragma once

#include <CyphVR/fwd.hpp>
#include <CyphVR/Utils.hpp>

#include <CyphGPU/CommandContext.hpp>
#include <CyphGPU/fwd.hpp>
#include <glm/glm.hpp>
#include <openxr/openxr.hpp>
#include <optional>
#include <vulkan/vulkan.hpp>

namespace cvr
{
class Swapchain final : public std::enable_shared_from_this<Swapchain>
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		/// Required.
		vk::Format format CVR_REQUIRED;
		/// Required.
		glm::uvec2 extent CVR_REQUIRED;
		/// Required.
		xr::SwapchainUsageFlags usages CVR_REQUIRED;
		/// Optional. Default: 1.
		vk::SampleCountFlagBits samples{vk::SampleCountFlagBits::e1};
	};

	[[nodiscard]]
	static SwapchainPtr create(const DeviceSessionPtr& device_session, Desc&& desc);

	explicit Swapchain(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc);

	Swapchain(const Swapchain&) = delete;
	Swapchain(Swapchain&&) = delete;

	Swapchain& operator=(const Swapchain&) = delete;
	Swapchain& operator=(Swapchain&&) = delete;

	~Swapchain();

	[[nodiscard]]
	const DeviceSessionPtr& getDeviceSession() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	uint32_t getImageCount() const;

	[[nodiscard]]
	const xr::Swapchain& getHandle();

	cgpu::ImagePtr acquireImage();
	void releaseImage();

private:
	DeviceSessionPtr m_device_session;
	cgpu::DeviceSessionPtr m_gpu_device_session;

	Desc m_desc;

	xr::DispatchLoaderDynamic& m_dispatcher;

	vk::ImageLayout m_xr_layout{};

	xr::Swapchain m_handle{};
	std::vector<std::unique_ptr<cgpu::Image>> m_images{};

	std::optional<uint32_t> m_acquired_image{};

	cgpu::CommandContext m_layout_change_cmd_ctx;

	void createSwapchain();
};
}
