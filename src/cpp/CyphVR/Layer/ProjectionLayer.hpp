#pragma once

#include <CyphVR/fwd.hpp>
#include <CyphVR/Layer/ILayer.hpp>
#include <CyphVR/Utils.hpp>

#include <CyphGPU/fwd.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <openxr/openxr.hpp>

namespace cvr
{
class ProjectionLayer final : public ILayer
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		// Required
		vk::Format color_format CVR_REQUIRED;
		// Required
		vk::Format depth_format CVR_REQUIRED;
		/// Required.
		xr::SwapchainUsageFlags color_usages CVR_REQUIRED;
		/// Required.
		xr::SwapchainUsageFlags depth_usages CVR_REQUIRED;
		// Required
		glm::uvec2 extent CVR_REQUIRED;
		/// Optional. Default: 1.
		vk::SampleCountFlagBits samples{vk::SampleCountFlagBits::e1};
	};

	[[nodiscard]]
	static ProjectionLayerPtr create(const DeviceSessionPtr& device_session, Desc&& desc);

	explicit ProjectionLayer(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc);

	ProjectionLayer(const ProjectionLayer&) = delete;
	ProjectionLayer(ProjectionLayer&&) = delete;

	ProjectionLayer& operator=(const ProjectionLayer&) = delete;
	ProjectionLayer& operator=(ProjectionLayer&&) = delete;

	[[nodiscard]]
	const DeviceSessionPtr& getDeviceSession() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	std::pair<cgpu::ImagePtr, cgpu::ImagePtr> beginLayer();

	void endLayer(
		const ReferenceSpacePtr& space,
		std::span<const xr::View> views,
		float depth_near,
		float depth_far
	);

protected:
	const xr::CompositionLayerBaseHeader* getPtr() const override;

private:
	DeviceSessionPtr m_device_session;

	Desc m_desc;

	xr::DispatchLoaderDynamic& m_dispatcher;

	SwapchainPtr m_color_swapchain;
	SwapchainPtr m_depth_swapchain;

	std::vector<xr::CompositionLayerProjectionView> m_xr_views;
	std::vector<xr::CompositionLayerDepthInfoKHR> m_xr_depths;
	xr::CompositionLayerProjection m_xr_struct;

	void createSwapchains();
};
}
