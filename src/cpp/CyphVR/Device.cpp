// clang-format off
// ReSharper disable CppUnusedIncludeDirective
#include <vulkan/vulkan.hpp>
#include <openxr/openxr_platform.h>
// ReSharper restore CppUnusedIncludeDirective
// clang-format on

#include "Device.hpp"

#include <CyphVR/ContextSession.hpp>

#include <CyphGPU/ContextSession.hpp>
#include <format>
#include <ranges>
#include <spdlog/spdlog.h>

std::optional<cvr::DevicePtr> cvr::Device::tryCreate(const ContextSessionPtr& context_session, Desc&& desc)
{
	std::optional<cvr::DevicePtr> device;
	try
	{
		device = std::make_shared<Device>(PrivateKey{}, context_session, std::move(desc));
	}
	catch (const xr::exceptions::FormFactorUnavailableError&)
	{}

	return device;
}

cvr::Device::Device(PrivateKey, const ContextSessionPtr& context_session, Desc&& desc):
	m_context_session{context_session},
	m_desc{std::move(desc)},
	m_dispatcher{m_context_session->getDispatcher()}
{
	getSystem();
	validateVulkanVersion();
	getViewConfiguration();

	const auto& props = getProperties<xr::SystemProperties>();
	m_vendor_id = props.vendorId;
	m_device_name = props.systemName;
}

const cvr::ContextSessionPtr& cvr::Device::getContextSession() const
{
	return m_context_session;
}

const cvr::Device::Desc& cvr::Device::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::Device::getDispatcher() const
{
	return m_dispatcher;
}

const xr::SystemId& cvr::Device::getHandle()
{
	return m_handle;
}

uint32_t cvr::Device::getVendorID() const
{
	return m_vendor_id;
}

const std::string& cvr::Device::getDeviceName() const
{
	return m_device_name;
}

cgpu::Context::CapabilityDesc cvr::Device::makeGPUContextCapability() const
{
	auto extensions = m_context_session->getHandle().getVulkanInstanceExtensionsKHR(m_handle, m_dispatcher);

	return {
		.extensions =
			std::string_view{extensions.c_str()} |
			std::views::split(std::string_view{" "}) |
			std::ranges::to<std::vector<std::string>>(),
	};
}

cgpu::Device::CapabilityDesc cvr::Device::makeGPUDeviceCapability() const
{
	auto extensions = m_context_session->getHandle().getVulkanDeviceExtensionsKHR(m_handle, m_dispatcher);

	return {
		.extensions =
			std::string_view{extensions.c_str()} |
			std::views::split(std::string_view{" "}) |
			std::ranges::to<std::vector<std::string>>(),
	};
}

cgpu::DevicePtr cvr::Device::getRequiredCGPUDevice(const cgpu::ContextSessionPtr& cgpu_context_session) const
{
	auto physical_device = m_context_session->getHandle().getVulkanGraphicsDeviceKHR(m_handle, cgpu_context_session->getHandle(), m_dispatcher);
	for (auto cgpu_device : cgpu_context_session->getDevices())
	{
		if (cgpu_device->getHandle() == physical_device)
		{
			return cgpu_device;
		}
	}

	throw std::runtime_error{"No cgpu::Device correspond to the required Vulkan physical device."};
}

xr::ViewConfigurationType cvr::Device::getViewConfigType() const
{
	return m_view_config_type;
}

std::span<const xr::ViewConfigurationView> cvr::Device::getViewConfigViews() const
{
	return m_view_config_views;
}

void cvr::Device::getSystem()
{
	xr::SystemGetInfo system_info;
	system_info.formFactor = m_desc.form_factor;

	m_handle = m_context_session->getHandle().getSystem(system_info, m_dispatcher);
}

void cvr::Device::validateVulkanVersion()
{
	xr::Version vulkan_version{
		static_cast<uint16_t>(vk::versionMajor(cgpu::Context::VULKAN_API_VERSION)),
		static_cast<uint16_t>(vk::versionMinor(cgpu::Context::VULKAN_API_VERSION)),
		0
	};

	auto requirements = m_context_session->getHandle().getVulkanGraphicsRequirementsKHR(m_handle, m_dispatcher);
	if (vulkan_version < requirements.minApiVersionSupported)
	{
		auto error = std::format(
			"Current Vulkan version: {}, min supported Vulkan version: {}",
			xr::to_string(vulkan_version),
			xr::to_string(requirements.minApiVersionSupported)
		);

		spdlog::error(error);

		throw xr::exceptions::APIVersionUnsupportedError{error};
	}

	if (vulkan_version > requirements.maxApiVersionSupported)
	{
		spdlog::warn(
			"Current Vulkan version: {}, max tested Vulkan version: {}",
			xr::to_string(vulkan_version),
			xr::to_string(requirements.maxApiVersionSupported)
		);
	}
}

void cvr::Device::getViewConfiguration()
{
	{
		auto supported_view_config_types = m_context_session->getHandle().enumerateViewConfigurationsToVector(m_handle, m_dispatcher);

		std::optional<xr::ViewConfigurationType> selected_view_config_type;
		for (auto view_type : m_desc.preferred_view_types)
		{
			if (std::ranges::contains(supported_view_config_types, view_type))
			{
				selected_view_config_type = view_type;
				break;
			}
		}

		if (!selected_view_config_type)
		{
			throw std::runtime_error{"None of the preferred view types are supported."};
		}

		m_view_config_type = *selected_view_config_type;
	}

	m_view_config_views = m_context_session->getHandle().enumerateViewConfigurationViewsToVector(m_handle, m_view_config_type, m_dispatcher);
}
