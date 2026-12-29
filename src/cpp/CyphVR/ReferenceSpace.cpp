#include "ReferenceSpace.hpp"

#include <CyphVR/DeviceSession.hpp>

#include <bit>

cvr::ReferenceSpacePtr cvr::ReferenceSpace::create(const DeviceSessionPtr& device_session, Desc&& desc)
{
	return std::make_shared<ReferenceSpace>(PrivateKey{}, device_session, std::move(desc));
}

cvr::ReferenceSpace::ReferenceSpace(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc):
	m_device_session{device_session},
	m_desc{std::move(desc)},
	m_dispatcher{m_device_session->getDispatcher()}
{
	createSpace();
}

cvr::ReferenceSpace::~ReferenceSpace()
{
	m_handle.destroy(m_dispatcher);
}

const cvr::DeviceSessionPtr& cvr::ReferenceSpace::getDeviceSession() const
{
	return m_device_session;
}

const cvr::ReferenceSpace::Desc& cvr::ReferenceSpace::getDesc() const
{
	return m_desc;
}

xr::DispatchLoaderDynamic& cvr::ReferenceSpace::getDispatcher() const
{
	return m_dispatcher;
}

const xr::Space& cvr::ReferenceSpace::getHandle()
{
	return m_handle;
}

void cvr::ReferenceSpace::createSpace()
{
	xr::ReferenceSpaceCreateInfo space_info;
	space_info.referenceSpaceType = m_desc.type;
	space_info.poseInReferenceSpace.orientation = std::bit_cast<xr::Quaternionf>(m_desc.orientation);
	space_info.poseInReferenceSpace.position = std::bit_cast<xr::Vector3f>(m_desc.position);

	m_handle = m_device_session->getHandle().createReferenceSpace(space_info, m_dispatcher);
}
