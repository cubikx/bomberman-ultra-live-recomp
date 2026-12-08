// Time spent in syscalls and HLE functions, per guest thread (debugging aid).
//
// WAIT_STATS=1 logs, every 30 s, each thread's calls that took the most time in all:
// count, total and average. Shows what the game's threads block on when a frame is slow.
#pragma once

#include <chrono>

#include "runtime/kernel.h"

namespace wait_stats {

extern bool g_enabled;

// TIMELINE=<s>: records events from <s> seconds after start for 0.25 s and writes them,
// with each thread's name and microsecond times, to timeline.txt.
extern bool g_timeline;
void event(const char* what, u64 value = 0);

void set_thread_name(const char* name);
void add(const char* what, u32 number, u64 ns);

// Times the scope it lives in under `what` (and `number`, for syscalls) when enabled.
struct Scope {
	const char* what;
	u32 number;
	std::chrono::steady_clock::time_point start;
	Scope(const char* w, u32 n = 0) : what(w), number(n) {
		if (g_enabled) start = std::chrono::steady_clock::now();
	}
	~Scope() {
		if (g_enabled)
			add(what, number,
			    u64(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start)
			            .count()));
	}
};

} // namespace wait_stats
