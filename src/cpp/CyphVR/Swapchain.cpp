// clang-format off
// ReSharper disable CppUnusedIncludeDirective
#include <vulkan/vulkan.hpp>
#include <openxr/openxr_platform.h>
// ReSharper restore CppUnusedIncludeDirective
// clang-format on

#include "Swapchain.hpp"

#include <CyphVR/ContextSession.hpp>
#include <CyphVR/Device.hpp>
#include <CyphVR/DeviceSession.hpp>

#include <cassert>
#include <CyphGPU/CommandRecorder.hpp>
#include <CyphGPU/DeviceSession.hpp>
#include <CyphGPU/Image.hpp>
#include <format>
#include <mutex>
#include <ranges>
#include <tracy/Tracy.hpp>

namespace
{
vk::ImageUsageFlags2KHR toVk(xr::SwapchainUsageFlags xr_usages)
{
	vk::ImageUsageFlags2KHR vk_usages{};

#define CVR_MAP(xr_usage, vk_usage)                        \
	if (xr_usages & xr::SwapchainUsageFlagBits::xr_usage)  \
	{                                                      \
		vk_usages |= vk::ImageUsageFlagBits2KHR::vk_usage; \
	}

	CVR_MAP(ColorAttachment, eColorAttachment)
	CVR_MAP(DepthStencilAttachment, eDepthStencilAttachment)
	CVR_MAP(UnorderedAccess, eStorage)
	CVR_MAP(TransferSrc, eTransferSrc)
	CVR_MAP(TransferDst, eTransferDst)
	CVR_MAP(Sampled, eSampled)
	CVR_MAP(InputAttachmentBitKHR, eInputAttachment)

#undef CVR_MAP

	return vk_usages;
}
}

cvr::SwapchainPtr cvr::Swapchain::create(const DeviceSessionPtr& device_session, Desc&& desc)
{
	return std::make_shared<Swapchain>(PrivateKey{}, device_session, std::move(desc));
}

cvr::Swapchain::Swapchain(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc):
	m_device_session{device_session},
	m_gpu_device_session{m_device_session->getDesc().gpu_device_session},
	m_desc{std::move(desc)},
	m_dispatcher{m_device_session->getDispatcher()},
	m_layout_change_cmd_ctx{m_gpu_device_session}
{
	createSwapchain();
}

cvr::Swapchain::~Swapchain()
{
	m_images.clear();
	m_handle.destroy(m_dispatcher);
}

const cvr::DeviceSessionPtr& cvr::Swapchain::getDeviceSession() const
{
	return m_device_session;
}

const cvr::Swapchain::Desc& cvr::Swapchain::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::Swapchain::getDispatcher() const
{
	return m_dispatcher;
}

uint32_t cvr::Swapchain::getImageCount() const
{
	return static_cast<uint32_t>(m_images.size());
}

const xr::Swapchain& cvr::Swapchain::getHandle()
{
	return m_handle;
}

cgpu::ImagePtr cvr::Swapchain::acquireImage()
{
	ZoneScoped;

	assert(!m_acquired_image);

	{
		xr::SwapchainImageAcquireInfo acquire_info;

		std::unique_lock lock{*m_device_session->getGPUQueue()};
		m_acquired_image = m_handle.acquireSwapchainImage(acquire_info, m_dispatcher);
	}

	cgpu::ImagePtr image = {shared_from_this(), m_images[*m_acquired_image].get()};

	{
		xr::SwapchainImageWaitInfo wait_info;
		wait_info.timeout = xr::Duration::infinite();

		m_handle.waitSwapchainImage(wait_info, m_dispatcher);
	}

	image->setLayoutInitialized(false);

	return image;
}

void cvr::Swapchain::releaseImage()
{
	ZoneScoped;

	assert(m_acquired_image);

	cgpu::ImagePtr image = {shared_from_this(), m_images[*m_acquired_image].get()};

	{
		cgpu::CommandRecorder cmd_rec = m_layout_change_cmd_ctx.createRecorder(m_device_session->getGPUQueue());

		auto aspects = cgpu::getAspects(m_desc.format);

		if (!image->isLayoutInitialized())
		{
			if (aspects & vk::ImageAspectFlagBits::eColor)
			{
				cmd_rec.clearColorImage({
					.image = image,
					.color_value = glm::vec4{0.0f, 0.0f, 0.0f, 0.0f},
				});
			}
			else
			{
				cmd_rec.clearDepthStencilImage({
					.image = image,
					.depth_value =
						aspects & vk::ImageAspectFlagBits::eDepth ?
							0.0f :
							std::optional<float>{},
					.stencil_value =
						aspects & vk::ImageAspectFlagBits::eStencil ?
							0:
							std::optional<uint32_t>{},
				});
			}
		}

		cmd_rec.manualLayoutTransition({
			.entries = {{
				{
					.image = image,
					.src_layout = vk::ImageLayout::eGeneral,
					.dst_layout =
						aspects & vk::ImageAspectFlagBits::eColor ?
							vk::ImageLayout::eColorAttachmentOptimal :
							vk::ImageLayout::eDepthStencilAttachmentOptimal,
				},
			}},
		});

		cmd_rec.submit();
	}

	m_layout_change_cmd_ctx.finish();

	{
		xr::SwapchainImageReleaseInfo release_info;

		std::unique_lock lock{*m_device_session->getGPUQueue()};
		m_handle.releaseSwapchainImage(release_info, m_dispatcher);
	}

	m_acquired_image = std::nullopt;
}

void cvr::Swapchain::createSwapchain()
{
	auto base_usages =
		xr::SwapchainUsageFlagBits::MutableFormat |
		xr::SwapchainUsageFlagBits::TransferDst; // For clear when image was not touched.

	xr::SwapchainCreateInfo swapchain_info;
	swapchain_info.createFlags = {};
	swapchain_info.usageFlags = m_desc.usages | base_usages;
	swapchain_info.format = static_cast<int64_t>(m_desc.format);
	swapchain_info.sampleCount = static_cast<uint32_t>(m_desc.samples);
	swapchain_info.width = m_desc.extent.x;
	swapchain_info.height = m_desc.extent.y;
	swapchain_info.faceCount = 1;
	swapchain_info.arraySize = static_cast<uint32_t>(m_device_session->getDevice()->getViewConfigViews().size());
	swapchain_info.mipCount = 1;

	m_handle = m_device_session->getHandle().createSwapchain(swapchain_info, m_dispatcher);

	auto swapchain_images = m_handle.enumerateSwapchainImagesToVector<xr::SwapchainImageVulkanKHR>(m_dispatcher);
	m_images.reserve(swapchain_images.size());
	for (auto [i, swapchain_image] : std::views::enumerate(swapchain_images))
	{
		std::string name = std::format("Swapchain image {}", i);
		m_gpu_device_session->getHandle().setDebugUtilsObjectNameEXT(static_cast<vk::Image>(swapchain_image.image), name, m_gpu_device_session->getDispatcher());

		m_images.emplace_back(
			cgpu::Image::createUnique(
				m_gpu_device_session,
				{
					.name = std::move(name),
					.format = m_desc.format,
					.extent = {m_desc.extent, 1},
					.usages = toVk(m_desc.usages),
					.layers = swapchain_info.arraySize,
					.existing_handle = {{
						.image = swapchain_image.image,
						.layout_initialized = true,
					}},
				}
			)
		);
	}
}
