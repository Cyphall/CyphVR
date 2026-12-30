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
#include <CyphVR/ReferenceSpace.hpp>
#include <CyphVR/Swapchain.hpp>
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
}

int main()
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
		return 1;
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
			return 1;
		}
	}

	cvr::ContextSessionPtr vr_context_session = cvr::ContextSession::create(
		*vr_context,
		{
			.application_name = "CyphVR sample",
			.enabled_layers = enabled_layers,
		}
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

	// Create GPU context
	cgpu::ContextPtr gpu_context = cgpu::Context::create({
		.shader_bundles = {&shaders},
	});

	auto gpu_context_caps =
		cgpu::Context::Capability::eCore;
	if ((gpu_context->getCapabilities() & gpu_context_caps) != gpu_context_caps)
	{
		spdlog::error("GPU context is not compatible.");
		return 1;
	}

	// Create GPU context session
	cgpu::ContextSessionPtr gpu_context_session = cgpu::ContextSession::create(
		gpu_context,
		{
			.application_name = vr_context_session->getDesc().application_name,
			.application_version = vr_context_session->getDesc().application_version,
			.custom_capabilities = {(*vr_device)->makeGPUContextCapability()},
		}
	);

	// Select GPU device
	cgpu::DevicePtr gpu_device = (*vr_device)->getRequiredGPUDevice(gpu_context_session);

	auto gpu_device_caps =
		cgpu::Device::Capability::eCore;
	if ((gpu_device->getCapabilities() & gpu_device_caps) != gpu_device_caps)
	{
		spdlog::error("Required VR device is not compatible.");
		return 1;
	}

	// Create GPU device session
	cgpu::DeviceSessionPtr gpu_device_session = cgpu::DeviceSession::create(
		gpu_device,
		{
			.custom_capabilities = {(*vr_device)->makeGPUDeviceCapability()},
		}
	);
	auto clean_device = boost::scope::make_scope_exit([&] { gpu_device_session->waitIdle(); });

	// Create VR device session
	cvr::DeviceSessionPtr vr_device_session = cvr::DeviceSession::create(
		*vr_device,
		{
			.gpu_device_session = gpu_device_session,
		}
	);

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

	// Create VR color swapchain
	cvr::SwapchainPtr vr_color_swapchain = cvr::Swapchain::create(
		vr_device_session,
		{
			.format = *vr_swapchain_color_format,
			.extent = {
				(*vr_device)->getViewConfigViews().front().recommendedImageRectWidth,
				(*vr_device)->getViewConfigViews().front().recommendedImageRectHeight,
			},
			.usages = xr::SwapchainUsageFlagBits::ColorAttachment,
		}
	);

	// Create VR depth swapchain
	cvr::SwapchainPtr vr_depth_swapchain = cvr::Swapchain::create(
		vr_device_session,
		{
			.format = *vr_swapchain_depth_format,
			.extent = vr_color_swapchain->getDesc().extent,
			.usages = xr::SwapchainUsageFlagBits::DepthStencilAttachment,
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
	while (running)
	{
		while (vr_context_session->pollEvent(event_data))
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
			xr::FrameState frame_state;
			{
				xr::FrameWaitInfo wait_info;

				frame_state = vr_device_session->getHandle().waitFrame(wait_info, vr_device_session->getDispatcher());
			}

			float delta_time = static_cast<float>(static_cast<double>(frame_state.predictedDisplayPeriod.get()) / 1000000000.0);

			rotation += 180.0f * delta_time;

			{
				xr::FrameBeginInfo begin_info;

				std::unique_lock lock{*vr_device_session->getGPUQueue()};
				vr_device_session->getHandle().beginFrame(begin_info, vr_device_session->getDispatcher());
			}

			struct ILayer
			{
				virtual ~ILayer() = default;

				virtual const xr::CompositionLayerBaseHeader* get() const = 0;
			};

			std::vector<std::unique_ptr<ILayer>> layers;
			if (frame_state.shouldRender)
			{
				std::vector<xr::View> views;
				bool view_valid;
				{
					xr::ViewLocateInfo locate_info;
					locate_info.viewConfigurationType = xr::ViewConfigurationType::PrimaryStereo;
					locate_info.displayTime = frame_state.predictedDisplayTime;
					locate_info.space = vr_reference_space->getHandle();

					xr::ViewState state;

					views = vr_device_session->getHandle().locateViewsToVector(locate_info, state, vr_device_session->getDispatcher());

					view_valid = state.viewStateFlags & xr::ViewStateFlagBits::PositionValid &&
					             state.viewStateFlags & xr::ViewStateFlagBits::OrientationValid;
				}

				if (view_valid)
				{
					auto color_image = vr_color_swapchain->acquireImage();
					auto depth_image = vr_depth_swapchain->acquireImage();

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

								for (auto [i, view] : std::views::enumerate(views))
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

					vr_color_swapchain->releaseImage();
					vr_depth_swapchain->releaseImage();

					{
						struct LayerProjection : ILayer
						{
							std::array<xr::CompositionLayerProjectionView, 2> views;
							std::array<xr::CompositionLayerDepthInfoKHR, 2> depths;
							xr::CompositionLayerProjection main;

							const xr::CompositionLayerBaseHeader* get() const override
							{
								return &main;
							}
						};

						auto& layer = static_cast<LayerProjection&>(*layers.emplace_back(std::make_unique<LayerProjection>()));

						for (auto [i, view] : std::views::enumerate(views))
						{
							layer.views[i].pose = view.pose;
							layer.views[i].fov = view.fov;
							layer.views[i].subImage.swapchain = vr_color_swapchain->getHandle();
							layer.views[i].subImage.imageRect.offset.x = 0;
							layer.views[i].subImage.imageRect.offset.y = 0;
							layer.views[i].subImage.imageRect.extent.width = color_image->getDesc().extent.x;
							layer.views[i].subImage.imageRect.extent.height = color_image->getDesc().extent.y;
							layer.views[i].subImage.imageArrayIndex = static_cast<uint32_t>(i);
							layer.views[i].next = &layer.depths[i];

							layer.depths[i].subImage.swapchain = vr_depth_swapchain->getHandle();
							layer.depths[i].subImage.imageRect.offset.x = 0;
							layer.depths[i].subImage.imageRect.offset.y = 0;
							layer.depths[i].subImage.imageRect.extent.width = color_image->getDesc().extent.x;
							layer.depths[i].subImage.imageRect.extent.height = color_image->getDesc().extent.y;
							layer.depths[i].subImage.imageArrayIndex = static_cast<uint32_t>(i);
							layer.depths[i].minDepth = 0.0f;
							layer.depths[i].maxDepth = 1.0f;
							layer.depths[i].nearZ = FUCKINGWIN32HEADER_NEAR;
							layer.depths[i].farZ = FUCKINGWIN32HEADER_FAR;
						}

						layer.main.layerFlags = {};
						layer.main.space = vr_reference_space->getHandle();
						layer.main.viewCount = static_cast<uint32_t>(layer.views.size());
						layer.main.views = layer.views.data();
					}
				}
			}

			{
				std::vector<const xr::CompositionLayerBaseHeader*> xr_layers;
				for (const auto& layer : layers)
				{
					xr_layers.emplace_back(layer->get());
				}

				xr::FrameEndInfo end_info;
				end_info.displayTime = frame_state.predictedDisplayTime;
				end_info.environmentBlendMode = xr::EnvironmentBlendMode::Opaque;
				end_info.layerCount = static_cast<uint32_t>(xr_layers.size());
				end_info.layers = xr_layers.data();

				std::unique_lock lock{*vr_device_session->getGPUQueue()};
				vr_device_session->getHandle().endFrame(end_info, vr_device_session->getDispatcher());
			}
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
