#pragma once

#include <CyphVR/ContextSession.hpp>
#include <CyphVR/fwd.hpp>
#include <CyphVR/Utils.hpp>

#include <CyphGPU/Context.hpp>
#include <CyphGPU/Device.hpp>
#include <CyphGPU/fwd.hpp>
#include <mutex>
#include <openxr/openxr.hpp>
#include <optional>
#include <shared_mutex>
#include <span>
#include <unordered_map>

namespace cvr
{
class Device final
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		/// Required.
		xr::FormFactor form_factor CVR_REQUIRED;
		/// Optional. Default: PrimaryStereo.
		std::vector<xr::ViewConfigurationType> preferred_view_types{xr::ViewConfigurationType::PrimaryStereo};
	};

	[[nodiscard]]
	static std::optional<DevicePtr> tryCreate(const ContextSessionPtr& context_session, Desc&& desc);

	explicit Device(PrivateKey, const ContextSessionPtr& context_session, Desc&& desc);

	Device(const Device&) = delete;
	Device(Device&&) = delete;

	Device& operator=(const Device&) = delete;
	Device& operator=(Device&&) = delete;

	[[nodiscard]]
	const ContextSessionPtr& getContextSession() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	const xr::SystemId& getHandle();

	[[nodiscard]]
	uint32_t getVendorID() const;

	[[nodiscard]]
	const std::string& getDeviceName() const;

	template<class T>
	[[nodiscard]]
	const T& getProperties() const
	{
		std::unique_lock lock{m_properties_mutex};

		auto [it, inserted] = m_properties_structs.try_emplace(T{}.type);
		if (inserted)
		{
			it->second = std::make_shared<T>();

			if constexpr (std::is_same_v<T, xr::SystemProperties>)
			{
				m_context_session->getHandle().getSystemProperties(m_handle, *static_cast<xr::SystemProperties*>(it->second.get()), m_dispatcher);
			}
			else
			{
				xr::SystemProperties properties{};
				properties.next = it->second.get();

				m_context_session->getHandle().getSystemProperties(m_handle, properties, m_dispatcher);
			}
		}

		return *static_cast<const T*>(it->second.get());
	}

	[[nodiscard]]
	std::vector<std::string> getRequiredInstanceExtensions() const;

	[[nodiscard]]
	std::vector<std::string> getRequiredDeviceExtensions() const;

	[[nodiscard]]
	cgpu::DevicePtr getRequiredGPUDevice(const cgpu::ContextSessionPtr& gpu_context_session) const;

	[[nodiscard]]
	bool isGPUDeviceSessionCompatible(const cgpu::DeviceSessionPtr& gpu_device_session) const;

	[[nodiscard]]
	xr::ViewConfigurationType getViewConfigType() const;

	[[nodiscard]]
	std::span<const xr::ViewConfigurationView> getViewConfigViews() const;

private:
	ContextSessionPtr m_context_session;

	Desc m_desc;

	xr::DispatchLoaderDynamic& m_dispatcher;

	xr::SystemId m_handle;

	uint32_t m_vendor_id{};
	std::string m_device_name{};

	mutable std::unordered_map<xr::StructureType, std::shared_ptr<void>> m_properties_structs{};
	mutable std::shared_mutex m_properties_mutex{};

	xr::ViewConfigurationType m_view_config_type{};
	std::vector<xr::ViewConfigurationView> m_view_config_views{};

	void getSystem();
	void validateVulkanVersion();
	void getViewConfiguration();
};
}
