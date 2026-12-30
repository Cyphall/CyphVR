// clang-format off
// ReSharper disable CppUnusedIncludeDirective
#include <vulkan/vulkan.hpp>
#include <openxr/openxr_platform.h>
// ReSharper restore CppUnusedIncludeDirective
// clang-format on

#include "DeviceSession.hpp"

#include <CyphVR/Layer/ILayer.hpp>
#include <CyphVR/ReferenceSpace.hpp>

#include <cassert>
#include <CyphGPU/ContextSession.hpp>
#include <CyphGPU/Device.hpp>
#include <CyphGPU/DeviceSession.hpp>
#include <ranges>
#include <spdlog/spdlog.h>

cvr::DeviceSessionPtr cvr::DeviceSession::create(const DevicePtr& device, Desc&& desc)
{
	return std::make_shared<DeviceSession>(PrivateKey{}, device, std::move(desc));
}

cvr::DeviceSession::DeviceSession(PrivateKey, const DevicePtr& device, Desc&& desc):
	m_device{device},
	m_desc{std::move(desc)},
	m_dispatcher{m_device->getDispatcher()},
	m_gpu_queue{*m_desc.gpu_device_session->tryGetQueue(cgpu::Queue::Type::eGraphics)}
{
	assert(m_desc.gpu_device_session->getDevice() == m_device->getRequiredGPUDevice(m_desc.gpu_device_session->getDevice()->getContextSession()));
	createSession();
}

cvr::DeviceSession::~DeviceSession()
{
	m_handle.destroy(m_dispatcher);
}

const cvr::DevicePtr& cvr::DeviceSession::getDevice() const
{
	return m_device;
}

const cvr::DeviceSession::Desc& cvr::DeviceSession::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::DeviceSession::getDispatcher() const
{
	return m_dispatcher;
}

const cgpu::QueuePtr& cvr::DeviceSession::getGPUQueue() const
{
	return m_gpu_queue;
}

const xr::Session& cvr::DeviceSession::getHandle()
{
	return m_handle;
}

void cvr::DeviceSession::begin()
{
	xr::SessionBeginInfo begin_info;
	begin_info.primaryViewConfigurationType = m_device->getViewConfigType();

	m_handle.beginSession(begin_info, m_dispatcher);

	m_running = true;
}

void cvr::DeviceSession::end()
{
	m_handle.endSession(m_dispatcher);

	m_running = false;
}

bool cvr::DeviceSession::isRunning() const
{
	return m_running;
}

std::optional<vk::Format> cvr::DeviceSession::selectBestSwapchainFormat(std::span<const vk::Format> preferred_formats) const
{
	auto supported_formats =
		m_handle.enumerateSwapchainFormatsToVector(m_dispatcher) |
		std::views::transform([](auto format) { return static_cast<vk::Format>(format); }) |
		std::ranges::to<std::vector>();

	std::optional<vk::Format> selected_format;
	for (auto format : preferred_formats)
	{
		if (std::ranges::contains(supported_formats, format))
		{
			selected_format = format;
			break;
		}
	}

	return selected_format;
}

xr::FrameState cvr::DeviceSession::waitFrame()
{
	xr::FrameWaitInfo wait_info;

	return m_handle.waitFrame(wait_info, m_dispatcher);
}

void cvr::DeviceSession::beginFrame()
{
	xr::FrameBeginInfo begin_info;

	std::unique_lock lock{*m_gpu_queue};
	m_handle.beginFrame(begin_info, m_dispatcher);
}

void cvr::DeviceSession::endFrame(xr::Time display_time, std::span<const ILayerPtr> layers)
{
	std::vector xr_layers{
		std::from_range,
		std::views::transform(layers, [](const auto& layer) { return layer->getPtr(); })
	};

	xr::FrameEndInfo end_info;
	end_info.displayTime = display_time;
	end_info.environmentBlendMode = xr::EnvironmentBlendMode::Opaque;
	end_info.layerCount = static_cast<uint32_t>(xr_layers.size());
	end_info.layers = xr_layers.data();

	std::unique_lock lock{*m_gpu_queue};
	m_handle.endFrame(end_info, m_dispatcher);
}

cvr::DeviceSession::ViewLocationResult cvr::DeviceSession::locateViews(const ReferenceSpacePtr& space, xr::Time display_time) const
{
	xr::ViewLocateInfo locate_info;
	locate_info.viewConfigurationType = xr::ViewConfigurationType::PrimaryStereo;
	locate_info.displayTime = display_time;
	locate_info.space = space->getHandle();

	xr::ViewState state;
	auto views = m_handle.locateViewsToVector(locate_info, state, m_dispatcher);

	const auto valid_flags =
		xr::ViewStateFlagBits::PositionValid |
		xr::ViewStateFlagBits::OrientationValid;
	const auto tracked_flags =
		xr::ViewStateFlagBits::PositionTracked |
		xr::ViewStateFlagBits::OrientationTracked;

	return {
		.views = views,
		.valid = (state.viewStateFlags & valid_flags) == valid_flags,
		.tracked = (state.viewStateFlags & tracked_flags) == tracked_flags,
	};
}

void cvr::DeviceSession::createSession()
{
	xr::GraphicsBindingVulkanKHR vulkan_info;
	vulkan_info.instance = m_desc.gpu_device_session->getDevice()->getContextSession()->getHandle();
	vulkan_info.physicalDevice = m_desc.gpu_device_session->getDevice()->getHandle();
	vulkan_info.device = m_desc.gpu_device_session->getHandle();
	vulkan_info.queueFamilyIndex = m_gpu_queue->getFamily();
	vulkan_info.queueIndex = m_gpu_queue->getIndex();

	xr::SessionCreateInfo session_info;
	session_info.next = &vulkan_info;
	session_info.createFlags = {};
	session_info.systemId = m_device->getHandle();

	m_handle = m_device->getContextSession()->getHandle().createSession(session_info, m_dispatcher);
}
