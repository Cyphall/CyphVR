#pragma once

#include <string_view>
#include <CyphGPU/Context.hpp>
#include <CyphGPU/Device.hpp>

#if __has_cpp_attribute(clang::require_explicit_initialization)
#	define CVR_REQUIRED [[clang::require_explicit_initialization]]
#else
#	define CVR_REQUIRED
#endif

namespace cvr
{
struct StringHash : std::hash<std::string_view>
{
	using is_transparent = void;
};

struct StringLess : std::less<std::string_view>
{
	using is_transparent = void;
};

struct StringEqualTo : std::equal_to<std::string_view>
{
	using is_transparent = void;
};

[[nodiscard]]
std::vector<cgpu::Context::CapabilityDesc> getSupportedVRGPUCaps(const cgpu::ContextPtr& context);

[[nodiscard]]
std::vector<cgpu::Device::CapabilityDesc> getSupportedVRGPUCaps(const cgpu::DevicePtr& device);
}
