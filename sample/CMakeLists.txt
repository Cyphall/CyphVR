# ---- Dependency: boostorg/scope ----

find_package(boost_scope CONFIG REQUIRED)

# ---- Dependency: nothings/stb ----

find_package(Stb REQUIRED)

# ---- Library ----

add_executable(CyphVR_sample)

target_sources(CyphVR_sample PRIVATE
	"src/cpp/CyphVR_sample/Main.cpp"
)

target_sources(CyphVR_sample PUBLIC FILE_SET HEADERS BASE_DIRS "src/cpp" FILES
	"src/cpp/CyphVR_sample/texture.h"
	"src/cpp/CyphVR_sample/mesh.h"
)

cgpu_target_shader_pipelines(CyphVR_sample shaders "src/slang" FILES
	"src/slang/shader.slang"
)

set_target_properties(CyphVR_sample PROPERTIES CXX_EXTENSIONS OFF)
set_target_properties(CyphVR_sample PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO TRUE)
set_target_properties(CyphVR_sample PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
set_target_properties(CyphVR_sample PROPERTIES CXX_SCAN_FOR_MODULES OFF)

target_compile_features(CyphVR_sample PRIVATE cxx_std_23)

# Enable all warnings + warning-as-error in Release
if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
	target_compile_options(CyphVR_sample PRIVATE /W4)
	target_compile_options(CyphVR_sample PRIVATE $<$<CONFIG:Release>:/WX>)
elseif (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
	target_compile_options(CyphVR_sample PRIVATE -Wall -Wextra -Wpedantic)
	target_compile_options(CyphVR_sample PRIVATE $<$<CONFIG:Release>:-Werror>)
else ()
	message(FATAL_ERROR "Unknown compiler frontend variant: ${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}")
endif ()

install(
	TARGETS CyphVR_sample
)

file(GLOB COPYRIGHT_FILES "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/*/copyright")
foreach (COPYRIGHT_FILE IN LISTS COPYRIGHT_FILES)
	cmake_path(GET COPYRIGHT_FILE PARENT_PATH COPYRIGHT_PORT_DIR)
	cmake_path(GET COPYRIGHT_PORT_DIR FILENAME COPYRIGHT_PORT)
	if (NOT COPYRIGHT_PORT MATCHES "^vcpkg-")
		install(
			FILES "${COPYRIGHT_FILE}"
			DESTINATION "share/CyphVR_sample/third-party-licenses"
			RENAME "${COPYRIGHT_PORT}.txt"
		)
	endif ()
endforeach ()

install(
	FILES "${CMAKE_CURRENT_SOURCE_DIR}/vkcube-license.txt"
	DESTINATION "share/CyphVR_sample/third-party-licenses"
	RENAME "vulkan-tools.txt"
)

# ---- Dependency: CyphVR ----

target_link_libraries(CyphVR_sample PRIVATE CyphVR::CyphVR)

# ---- Dependency: boostorg/scope ----

target_link_libraries(CyphVR_sample PRIVATE Boost::scope)

# ---- Dependency: nothings/stb ----

target_include_directories(CyphVR_sample PRIVATE ${Stb_INCLUDE_DIR})
