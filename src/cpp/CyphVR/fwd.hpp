#pragma once

#include <memory>

namespace cvr
{
class Context;
class ContextSession;
class Device;
class DeviceSession;
class Swapchain;
class ReferenceSpace;

using ContextPtr = std::shared_ptr<Context>;
using ContextSessionPtr = std::shared_ptr<ContextSession>;
using DevicePtr = std::shared_ptr<Device>;
using DeviceSessionPtr = std::shared_ptr<DeviceSession>;
using SwapchainPtr = std::shared_ptr<Swapchain>;
using ReferenceSpacePtr = std::shared_ptr<ReferenceSpace>;
}
