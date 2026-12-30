#include "ProjectionLayer.hpp"

#include <CyphVR/DeviceSession.hpp>
#include <CyphVR/ReferenceSpace.hpp>
#include <CyphVR/Swapchain.hpp>

#include <ranges>

cvr::ProjectionLayerPtr cvr::ProjectionLayer::create(const DeviceSessionPtr& device_session, Desc&& desc)
{
	return std::make_shared<ProjectionLayer>(PrivateKey{}, device_session, std::move(desc));
}

cvr::ProjectionLayer::ProjectionLayer(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc):
	m_device_session{device_session},
	m_desc{std::move(desc)},
	m_dispatcher{m_device_session->getDispatcher()}
{
	createSwapchains();

	m_xr_views.resize(m_device_session->getDevice()->getViewConfigViews().size());
	m_xr_depths.resize(m_device_session->getDevice()->getViewConfigViews().size());
}

const cvr::DeviceSessionPtr& cvr::ProjectionLayer::getDeviceSession() const
{
	return m_device_session;
}

const cvr::ProjectionLayer::Desc& cvr::ProjectionLayer::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::ProjectionLayer::getDispatcher() const
{
	return m_dispatcher;
}

std::pair<cgpu::ImagePtr, cgpu::ImagePtr> cvr::ProjectionLayer::beginLayer()
{
	return {
		m_color_swapchain->acquireImage(),
		m_depth_swapchain->acquireImage(),
	};
}

void cvr::ProjectionLayer::endLayer(
	const ReferenceSpacePtr& space,
	std::span<const xr::View> views,
	float depth_near,
	float depth_far
)
{
	m_color_swapchain->releaseImage();
	m_depth_swapchain->releaseImage();

	for (auto [i, xr_view, xr_depth, view] : std::views::zip(std::views::iota(0), m_xr_views, m_xr_depths, views))
	{
		xr_view.pose = view.pose;
		xr_view.fov = view.fov;
		xr_view.subImage.swapchain = m_color_swapchain->getHandle();
		xr_view.subImage.imageRect.offset.x = 0;
		xr_view.subImage.imageRect.offset.y = 0;
		xr_view.subImage.imageRect.extent.width = m_desc.extent.x;
		xr_view.subImage.imageRect.extent.height = m_desc.extent.y;
		xr_view.subImage.imageArrayIndex = static_cast<uint32_t>(i);
		xr_view.next = &xr_depth;

		xr_depth.subImage.swapchain = m_depth_swapchain->getHandle();
		xr_depth.subImage.imageRect.offset.x = 0;
		xr_depth.subImage.imageRect.offset.y = 0;
		xr_depth.subImage.imageRect.extent.width = m_desc.extent.x;
		xr_depth.subImage.imageRect.extent.height = m_desc.extent.y;
		xr_depth.subImage.imageArrayIndex = static_cast<uint32_t>(i);
		xr_depth.minDepth = 0.0f;
		xr_depth.maxDepth = 1.0f;
		xr_depth.nearZ = depth_near;
		xr_depth.farZ = depth_far;
	}

	m_xr_struct.layerFlags = {};
	m_xr_struct.space = space->getHandle();
	m_xr_struct.viewCount = static_cast<uint32_t>(m_xr_views.size());
	m_xr_struct.views = m_xr_views.data();
}

const xr::CompositionLayerBaseHeader* cvr::ProjectionLayer::getPtr() const
{
	return &m_xr_struct;
}

void cvr::ProjectionLayer::createSwapchains()
{
	m_color_swapchain = cvr::Swapchain::create(
		m_device_session,
		{
			.format = m_desc.color_format,
			.extent = m_desc.extent,
			.usages = m_desc.color_usages,
			.samples = m_desc.samples,
		}
	);

	m_depth_swapchain = cvr::Swapchain::create(
		m_device_session,
		{
			.format = m_desc.depth_format,
			.extent = m_desc.extent,
			.usages = m_desc.depth_usages,
			.samples = m_desc.samples,
		}
	);
}
