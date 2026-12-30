#pragma once

#include <CyphVR/Device.hpp>
#include <CyphVR/fwd.hpp>
#include <CyphVR/Utils.hpp>

#include <CyphGPU/fwd.hpp>
#include <openxr/openxr.hpp>
#include <optional>
#include <span>

namespace cvr
{
class DeviceSession final
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		/// Required.
		cgpu::DeviceSessionPtr gpu_device_session CVR_REQUIRED;
	};

	struct ViewLocationResult
	{
		std::vector<xr::View> views;
		bool valid;
		bool tracked;
	};

	[[nodiscard]]
	static DeviceSessionPtr create(const DevicePtr& device, Desc&& desc);

	explicit DeviceSession(PrivateKey, const DevicePtr& device, Desc&& desc);

	DeviceSession(const DeviceSession&) = delete;
	DeviceSession(DeviceSession&&) = delete;

	DeviceSession& operator=(const DeviceSession&) = delete;
	DeviceSession& operator=(DeviceSession&&) = delete;

	~DeviceSession();

	[[nodiscard]]
	const DevicePtr& getDevice() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	const cgpu::QueuePtr& getGPUQueue() const;

	[[nodiscard]]
	const xr::Session& getHandle();

	void begin();
	void end();

	[[nodiscard]]
	bool isRunning() const;

	[[nodiscard]]
	std::optional<vk::Format> selectBestSwapchainFormat(
		std::span<const vk::Format> preferred_formats
	) const;

	xr::FrameState waitFrame();

	void beginFrame();

	void endFrame(xr::Time display_time, std::span<const ILayerPtr> layers);

	[[nodiscard]]
	ViewLocationResult locateViews(const ReferenceSpacePtr& space, xr::Time display_time) const;

private:
	DevicePtr m_device;

	Desc m_desc;

	xr::DispatchLoaderDynamic& m_dispatcher;

	cgpu::QueuePtr m_gpu_queue{};

	xr::Session m_handle;

	bool m_running{false};

	void createSession();
};
}
