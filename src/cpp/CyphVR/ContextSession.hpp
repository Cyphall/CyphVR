#pragma once

#include <CyphVR/Context.hpp>
#include <CyphVR/fwd.hpp>
#include <CyphVR/Utils.hpp>

#include <openxr/openxr.hpp>
#include <string>
#include <vector>

namespace cvr
{
class ContextSession final
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		/// Required.
		std::string application_name CVR_REQUIRED;
		/// Optional. Default: 0.
		uint32_t application_version{0};
		/// Optional. Default: No layer.
		std::vector<const char*> enabled_layers{};
		/// Optional. Default: empty.
		std::vector<Context::CapabilityDesc> custom_capabilities{};
	};

	[[nodiscard]]
	static ContextSessionPtr create(const ContextPtr& context, Desc&& desc);

	explicit ContextSession(PrivateKey, const ContextPtr& context, Desc&& desc);

	ContextSession(const ContextSession&) = delete;
	ContextSession(ContextSession&&) = delete;

	ContextSession& operator=(const ContextSession&) = delete;
	ContextSession& operator=(ContextSession&&) = delete;

	~ContextSession();

	[[nodiscard]]
	const ContextPtr& getContext() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	const xr::Instance& getHandle();

	[[nodiscard]]
	const std::string& getRuntimeName() const;

	[[nodiscard]]
	xr::Version getRuntimeVersion() const;

	[[nodiscard]]
	bool pollEvent(xr::EventDataBuffer& event_data) const;

private:
	ContextPtr m_context;

	Desc m_desc;

	mutable xr::DispatchLoaderDynamic m_dispatcher;

	xr::Instance m_handle{};
	xr::DebugUtilsMessengerEXT m_messenger{};

	std::string m_runtime_name{};
	xr::Version m_runtime_version{};

	void createInstance();
	void createDebugMessenger();
};
}
