// Display refresh tracking for frame pacing; see vblank.h.
#include "video/vblank.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "config/config.h"
#include "runtime/kernel.h"

#ifdef _WIN32
#include <SDL3/SDL.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dxgi.h>
#pragma comment(lib, "dxgi.lib")
#endif

namespace vblank {
namespace {

using namespace std::chrono;

std::atomic<uint64_t> g_tick{0};   // display refreshes seen so far
std::atomic<uint32_t> g_frames{0};  // refreshes per game frame (1 at 60 Hz, 2 at 120 Hz...); 0 = don't follow
std::mutex g_lock;
std::condition_variable g_cv;

#ifdef _WIN32
// The DXGI output showing `monitor`, on whichever adapter drives it (null if none).
IDXGIOutput* find_output(HMONITOR monitor) {
	IDXGIFactory1* factory = nullptr;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) return nullptr;
	IDXGIOutput* found = nullptr;
	IDXGIAdapter1* adapter = nullptr;
	for (UINT a = 0; !found && factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; a++) {
		IDXGIOutput* out = nullptr;
		for (UINT o = 0; !found && adapter->EnumOutputs(o, &out) != DXGI_ERROR_NOT_FOUND; o++) {
			DXGI_OUTPUT_DESC desc;
			if (SUCCEEDED(out->GetDesc(&desc)) && desc.Monitor == monitor) found = out;
			else out->Release();
		}
		adapter->Release();
	}
	factory->Release();
	return found;
}

void set_frames(uint32_t n, double hz) {
	static bool decided = false;   // the first decision is logged even when it keeps the timer
	uint32_t old = g_frames.exchange(n);
	if (old == n && decided) return;
	decided = true;
	if (n) LOG_INFO("video: frame pacing follows the display (%.2f Hz, each frame shown %u time%s)", hz, n, n > 1 ? "s" : "");
	else if (hz > 0) LOG_INFO("video: frame pacing by timer (display at %.2f Hz, not a multiple of 60)", hz);
	else LOG_INFO("video: frame pacing by timer (display refresh not available)");
}

void track(HWND hwnd) {
	constexpr uint32_t WINDOW = 60;   // refreshes the rate is averaged over
	IDXGIOutput* out = nullptr;
	HMONITOR monitor = nullptr;
	steady_clock::time_point times[WINDOW + 1];   // the last refreshes, a ring
	uint32_t seen = 0;        // refreshes in `times` since the last reset
	double period_ns = 0;     // average interval over the window, once it is full
	uint32_t irregular = 0;   // intervals far from period_ns since the last check
	uint32_t candidate = ~0u; // what the last check suggested; a change needs two checks in a row
	auto last = steady_clock::now();
	auto reset = [&] {
		seen = irregular = 0;
		period_ns = 0;
	};
	for (;;) {
		if (!out || (seen % 120 == 0 && MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) != monitor)) {
			if (out) out->Release();
			monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
			out = find_output(monitor);
			reset();
			if (!out) {
				set_frames(0, 0);
				std::this_thread::sleep_for(seconds(1));
				continue;
			}
		}
		if (FAILED(out->WaitForVBlank())) {   // display off or gone: look again later
			out->Release();
			out = nullptr;
			set_frames(0, 0);
			std::this_thread::sleep_for(milliseconds(100));
			continue;
		}
		auto now = steady_clock::now();
		double ns = double(duration_cast<nanoseconds>(now - last).count());
		// Returned early (at once while the display sleeps, or a second return soon after a
		// refresh): not a refresh, and the next interval is still measured from the last one.
		if (ns < 2e6 || (period_ns && ns < period_ns * 0.6)) {
			std::this_thread::sleep_for(milliseconds(1));
			continue;
		}
		last = now;
		{
			std::lock_guard lock(g_lock);
			g_tick.fetch_add(1);
		}
		g_cv.notify_all();
		if (ns > 1e8) {   // a stall (or the first wait): measure afresh
			reset();
			times[0] = now;
			seen = 1;
			continue;
		}
		if (period_ns && std::fabs(ns - period_ns) > period_ns * 0.25) irregular++;
		times[seen % (WINDOW + 1)] = now;
		seen++;
		if (seen <= WINDOW) continue;
		period_ns = double(duration_cast<nanoseconds>(now - times[seen % (WINDOW + 1)]).count()) / WINDOW;
		// about twice a second: is the rate a steady multiple of 60 Hz (within 1.5%)?
		if (seen % 30 == 0) {
			double hz = 1e9 / period_ns;
			uint32_t n = uint32_t(std::lround(hz / 60));
			bool steady = irregular <= 3;   // variable refresh or missed waits make it irregular
			uint32_t want = steady && n >= 1 && n <= 4 && std::fabs(hz - 60.0 * n) <= 0.9 * n ? n : 0;
			if (want == candidate) set_frames(want, hz);
			candidate = want;
			irregular = 0;
		}
	}
}
#endif

} // namespace

void start(SDL_Window* window) {
#ifdef _WIN32
	if (config::get().frame_pacing != config::FramePacing::Auto) {
		LOG_INFO("video: frame pacing by timer (frame_pacing = timer)");
		return;
	}
	auto hwnd = static_cast<HWND>(
		SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
	if (!hwnd) return;
	std::thread(track, hwnd).detach();
#else
	(void)window;
#endif
}

bool pace(uint64_t& next) {
	uint32_t n = g_frames.load();
	if (!n) {
		next = 0;
		return false;
	}
	uint64_t now = g_tick.load();
	uint64_t target = next ? next + n : now + 1;
	if (target <= now) {   // this frame is late: show it at the next refresh and carry on from there
		next = now;
		return true;
	}
	std::unique_lock lock(g_lock);
	if (!g_cv.wait_for(lock, milliseconds(100), [&] { return g_tick.load() >= target; })) {
		next = 0;   // no refreshes coming (display asleep?): the timer takes over
		return false;
	}
	next = target;
	return true;
}

} // namespace vblank
