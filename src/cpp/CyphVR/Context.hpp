#pragma once

#include <CyphVR/fwd.hpp>

#include <boost/optional.hpp>
#include <magic_enum/magic_enum.hpp>
#include <openxr/openxr.hpp>

namespace cvr
{
using xr::operator|;
using xr::operator&;
using xr::operator^;
using xr::operator~;

class Context final
{
	class PrivateKey
	{};

public:
	struct Desc
	{};

	enum class Capability : uint8_t
	{
		eCore = 1 << 0,
		eLocalFloor = 1 << 1,
		eCompositionLayerDepth = 1 << 2,
	};

	using Capabilities = xr::Flags<Capability>;

	struct CapabilityDesc
	{
		std::vector<std::string> extensions;
	};

	static constexpr xr::Version OPENXR_API_VERSION{XR_API_VERSION_1_0};

	[[nodiscard]]
	static std::optional<ContextPtr> tryCreate(Desc&& desc);

	explicit Context(PrivateKey, Desc&& desc);

	Context(const Context&) = delete;
	Context(Context&&) = delete;

	Context& operator=(const Context&) = delete;
	Context& operator=(Context&&) = delete;

	[[nodiscard]]
	const Desc& getDesc() const;

	[[nodiscard]]
	xr::DispatchLoaderDynamic& getDispatcher() const;

	[[nodiscard]]
	Capabilities getCapabilities() const;

	[[nodiscard]]
	bool supportsCustomCapability(const CapabilityDesc& cap_desc) const;

	[[nodiscard]]
	std::vector<std::string> getAvailableLayers() const;

private:
	friend class ContextSession;

	Desc m_desc{};

	mutable xr::DispatchLoaderDynamic m_dispatcher{};

	Capabilities m_capabilities{};

	[[nodiscard]]
	static boost::optional<const CapabilityDesc&> getCapabilityDesc(Capability capability);

	[[nodiscard]]
	bool supportsCapabilityDesc(const CapabilityDesc& cap_desc) const;

	void checkCapabilitySupport();
};

inline Context::Capabilities operator|(Context::Capability bit0, Context::Capability bit1)
{
	return Context::Capabilities{bit0} | bit1;
}
}

// NOLINTBEGIN(readability-identifier-naming)
template<>
struct magic_enum::customize::enum_range<cvr::Context::Capability>
{
	static constexpr bool is_flags = true;
};

// NOLINTEND(readability-identifier-naming)
