#include <CyphVR_sample/mesh.h>
#include <CyphVR_sample/texture.h>

#include <boost/scope/scope_exit.hpp>
#include <CyphGPU/Buffer.hpp>
#include <CyphGPU/CommandContext.hpp>
#include <CyphGPU/CommandRecorder.hpp>
#include <CyphGPU/Context.hpp>
#include <CyphGPU/ContextSession.hpp>
#include <CyphGPU/Device.hpp>
#include <CyphGPU/DeviceSession.hpp>
#include <CyphGPU/GraphicsPassContext.hpp>
#include <CyphGPU/Image.hpp>
#include <CyphGPU/Sampler.hpp>
#include <CyphGPU/ShaderBundle.hpp>
#include <CyphGPU/ShaderTypes.hpp>
#include <CyphVR/Context.hpp>
#include <CyphVR/ContextSession.hpp>
#include <CyphVR/Device.hpp>
#include <CyphVR/DeviceSession.hpp>
#include <CyphVR/Layer/ProjectionLayer.hpp>
#include <CyphVR/ReferenceSpace.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtx/transform.hpp>
#include <ranges>
#include <spdlog/spdlog.h>
#include <tracy/Tracy.hpp>
#include <vulkan/vulkan.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

using namespace cgpu::shader_types;

CGPU_DECLARE_SHADER_BUNDLE(shaders)

namespace
{
void uploadResources(
	const cgpu::DeviceSessionPtr& device_session,
	cgpu::BufferPtr& position_buffer,
	cgpu::BufferPtr& tex_coord_buffer,
	cgpu::ImagePtr& texture
)
{
	cgpu::CommandContext cmd_ctx{device_session};

	{
		auto cmd_rec = cmd_ctx.createRecorder(*device_session->tryGetQueue(cgpu::Queue::Type::eGraphics));

		{
			position_buffer = cgpu::Buffer::create(
				device_session,
				{
					.name = "Position buffer",
					.size = POSITION_DATA.size() * sizeof(glm::vec3),
					.usages = vk::BufferUsageFlagBits2::eTransferDst,
					.min_alignment = alignof(glm::vec3),
				}
			);

			cgpu::BufferPtr staging_buffer = cgpu::Buffer::create(
				device_session,
				{
					.name = "Position staging buffer",
					.size = position_buffer->getDesc().size,
					.usages = vk::BufferUsageFlagBits2::eTransferSrc,
					.memory_type = cgpu::MemoryType::eCPUUncached,
				}
			);

			std::memcpy(staging_buffer->getHostPtr(), POSITION_DATA.data(), staging_buffer->getDesc().size);

			cmd_rec.copyBufferToBuffer({
				.src_buffer = staging_buffer,
				.dst_buffer = position_buffer,
			});

			cmd_rec.makeImmutableAfterSubmit(position_buffer);
		}

		{
			tex_coord_buffer = cgpu::Buffer::create(
				device_session,
				{
					.name = "Tex coord buffer",
					.size = TEX_COORD_DATA.size() * sizeof(glm::vec2),
					.usages = vk::BufferUsageFlagBits2::eTransferDst,
					.min_alignment = alignof(glm::vec2),
				}
			);

			cgpu::BufferPtr staging_buffer = cgpu::Buffer::create(
				device_session,
				{
					.name = "Tex coord staging buffer",
					.size = tex_coord_buffer->getDesc().size,
					.usages = vk::BufferUsageFlagBits2::eTransferSrc,
					.memory_type = cgpu::MemoryType::eCPUUncached,
				}
			);

			std::memcpy(staging_buffer->getHostPtr(), TEX_COORD_DATA.data(), staging_buffer->getDesc().size);

			cmd_rec.copyBufferToBuffer({
				.src_buffer = staging_buffer,
				.dst_buffer = tex_coord_buffer,
			});

			cmd_rec.makeImmutableAfterSubmit(tex_coord_buffer);
		}

		{
			int width{};
			int height{};
			stbi_uc* data = stbi_load_from_memory(TEXTURE_DATA.data(), static_cast<int>(TEXTURE_DATA.size()), &width, &height, nullptr, STBI_rgb_alpha);

			texture = cgpu::Image::create(
				device_session,
				{
					.name = "Texture",
					.format = vk::Format::eR8G8B8A8Srgb,
					.extent = {width, height, 1},
					.usages = vk::ImageUsageFlagBits2KHR::eTransferSrc |
					          vk::ImageUsageFlagBits2KHR::eTransferDst |
					          vk::ImageUsageFlagBits2KHR::eSampled,
					.levels = cgpu::calcImageMaxLevelCount({width, height, 1}),
				}
			);

			cgpu::BufferPtr staging_buffer = cgpu::Buffer::create(
				device_session,
				{
					.name = "Texture staging buffer",
					.size = cgpu::calcImageByteSize(texture->getDesc().format, texture->getDesc().extent, 1),
					.usages = vk::BufferUsageFlagBits2::eTransferSrc,
					.memory_type = cgpu::MemoryType::eCPUUncached,
				}
			);

			std::memcpy(staging_buffer->getHostPtr(), data, staging_buffer->getDesc().size);

			stbi_image_free(data);

			cmd_rec.copyBufferToImage({
				.src_buffer = staging_buffer,
				.dst_image = texture,
			});

			for (uint32_t i = 1; i < texture->getDesc().levels; i++)
			{
				cmd_rec.blit({
					.src_image = texture,
					.dst_image = texture,
					.filter = vk::Filter::eLinear,
					.ranges = {{
						{
							.src = {.level = i - 1},
							.dst = {.level = i - 0},
						},
					}},
				});
			}

			cmd_rec.makeImmutableAfterSubmit(texture);
		}

		cmd_rec.submit();
	}
}

glm::mat4 xrPoseToViewMatrix(const xr::Posef& pose)
{
	glm::quat orientation = std::bit_cast<glm::quat>(pose.orientation);
	glm::vec3 position = std::bit_cast<glm::vec3>(pose.position);

	const glm::mat4 eyeToWorld =
		glm::translate(glm::mat4(1.0f), position) *
		glm::mat4_cast(orientation);

	return glm::affineInverse(eyeToWorld);
}

constexpr float FUCKINGWIN32HEADER_NEAR = 0.1f;
constexpr float FUCKINGWIN32HEADER_FAR = 100.0f;

glm::mat4 xrFovToProjectionMatrix(const xr::Fovf& fov)
{
	float l = FUCKINGWIN32HEADER_NEAR * std::tan(fov.angleLeft);
	float r = FUCKINGWIN32HEADER_NEAR * std::tan(fov.angleRight);
	float b = FUCKINGWIN32HEADER_NEAR * std::tan(fov.angleDown);
	float t = FUCKINGWIN32HEADER_NEAR * std::tan(fov.angleUp);

	return glm::frustum(l, r, t, b, FUCKINGWIN32HEADER_NEAR, FUCKINGWIN32HEADER_FAR);
}

std::optional<cgpu::DeviceSessionPtr> tryCreateGPUDeviceSession()
{
	// Create GPU context
	cgpu::ContextPtr gpu_context = cgpu::Context::create({
		.shader_bundles = {&shaders},
	});

	auto gpu_context_caps =
		cgpu::Context::Capability::eCore;
	if ((gpu_context->getCapabilities() & gpu_context_caps) != gpu_context_caps)
	{
		spdlog::error("GPU context is not compatible.");
		return std::nullopt;
	}

	// Create GPU context session
	cgpu::ContextSessionPtr gpu_context_session = cgpu::ContextSession::create(
		gpu_context,
		{
			.application_name = "CyphVR sample",
			.custom_capabilities = cvr::getSupportedVRGPUCaps(gpu_context),
		}
	);

	// Select GPU device
	std::optional<cgpu::DevicePtr> gpu_device;
	for (const cgpu::DevicePtr& device : gpu_context_session->getDevices())
	{
		if (device->getCapabilities() & cgpu::Device::Capability::eCore)
		{
			gpu_device = device;
			break;
		}
	}

	if (!gpu_device)
	{
		spdlog::error("Could not find a compatible device.");
		return std::nullopt;
	}

	// Create GPU device session
	return cgpu::DeviceSession::create(
		*gpu_device,
		{
			.custom_capabilities = cvr::getSupportedVRGPUCaps(*gpu_device),
		}
	);
}

std::optional<cvr::DeviceSessionPtr> tryCreateVRDeviceSession(const cgpu::DeviceSessionPtr& gpu_device_session)
{
	// Create VR context
	std::optional<cvr::ContextPtr> vr_context;
	do
	{
		vr_context = cvr::Context::tryCreate({});
		if (vr_context)
		{
			break;
		}

		spdlog::info("Waiting for OpenXR Runtime...");
		std::this_thread::sleep_for(std::chrono::seconds{1});
	}
	while (true);

	auto vr_context_caps =
		cvr::Context::Capability::eCore |
		cvr::Context::Capability::eCompositionLayerDepth;
	if (((*vr_context)->getCapabilities() & vr_context_caps) != vr_context_caps)
	{
		spdlog::error("VR context is not compatible.");
		return std::nullopt;
	}

	// Create VR context session
	std::vector<const char*> enabled_layers;
#if !defined(NDEBUG)
	enabled_layers.emplace_back("XR_APILAYER_LUNARG_core_validation");
	enabled_layers.emplace_back("XR_APILAYER_KHRONOS_best_practices_validation");
#endif

	auto supported_layers = (*vr_context)->getAvailableLayers();
	for (const auto& layer : enabled_layers)
	{
		if (!std::ranges::contains(supported_layers, layer))
		{
			spdlog::error("VR layer {} is not available.", layer);
			return std::nullopt;
		}
	}

	cvr::ContextSessionPtr vr_context_session = cvr::ContextSession::create(
		*vr_context,
		{
			.application_name = gpu_device_session->getDevice()->getContextSession()->getDesc().application_name,
			.application_version = gpu_device_session->getDevice()->getContextSession()->getDesc().application_version,
			.enabled_layers = enabled_layers,
		}
	);

	spdlog::info(
		"Runtime: {} {}",
		vr_context_session->getRuntimeName(),
		xr::to_string(vr_context_session->getRuntimeVersion())
	);

	// Create VR device
	std::optional<cvr::DevicePtr> vr_device;
	do
	{
		vr_device = cvr::Device::tryCreate(
			vr_context_session,
			{
				.form_factor = xr::FormFactor::HeadMountedDisplay,
			}
		);
		if (vr_device)
		{
			break;
		}

		spdlog::info("Waiting for OpenXR System...");
		std::this_thread::sleep_for(std::chrono::seconds{1});
	}
	while (true);

	if (!(*vr_device)->isGPUDeviceSessionCompatible(gpu_device_session))
	{
		spdlog::error("Used GPU device is not compatible with this OpenXR Runtime.");
		return std::nullopt;
	}

	// Create VR device session
	return cvr::DeviceSession::create(
		*vr_device,
		{
			.gpu_device_session = gpu_device_session,
		}
	);
}
}

int main()
{
	cgpu::DeviceSessionPtr gpu_device_session;
	if (auto maybe_gpu_device_session = tryCreateGPUDeviceSession())
	{
		gpu_device_session = *maybe_gpu_device_session;
	}
	else
	{
		return 1;
	}
	auto clean_device = boost::scope::make_scope_exit([&] { gpu_device_session->waitIdle(); });

	cvr::DeviceSessionPtr vr_device_session;
	if (auto maybe_vr_device_session = tryCreateVRDeviceSession(gpu_device_session))
	{
		vr_device_session = *maybe_vr_device_session;
	}
	else
	{
		return 1;
	}

	// Create VR reference space
	cvr::ReferenceSpacePtr vr_reference_space = cvr::ReferenceSpace::create(
		vr_device_session,
		{
			.type = xr::ReferenceSpaceType::Local,
			.position = {0.0f, -0.2f, -0.7f},
		}
	);

	// Select VR swapchain format
	auto vr_swapchain_color_format = vr_device_session->selectBestSwapchainFormat({{vk::Format::eR8G8B8A8Srgb}});
	auto vr_swapchain_depth_format = vr_device_session->selectBestSwapchainFormat({{vk::Format::eD32Sfloat}});
	if (!vr_swapchain_color_format || !vr_swapchain_depth_format)
	{
		spdlog::error("Could not find a suitable swapchain format.");
		return 1;
	}

	// Create VR projection layer
	cvr::ProjectionLayerPtr vr_proj_layer = cvr::ProjectionLayer::create(
		vr_device_session,
		{
			.color_format = *vr_swapchain_color_format,
			.depth_format = *vr_swapchain_depth_format,
			.color_usages = xr::SwapchainUsageFlagBits::ColorAttachment,
			.depth_usages = xr::SwapchainUsageFlagBits::DepthStencilAttachment,
			.extent = {
				vr_device_session->getDevice()->getViewConfigViews().front().recommendedImageRectWidth,
				vr_device_session->getDevice()->getViewConfigViews().front().recommendedImageRectHeight,
			},
		}
	);

	// Upload vertex buffers
	cgpu::BufferPtr position_buffer;
	cgpu::BufferPtr tex_coord_buffer;
	cgpu::ImagePtr texture;
	uploadResources(gpu_device_session, position_buffer, tex_coord_buffer, texture);

	// Create sampler
	cgpu::SamplerPtr sampler = cgpu::Sampler::create(
		gpu_device_session,
		{
			.min_filter = vk::Filter::eLinear,
			.mag_filter = vk::Filter::eLinear,
			.mipmap_mode = vk::SamplerMipmapMode::eLinear,
			.wrapping_u = vk::SamplerAddressMode::eClampToEdge,
			.wrapping_v = vk::SamplerAddressMode::eClampToEdge,
			.anisotropy = 16.0f,
		}
	);

	// Create pipeline states
	cgpu::VertexInputStatePtr vertex_input_state = cgpu::VertexInputState::create(
		gpu_device_session,
		{
			.topology = vk::PrimitiveTopology::eTriangleList,
		}
	);

	cgpu::PreRasterizationShaderStatePtr pre_rasterization_shader_state = cgpu::PreRasterizationShaderState::create(
		gpu_device_session,
		{
			.vertex_shader = {.source = "shader.slang"},
			.view_mask = 0b11,
		}
	);

	cgpu::FragmentShaderStatePtr fragment_shader_state = cgpu::FragmentShaderState::create(
		gpu_device_session,
		{
			.fragment_shader = {{.source = "shader.slang"}},
			.depth_state = {{
				.test_pass_condition = vk::CompareOp::eLess,
				.write_enabled = true,
			}},
			.view_mask = 0b11,
		}
	);

	cgpu::FragmentOutputStatePtr fragment_output_state = cgpu::FragmentOutputState::create(
		gpu_device_session,
		{
			.color_attachments = {
				{
					.format = vk::Format::eR8G8B8A8Srgb,
				},
			},
			.depth_stencil_attachment = {{
				.format = vk::Format::eD32Sfloat,
			}},
		}
	);

	cgpu::CommandContext cmd_ctx{gpu_device_session};

	// Run render loop
	float rotation = 0.0f;
	bool running = true;
	xr::EventDataBuffer event_data{};
	std::optional<xr::Time> previous_display_time;
	while (running)
	{
		while (vr_device_session->getDevice()->getContextSession()->pollEvent(event_data))
		{
			switch (event_data.type)
			{
			case xr::StructureType::EventDataEventsLost:
			{
				auto& events_lost = reinterpret_cast<xr::EventDataEventsLost&>(event_data);
				spdlog::warn("Lost XR events: {}", events_lost.lostEventCount);
				break;
			}
			case xr::StructureType::EventDataInstanceLossPending:
			{
				running = false;
				break;
			}
			case xr::StructureType::EventDataInteractionProfileChanged:
			{
				auto& interaction_profile_changed = reinterpret_cast<xr::EventDataInteractionProfileChanged&>(event_data);
				if (interaction_profile_changed.session == vr_device_session->getHandle())
				{
					spdlog::info("Interaction profile changed.");
				}
				break;
			}
			case xr::StructureType::EventDataReferenceSpaceChangePending:
			{
				auto& reference_space_change_pending = reinterpret_cast<xr::EventDataReferenceSpaceChangePending&>(event_data);
				if (reference_space_change_pending.session == vr_device_session->getHandle())
				{
					spdlog::info("Reference space changed.");
				}
				break;
			}
			case xr::StructureType::EventDataSessionStateChanged:
			{
				auto& session_state_changed = reinterpret_cast<xr::EventDataSessionStateChanged&>(event_data);
				if (session_state_changed.session == vr_device_session->getHandle())
				{
					spdlog::info("State changed: {}.", xr::to_string(session_state_changed.state));

					switch (session_state_changed.state)
					{
					case xr::SessionState::Ready:
					{
						vr_device_session->begin();
						break;
					}
					case xr::SessionState::Stopping:
					{
						vr_device_session->end();
						break;
					}
					case xr::SessionState::Exiting:
					{
						running = false;
						break;
					}
					case xr::SessionState::LossPending:
					{
						running = false;
						break;
					}
					default:
						break;
					}
				}
				break;
			}
			default:
				std::unreachable();
			}
		}

		if (vr_device_session->isRunning())
		{
			auto frame_state = vr_device_session->waitFrame();

			auto xr_delta_time =
				previous_display_time ?
					frame_state.predictedDisplayTime - *previous_display_time :
					xr::Duration::noDuration();
			previous_display_time = frame_state.predictedDisplayTime;

			float delta_time = static_cast<float>(static_cast<double>(xr_delta_time.get()) / 1000000000.0);
			rotation += 180.0f * delta_time;

			vr_device_session->beginFrame();

			std::vector<cvr::ILayerPtr> layers;
			if (frame_state.shouldRender)
			{
				auto view_location = vr_device_session->locateViews(vr_reference_space, frame_state.predictedDisplayTime);

				if (view_location.valid)
				{
					auto [color_image, depth_image] = vr_proj_layer->beginLayer();

					{
						cgpu::CommandRecorder cmd_rec = cmd_ctx.createRecorder(vr_device_session->getGPUQueue());

						cmd_rec.graphicsPass({
							.layer_mode = cgpu::CommandRecorder::GraphicsPassParams::MultiviewMask{0b11},
							.color_attachments = {
								{
									.image = color_image,
									.format = *vr_swapchain_color_format,
									.load_op = vk::AttachmentLoadOp::eClear,
									.store_op = vk::AttachmentStoreOp::eStore,
									.clear_color_value = glm::vec4{0.033f, 0.033f, 0.033f, 1.0f},
								},
							},
							.depth_stencil_attachment = {{
								.image = depth_image,
								.load_op = vk::AttachmentLoadOp::eClear,
								.store_op = vk::AttachmentStoreOp::eStore,
								.clear_depth_value = 1.0f,
							}},
							.callback = [&](cgpu::GraphicsPassContext& ctx) {
								ctx.bindPipelineStates(
									vertex_input_state,
									pre_rasterization_shader_state,
									fragment_shader_state,
									fragment_output_state
								);

								struct
								{
									float4x4 u_vp_matrix[2]{};
									float4x4 u_m_matrix{};
									float3* u_positions{};
									float2* u_tex_coords{};
									Texture2D<>::Handle u_texture{};
									SamplerState::Handle u_sampler{};
								} parameters{};

								for (auto [i, view] : std::views::enumerate(view_location.views))
								{
									parameters.u_vp_matrix[i] =
										xrFovToProjectionMatrix(view.fov) *
										xrPoseToViewMatrix(view.pose);
								}

								parameters.u_m_matrix =
									glm::rotate(glm::radians(rotation), glm::vec3{0.0f, 1.0f, 0.0f}) *
									glm::scale(glm::vec3{0.1f});
								parameters.u_positions = ctx.getBufferDevicePtr<float3>(position_buffer, cgpu::GraphicsStage::eVertex, cgpu::StorageAccess::eReadonly);
								parameters.u_tex_coords = ctx.getBufferDevicePtr<float2>(tex_coord_buffer, cgpu::GraphicsStage::eVertex, cgpu::StorageAccess::eReadonly);
								parameters.u_texture = ctx.getSampledImageDescriptor(texture, cgpu::GraphicsStage::eFragment);
								parameters.u_sampler = sampler->getDescriptor();

								ctx.draw(12 * 3, 1, 0, 0, parameters);
							},
						});

						cmd_rec.submit();
					}

					vr_proj_layer->endLayer(vr_reference_space, view_location.views, FUCKINGWIN32HEADER_NEAR, FUCKINGWIN32HEADER_FAR);

					layers.emplace_back(vr_proj_layer);
				}
			}

			vr_device_session->endFrame(frame_state.predictedDisplayTime, layers);
		}
		else
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{10});
		}

		cmd_ctx.finish();

		FrameMark;
	}

	return 0;
}
