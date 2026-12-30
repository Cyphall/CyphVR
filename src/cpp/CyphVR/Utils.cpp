#include "Utils.hpp"

#if defined(__clang__) || defined(__GNUC__)
#	define SUPPRESS_DEPRECATED_BEGIN  \
		_Pragma("GCC diagnostic push") \
		_Pragma("GCC diagnostic ignored \"-Wdeprecated-declarations\"")
#	define SUPPRESS_DEPRECATED_END \
		_Pragma("GCC diagnostic pop")
#elif defined(_MSC_VER)
#	define SUPPRESS_DEPRECATED_BEGIN \
		_Pragma("warning(push)")      \
		_Pragma("warning(disable : 4996)")
#	define SUPPRESS_DEPRECATED_END \
		_Pragma("warning(pop)")
#else
#	define SUPPRESS_DEPRECATED_BEGIN
#	define SUPPRESS_DEPRECATED_END
#endif

std::vector<cgpu::Context::CapabilityDesc> cvr::getSupportedVRGPUCaps(const cgpu::ContextPtr& context)
{
	SUPPRESS_DEPRECATED_BEGIN
	static const auto POTENTIAL_VR_CAPS = std::to_array<cgpu::Context::CapabilityDesc>({
		{{vk::EXTDebugUtilsExtensionName}},
		{{vk::KHRExternalFenceCapabilitiesExtensionName}},
		{{vk::KHRExternalMemoryCapabilitiesExtensionName}},
		{{vk::KHRExternalSemaphoreCapabilitiesExtensionName}},
		{{vk::KHRGetPhysicalDeviceProperties2ExtensionName}},
		{{vk::KHRSurfaceExtensionName}},
		{{vk::KHRWin32SurfaceExtensionName}},
		{{vk::NVExternalMemoryCapabilitiesExtensionName}},
	});
	SUPPRESS_DEPRECATED_END

	std::vector<cgpu::Context::CapabilityDesc> supported_caps;
	for (const auto& cap : POTENTIAL_VR_CAPS)
	{
		if (context->supportsCustomCapability(cap))
		{
			supported_caps.emplace_back(cap);
		}
	}

	return supported_caps;
}

std::vector<cgpu::Device::CapabilityDesc> cvr::getSupportedVRGPUCaps(const cgpu::DevicePtr& device)
{
	SUPPRESS_DEPRECATED_BEGIN
	static const auto POTENTIAL_VR_CAPS = std::to_array<cgpu::Device::CapabilityDesc>({
		{{vk::EXTPipelineCreationCacheControlExtensionName}},
		{{vk::KHRCreateRenderpass2ExtensionName}},
		{{vk::KHRDedicatedAllocationExtensionName}},
		{{vk::KHRExternalFenceExtensionName}},
		{{vk::KHRExternalFenceWin32ExtensionName}},
		{{vk::KHRExternalMemoryExtensionName}},
		{{vk::KHRExternalMemoryWin32ExtensionName}},
		{{vk::KHRExternalSemaphoreExtensionName}},
		{{vk::KHRExternalSemaphoreWin32ExtensionName}},
		{{vk::KHRGetMemoryRequirements2ExtensionName}},
		{{vk::KHRMaintenance1ExtensionName}},
		{{vk::KHRMaintenance2ExtensionName}},
		{{vk::KHRMultiviewExtensionName}},
		{{vk::KHRSwapchainExtensionName}},
		{{vk::KHRTimelineSemaphoreExtensionName}},
		{{vk::KHRWin32KeyedMutexExtensionName}},
	});
	SUPPRESS_DEPRECATED_END

	std::vector<cgpu::Device::CapabilityDesc> supported_caps;
	for (const auto& cap : POTENTIAL_VR_CAPS)
	{
		if (device->supportsCustomCapability(cap))
		{
			supported_caps.emplace_back(cap);
		}
	}

	return supported_caps;
}
