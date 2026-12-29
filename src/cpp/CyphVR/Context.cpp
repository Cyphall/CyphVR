// clang-format off
 // ReSharper disable CppUnusedIncludeDirective
#include <vulkan/vulkan.hpp>
#include <openxr/openxr_platform.h>
 // ReSharper restore CppUnusedIncludeDirective
// clang-format on

#include "Context.hpp"

#include <CyphVR/Utils.hpp>

#include <magic_enum/magic_enum.hpp>
#include <unordered_set>
#include <utility>

namespace
{
std::vector<xr::ExtensionProperties> enumerateInstanceExtensionPropertiesToVector(const char* layer_name, xr::DispatchLoaderDynamic& dispatcher)
{
	std::vector<xr::ExtensionProperties> properties;
	uint32_t property_count_output = 0;
	uint32_t property_capacity_input = 0;

	xr::Result result = xr::enumerateInstanceExtensionProperties(layer_name, property_capacity_input, property_count_output, nullptr, dispatcher);
	if (!xr::succeeded(result))
	{
		xr::exceptions::throwResultException(result, OPENXR_HPP_NAMESPACE_STRING "::enumerateInstanceExtensionProperties");
	}

	do
	{
		properties.resize(property_count_output);
		property_capacity_input = static_cast<uint32_t>(properties.size());
		result = xr::enumerateInstanceExtensionProperties(layer_name, property_capacity_input, property_count_output, properties.data(), dispatcher);
	}
	while (result == xr::Result::ErrorSizeInsufficient);

	if (!xr::succeeded(result))
	{
		xr::exceptions::throwResultException(result, OPENXR_HPP_NAMESPACE_STRING "::enumerateInstanceExtensionProperties");
	}

	properties.resize(property_count_output);

	return properties;
}
}

extern "C" XRAPI_ATTR XrResult XRAPI_CALL xrGetInstanceProcAddr(
	XrInstance instance,
	const char* name,
	PFN_xrVoidFunction* function
);

std::optional<cvr::ContextPtr> cvr::Context::tryCreate(Desc&& desc)
{
	std::optional<cvr::ContextPtr> context;
	try
	{
		context = std::make_shared<Context>(PrivateKey{}, std::move(desc));
	}
	catch (const xr::exceptions::RuntimeUnavailableError&)
	{}

	return context;
}

cvr::Context::Context(PrivateKey, Desc&& desc):
	m_desc{std::move(desc)},
	m_dispatcher{nullptr, &xrGetInstanceProcAddr}
{
	checkCapabilitySupport();
}

const cvr::Context::Desc& cvr::Context::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::Context::getDispatcher() const
{
	return m_dispatcher;
}

cvr::Context::Capabilities cvr::Context::getCapabilities() const
{
	return m_capabilities;
}

bool cvr::Context::supportsCustomCapability(const CapabilityDesc& cap_desc) const
{
	// If core is not supported, nothing is considered supported
	if (!(m_capabilities & Capability::eCore))
	{
		return false;
	}

	return supportsCapabilityDesc(cap_desc);
}

std::vector<std::string> cvr::Context::getAvailableLayers() const
{
	std::vector<std::string> available_layers;
	for (const auto& props : xr::enumerateApiLayerPropertiesToVector(m_dispatcher))
	{
		available_layers.emplace_back(props.layerName);
	}
	return available_layers;
}

boost::optional<const cvr::Context::CapabilityDesc&> cvr::Context::getCapabilityDesc(Capability capability)
{
	static const CapabilityDesc CORE{
		{
			XR_EXT_DEBUG_UTILS_EXTENSION_NAME,
			XR_KHR_VULKAN_ENABLE_EXTENSION_NAME,
		}
	};

	static const CapabilityDesc LOCAL_FLOOR{
		{
			XR_EXT_LOCAL_FLOOR_EXTENSION_NAME,
		}
	};

	static const CapabilityDesc COMPOSITION_LAYER_DEPTH{
		{
			XR_KHR_COMPOSITION_LAYER_DEPTH_EXTENSION_NAME,
		}
	};

	switch (capability)
	{
	case Capability::eCore: return CORE;
	case Capability::eLocalFloor: return LOCAL_FLOOR;
	case Capability::eCompositionLayerDepth: return COMPOSITION_LAYER_DEPTH;
	default: std::unreachable();
	}
}

bool cvr::Context::supportsCapabilityDesc(const CapabilityDesc& cap_desc) const
{
	std::unordered_set<std::string, StringHash, StringEqualTo> supported_extensions;
	for (const auto& props : ::enumerateInstanceExtensionPropertiesToVector(nullptr, m_dispatcher))
	{
		supported_extensions.emplace(props.extensionName);
	}

	for (const auto& required_extension : cap_desc.extensions)
	{
		if (!supported_extensions.contains(required_extension))
		{
			return false;
		}
	}

	return true;
}

void cvr::Context::checkCapabilitySupport()
{
	for (Capability capability : magic_enum::enum_values<Capability>())
	{
		boost::optional<const CapabilityDesc&> cap_desc = getCapabilityDesc(capability);
		if (cap_desc && supportsCapabilityDesc(*cap_desc))
		{
			m_capabilities |= capability;
		}
	}

	// If core is not supported, nothing is considered supported
	if (!(m_capabilities & Capability::eCore))
	{
		m_capabilities = {};
	}
}
