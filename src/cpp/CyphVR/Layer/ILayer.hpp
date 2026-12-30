#pragma once

#include <openxr/openxr.hpp>

namespace cvr
{
class ILayer
{
public:
	virtual ~ILayer() = default;

protected:
	friend class DeviceSession;

	virtual const xr::CompositionLayerBaseHeader* getPtr() const = 0;
};
}
