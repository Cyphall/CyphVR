#include "ContextSession.hpp"

#include <CyphVR/Utils.hpp>

#include <cassert>
#include <magic_enum/magic_enum.hpp>
#include <ranges>
#include <spdlog/spdlog.h>
#include <unordered_set>

namespace
{
XRAPI_ATTR XrBool32 XRAPI_CALL messageCallback(
	XrDebugUtilsMessageSeverityFlagsEXT message_severity,
	XrDebugUtilsMessageTypeFlagsEXT,
	const XrDebugUtilsMessengerCallbackDataEXT* message_data,
	void*
)
{
	switch (message_severity)
	{
	case XR_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
		spdlog::error(message_data->message);
		break;
	case XR_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
		spdlog::warn(message_data->message);
		break;
	case XR_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
		spdlog::info(message_data->message);
		break;
	case XR_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
		spdlog::debug(message_data->message);
		break;
	}

	return XR_FALSE;
}

void fillDebugInfo(xr::DebugUtilsMessengerCreateInfoEXT& debug_info)
{
	debug_info.messageSeverities =
		xr::DebugUtilsMessageSeverityFlagBitsEXT::Verbose |
		xr::DebugUtilsMessageSeverityFlagBitsEXT::Info |
		xr::DebugUtilsMessageSeverityFlagBitsEXT::Warning |
		xr::DebugUtilsMessageSeverityFlagBitsEXT::Error;
	debug_info.messageTypes =
		xr::DebugUtilsMessageTypeFlagBitsEXT::General |
		xr::DebugUtilsMessageTypeFlagBitsEXT::Validation |
		xr::DebugUtilsMessageTypeFlagBitsEXT::Performance |
		xr::DebugUtilsMessageTypeFlagBitsEXT::Conformance;
	debug_info.userCallback = &messageCallback;
	debug_info.userData = nullptr;
}
}

cvr::ContextSessionPtr cvr::ContextSession::create(const ContextPtr& context, Desc&& desc)
{
	return std::make_shared<ContextSession>(PrivateKey{}, context, std::move(desc));
}

cvr::ContextSession::ContextSession(PrivateKey, const ContextPtr& context, Desc&& desc):
	m_context{context},
	m_desc{std::move(desc)},
	m_dispatcher{context->getDispatcher()}
{
	assert(
		m_context->getCapabilities() & Context::Capability::eCore &&
		"Cannot create a session for a context that does not support the Core capability."
	);

	createInstance();
	createDebugMessenger();

	auto props = m_handle.getInstanceProperties(m_dispatcher);
	m_runtime_name = props.runtimeName;
	m_runtime_version = props.runtimeVersion;
}

cvr::ContextSession::~ContextSession()
{
	m_messenger.destroy(m_dispatcher);
	m_handle.destroy(m_dispatcher);
}

const cvr::ContextPtr& cvr::ContextSession::getContext() const
{
	return m_context;
}

const cvr::ContextSession::Desc& cvr::ContextSession::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::ContextSession::getDispatcher() const
{
	return m_dispatcher;
}

const xr::Instance& cvr::ContextSession::getHandle()
{
	return m_handle;
}

const std::string& cvr::ContextSession::getRuntimeName() const
{
	return m_runtime_name;
}

xr::Version cvr::ContextSession::getRuntimeVersion() const
{
	return m_runtime_version;
}

bool cvr::ContextSession::pollEvent(xr::EventDataBuffer& event_data) const
{
	return m_handle.pollEvent(event_data, m_dispatcher) == xr::Result::Success;
}

void cvr::ContextSession::createInstance()
{
	std::unordered_set<const char*, StringHash, StringEqualTo> unique_extensions;
	auto add_cap_desc = [&](const Context::CapabilityDesc& cap_desc) {
		unique_extensions.insert_range(cap_desc.extensions | std::views::transform([](const auto& ext) { return ext.c_str(); }));
	};

	for (Context::Capability cap : magic_enum::enum_values<Context::Capability>())
	{
		if (m_context->getCapabilities() & cap)
		{
			add_cap_desc(*Context::getCapabilityDesc(cap));
		}
	}

	for (const Context::CapabilityDesc& custom_cap_desc : m_desc.custom_capabilities)
	{
		assert(m_context->supportsCustomCapability(custom_cap_desc));
		add_cap_desc(custom_cap_desc);
	}

	std::vector<const char*> extensions{unique_extensions.begin(), unique_extensions.end()};

	xr::DebugUtilsMessengerCreateInfoEXT debug_info;
	fillDebugInfo(debug_info);

	xr::InstanceCreateInfo instance_info{};
	instance_info.next = &debug_info;
	instance_info.createFlags = {};
	instance_info.applicationInfo = {
		m_desc.application_name.c_str(),
		m_desc.application_version,
		"CyphVR",
		0,
		Context::OPENXR_API_VERSION,
	};
	instance_info.enabledApiLayerCount = static_cast<uint32_t>(m_desc.enabled_layers.size());
	instance_info.enabledApiLayerNames = m_desc.enabled_layers.data();
	instance_info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
	instance_info.enabledExtensionNames = extensions.data();

	m_handle = xr::createInstance(instance_info, m_dispatcher);

	m_dispatcher.populateFully(m_handle, m_dispatcher.getInstanceProcAddr_xrGetInstanceProcAddr());
}

void cvr::ContextSession::createDebugMessenger()
{
	xr::DebugUtilsMessengerCreateInfoEXT debug_info;
	fillDebugInfo(debug_info);

	m_messenger = m_handle.createDebugUtilsMessengerEXT(debug_info, m_dispatcher);
}
