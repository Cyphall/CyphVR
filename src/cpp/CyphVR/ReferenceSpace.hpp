#pragma once

#include <CyphVR/fwd.hpp>
#include <CyphVR/Utils.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <openxr/openxr.hpp>

namespace cvr
{
class ReferenceSpace final
{
	class PrivateKey
	{};

public:
	struct Desc
	{
		/// Required.
		xr::ReferenceSpaceType type CVR_REQUIRED;
		/// Optional. Default: At origin.
		glm::vec3 position{0.0f, 0.0f, 0.0f};
		/// Optional. Default: No rotation.
		glm::quat orientation{0.0f, 0.0f, 0.0f, 1.0f};
	};

	[[nodiscard]]
	static ReferenceSpacePtr create(const DeviceSessionPtr& device_session, Desc&& desc);

	explicit ReferenceSpace(PrivateKey, const DeviceSessionPtr& device_session, Desc&& desc);

	ReferenceSpace(const ReferenceSpace&) = delete;
	ReferenceSpace(ReferenceSpace&&) = delete;

	ReferenceSpace& operator=(const ReferenceSpace&) = delete;
	ReferenceSpace& operator=(ReferenceSpace&&) = delete;

	~ReferenceSpace();

	[[nodiscard]]
	const DeviceSessionPtr& getDeviceSession() const;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	const xr::Space& getHandle();

private:
	DeviceSessionPtr m_device_session;

	Desc m_desc;

	xr::DispatchLoaderDynamic& m_dispatcher;

	xr::Space m_handle{};

	void createSpace();
};
}
