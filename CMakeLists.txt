cmake_minimum_required(VERSION 3.24)
project(bomberman_recomp C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	message(FATAL_ERROR "Build with clang / clang-cl: the generated code relies on [[clang::musttail]].")
endif()

# The recompiler's output. BombermanUltraLive.bat --prepare passes its own (under the data folder).
set(GENERATED_DIR ${CMAKE_SOURCE_DIR}/game/generated CACHE PATH "Recompiled game code (recomp/recompile.py output)")
if(NOT EXISTS ${GENERATED_DIR}/ppu_funcs.h)
	message(FATAL_ERROR "Run the recompiler first:\n  python -I recomp/recompile.py NPUB30051/USRDIR/EBOOT.elf game/generated")
endif()

# --- third-party: SDL3 (window/input/audio), Vulkan headers, volk (Vulkan loader) ---
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
# Source archives with their SHA-256, not git clones: smaller downloads, no git history kept, and
# no Git needed to build.
FetchContent_Declare(SDL3
	URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.2.10.tar.gz
	URL_HASH SHA256=8a6ddc3e70de897f7921da275ac71e375de89dad802aa2932649d1fea9068478
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(VulkanHeaders
	URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/vulkan-sdk-1.4.304.0.tar.gz
	URL_HASH SHA256=46f8f5b6384a36c688e0c40d28d534df41d22de406493dfb5c9b7bcc29672613
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	SOURCE_SUBDIR do-not-add)      # headers only
FetchContent_Declare(volk
	URL https://github.com/zeux/volk/archive/refs/tags/vulkan-sdk-1.4.304.0.tar.gz
	URL_HASH SHA256=2a563c9dd926c804d91d7b84c59516678ccb32d039038049fc20eb22547c88fb
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	SOURCE_SUBDIR do-not-add)      # built below as a single source file
FetchContent_Declare(imgui
	URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.8.tar.gz
	URL_HASH SHA256=db3a2e02bfd6c269adf0968950573053d002f40bdfb9ef2e4a90bce804b0f286
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(stb    # stb_image: trophy icons (PNG) from TROPHY.TRP
	URL https://github.com/nothings/stb/archive/003501f6d7a8668ce8b6d875e34dd97ad0d5d5b5.tar.gz
	URL_HASH SHA256=a6c31950b3bdf05eb92258768ba2a11bd44449490574b1aac67028452288c40d
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	SOURCE_SUBDIR do-not-add)      # header only
FetchContent_Declare(glslang
	URL https://github.com/KhronosGroup/glslang/archive/refs/tags/15.1.0.tar.gz
	URL_HASH SHA256=4bdcd8cdb330313f0d4deed7be527b0ac1c115ff272e492853a6e98add61b4bc
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
# glslang: GLSL -> SPIR-V compiler only (RSX shaders are translated to GLSL at runtime)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SDL3 VulkanHeaders volk glslang imgui stb)

# Windows on ARM64 (build.cmd Release arm64): the SSE intrinsics in our code and in the
# recompiler's output come from sse2neon (MIT), which maps them to NEON. x64 doesn't fetch it.
if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(ARM64|aarch64)$")
	set(TARGET_ARM64 ON)
	FetchContent_Declare(sse2neon
		URL https://github.com/DLTcollab/sse2neon/archive/refs/tags/v1.9.1.tar.gz
		URL_HASH SHA256=6b70e7cb8c5ce4641002b85deaafe97efdf9ade9b49884edeaf678b35f0e132f
		DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
	FetchContent_MakeAvailable(sse2neon)
	include_directories(${sse2neon_SOURCE_DIR})   # for our targets below, not the libraries above
	message(STATUS "Target: ARM64 (SSE intrinsics through sse2neon)")
else()
	set(TARGET_ARM64 OFF)
endif()

add_library(volk STATIC ${volk_SOURCE_DIR}/volk.c)
target_include_directories(volk PUBLIC ${volk_SOURCE_DIR} ${vulkanheaders_SOURCE_DIR}/include)
target_compile_definitions(volk PUBLIC VK_NO_PROTOTYPES)

# Dear ImGui for the overlay (profile menu, notices), drawn over the game by the presenter.
# Its font is embedded so the executable needs no extra files.
add_library(imgui STATIC
	${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
	${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp ${CMAKE_BINARY_DIR}/overlay_font.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static volk)
file(READ ${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf FONT_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," FONT_BYTES "${FONT_HEX}")
file(WRITE ${CMAKE_BINARY_DIR}/overlay_font.cpp
	"// generated from imgui/misc/fonts/Roboto-Medium.ttf (Apache License 2.0)\n"
	"extern const unsigned char g_overlay_font[] = {${FONT_BYTES}};\n"
	"extern const unsigned int g_overlay_font_size = sizeof(g_overlay_font);\n")

# --- our code ---
# x64 uses SSE4.1 (pshufb, pblendvb). ARM64 gets -ffp-contract=off instead: clang would otherwise
# fuse a*b+c into one fmadd there (x64 can't without -mfma), giving results that differ from x64
# and from the PS3. Explicit std::fma (the guest's fmadd etc.) stays fused on both.
if(TARGET_ARM64)
	if(MSVC)
		set(ARCH_FLAGS /clang:-ffp-contract=off)   # clang-cl only takes it this way
	else()
		set(ARCH_FLAGS -ffp-contract=off)
	endif()
else()
	set(ARCH_FLAGS -msse4.1)
endif()
if(MSVC)
	set(OUR_FLAGS /EHsc /W3 ${ARCH_FLAGS} -Wno-unused-label -Wno-unused-variable /Z7)
	add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
	# keep a PDB in release builds so crash addresses can be symbolized
	add_link_options(/DEBUG /OPT:REF /OPT:ICF)
else()
	set(OUR_FLAGS ${ARCH_FLAGS} -Wno-unused-label -g)
endif()

file(GLOB RUNTIME_SOURCES CONFIGURE_DEPENDS runtime/src/*.cpp runtime/src/*/*.cpp)
add_library(ps3runtime OBJECT ${RUNTIME_SOURCES})
target_include_directories(ps3runtime PUBLIC runtime/include runtime/src)
target_include_directories(ps3runtime PRIVATE ${stb_SOURCE_DIR})
target_compile_options(ps3runtime PRIVATE ${OUR_FLAGS})
target_link_libraries(ps3runtime PUBLIC SDL3::SDL3-static volk imgui glslang::glslang glslang::glslang-default-resource-limits)

# recompiled PPU code, plus recompiled SPU programs (recomp/spu_recompile.py) in spu/
file(GLOB GENERATED_SOURCES CONFIGURE_DEPENDS ${GENERATED_DIR}/*.cpp ${GENERATED_DIR}/spu/*.cpp)
add_library(ppucode OBJECT ${GENERATED_SOURCES})
target_include_directories(ppucode PUBLIC runtime/include runtime/src ${GENERATED_DIR})
target_compile_options(ppucode PRIVATE ${OUR_FLAGS})

# HLE functions register themselves from static constructors, so the runtime is
# linked as object files rather than a static library (which would drop them).
add_executable(bomberman $<TARGET_OBJECTS:ps3runtime> $<TARGET_OBJECTS:ppucode>)
if(WIN32)
	# A windowed program, so starting it opens no console window; main() stays the entry point.
	# Run from a terminal it still writes there (attach_console in main.cpp).
	set_target_properties(bomberman PROPERTIES WIN32_EXECUTABLE ON)
	target_link_options(bomberman PRIVATE /ENTRY:mainCRTStartup)
endif()

# The executable's icon (Explorer, taskbar, title bar; SDL uses the first icon resource for
# its window class): the Bomberman head from the game's trophy icons (tools/media/make_icon.py).
file(GLOB TROPHY_TRP ${CMAKE_SOURCE_DIR}/NPUB30051/TROPDIR/*/TROPHY.TRP)
if(TROPHY_TRP)
	list(GET TROPHY_TRP 0 TROPHY_TRP)
	add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/bomberman.ico
		COMMAND python -I ${CMAKE_SOURCE_DIR}/tools/media/make_icon.py ${TROPHY_TRP} ${CMAKE_BINARY_DIR}/bomberman.ico
		DEPENDS ${CMAKE_SOURCE_DIR}/tools/media/make_icon.py ${TROPHY_TRP})
	file(WRITE ${CMAKE_BINARY_DIR}/bomberman.rc "1 ICON \"bomberman.ico\"\n")
	set_source_files_properties(${CMAKE_BINARY_DIR}/bomberman.rc PROPERTIES OBJECT_DEPENDS ${CMAKE_BINARY_DIR}/bomberman.ico)
	target_sources(bomberman PRIVATE ${CMAKE_BINARY_DIR}/bomberman.rc)
else()
	message(STATUS "No NPUB30051/TROPDIR/*/TROPHY.TRP: building without an icon")
endif()

target_link_libraries(bomberman PRIVATE SDL3::SDL3-static volk imgui glslang::glslang glslang::glslang-default-resource-limits)
