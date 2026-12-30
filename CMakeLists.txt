cmake_minimum_required(VERSION 3.28)

# ---- Project ----

project(
	CyphVR
	VERSION 1.0.0
	LANGUAGES CXX
)

# ---- Include guards ----

if (PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
	message(FATAL_ERROR "In-source builds not allowed. Please make a new directory (called a build directory) and run CMake from there.")
endif ()

# ---- Options ----

option(CYPHVR_INSTALL "Install CyphVR" OFF)
option(CYPHVR_ENABLE_SAMPLE "Enable sample" OFF)

# ---- Dependency: Cyphall/CyphGPU ----

find_package(CyphGPU CONFIG REQUIRED)

# ---- Dependency: OpenXR ----

find_package(OpenXR CONFIG REQUIRED)

# ---- Library ----

add_library(CyphVR)
add_library(CyphVR::CyphVR ALIAS CyphVR)

target_sources(CyphVR PRIVATE
	"src/cpp/CyphVR/Utils.cpp"
	"src/cpp/CyphVR/Context.cpp"
	"src/cpp/CyphVR/ContextSession.cpp"
	"src/cpp/CyphVR/Device.cpp"
	"src/cpp/CyphVR/DeviceSession.cpp"
	"src/cpp/CyphVR/Swapchain.cpp"
	"src/cpp/CyphVR/ReferenceSpace.cpp"
	"src/cpp/CyphVR/Layer/ProjectionLayer.cpp"
)

target_sources(CyphVR PUBLIC FILE_SET HEADERS BASE_DIRS "src/cpp" FILES
	"src/cpp/CyphVR/fwd.hpp"
	"src/cpp/CyphVR/Utils.hpp"
	"src/cpp/CyphVR/Context.hpp"
	"src/cpp/CyphVR/ContextSession.hpp"
	"src/cpp/CyphVR/Device.hpp"
	"src/cpp/CyphVR/DeviceSession.hpp"
	"src/cpp/CyphVR/Swapchain.hpp"
	"src/cpp/CyphVR/ReferenceSpace.hpp"
	"src/cpp/CyphVR/Layer/ILayer.hpp"
	"src/cpp/CyphVR/Layer/ProjectionLayer.hpp"
)

target_precompile_headers(CyphVR PRIVATE <vulkan/vulkan.hpp> <openxr/openxr_platform.h> <openxr/openxr.hpp>)

set_target_properties(CyphVR PROPERTIES CXX_EXTENSIONS OFF)
set_target_properties(CyphVR PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO TRUE)
set_target_properties(CyphVR PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
set_target_properties(CyphVR PROPERTIES CXX_SCAN_FOR_MODULES OFF)

target_compile_features(CyphVR PUBLIC cxx_std_23)

# Enable all warnings + warning-as-error in Release
if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	target_compile_options(CyphVR PRIVATE /W4)
	target_compile_options(CyphVR PRIVATE $<$<CONFIG:Release>:/WX>)
elseif (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
	target_compile_options(CyphVR PRIVATE -Wall -Wextra -Wpedantic)
	target_compile_options(CyphVR PRIVATE $<$<CONFIG:Release>:-Werror>)
else ()
	message(FATAL_ERROR "Unknown compiler frontend variant: ${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}")
endif ()

# OpenXR-Hpp heavily depends on aliasing
if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
	target_compile_options(CyphVR PUBLIC -fno-strict-aliasing)
endif ()

# ---- Install ----

if (CYPHVR_INSTALL)
	install(
		TARGETS CyphVR
		EXPORT CyphVRTargets
		FILE_SET HEADERS
	)

	install(
		EXPORT CyphVRTargets
		DESTINATION "lib/cmake/CyphVR"
		NAMESPACE CyphVR::
	)

	include(CMakePackageConfigHelpers)
	configure_package_config_file(
		"${CMAKE_CURRENT_SOURCE_DIR}/cmake/install/Config.cmake.in"
		"${CMAKE_CURRENT_BINARY_DIR}/CyphVRConfig.cmake"
		INSTALL_DESTINATION "lib/cmake/CyphVR"
	)
	write_basic_package_version_file(
		"${CMAKE_CURRENT_BINARY_DIR}/CyphVRConfigVersion.cmake"
		COMPATIBILITY SameMinorVersion
	)

	install(
		FILES
			"${CMAKE_CURRENT_BINARY_DIR}/CyphVRConfig.cmake"
			"${CMAKE_CURRENT_BINARY_DIR}/CyphVRConfigVersion.cmake"
		DESTINATION "lib/cmake/CyphVR"
	)
endif ()

# ---- Dependency: Cyphall/CyphGPU ----

target_link_libraries(CyphVR PUBLIC CyphGPU::CyphGPU)

# ---- Dependency: OpenXR ----

target_link_libraries(CyphVR PUBLIC OpenXR::headers OpenXR::openxr_loader)

target_compile_definitions(CyphVR PUBLIC XR_NO_PROTOTYPES)
target_compile_definitions(CyphVR PUBLIC XR_USE_GRAPHICS_API_VULKAN)
target_compile_definitions(CyphVR PUBLIC OPENXR_HPP_NO_DEFAULT_DISPATCH)

target_compile_definitions(CyphVR PUBLIC $<$<BOOL:${CYPHGPU_ENABLE_PLATFORM_WIN32}>:XR_USE_PLATFORM_WIN32;NOMINMAX>)
target_compile_definitions(CyphVR PUBLIC $<$<BOOL:${CYPHGPU_ENABLE_PLATFORM_XCB}>:XR_USE_PLATFORM_XCB>)
target_compile_definitions(CyphVR PUBLIC $<$<BOOL:${CYPHGPU_ENABLE_PLATFORM_WAYLAND}>:XR_USE_PLATFORM_WAYLAND>)

# ---- Sample ----

if (CYPHVR_ENABLE_SAMPLE)
	add_subdirectory("sample")
endif ()
