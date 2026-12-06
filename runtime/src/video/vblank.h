// Display-synced frame pacing (settings.ini frame_pacing = auto).
//
// The game's flips are paced to 59.94 Hz by a timer (rsx.cpp flip()), and the window shows each
// new frame at the display's next refresh (mailbox). Two free-running clocks drift a whole frame
// apart every ~17 s at 60 Hz, and while a frame lands near a refresh edge, jitter makes frames
// double or drop for a while. This tracks the display's refreshes instead (Windows: DXGI
// WaitForVBlank on the window's monitor, on its own thread), so a flip can wait for the next
// refresh (or the next 2 at 120 Hz, and so on) and every frame is shown for the same time.
#pragma once

#include <cstdint>

struct SDL_Window;

namespace vblank {

// Start tracking the display `window` is on. No-op where unsupported.
void start(SDL_Window* window);

// Pace one flip. `next` is the caller's refresh count for its next frame (start at 0). Waits
// until that refresh and returns true; false when the display can't be followed (not tracked
// yet, a rate that isn't a multiple of 60 Hz, or no refresh for a while): pace by the timer.
bool pace(uint64_t& next);

} // namespace vblank
