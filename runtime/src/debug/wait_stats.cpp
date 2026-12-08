#include "debug/wait_stats.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace wait_stats {

bool g_enabled = env_flag("WAIT_STATS");

namespace {

struct Entry {
	u64 count = 0, ns = 0;
};

std::mutex g_lock;
std::map<std::tuple<std::string, std::string, u32>, Entry> g_entries;   // thread, what, number
thread_local std::string t_name = "?";

void report() {
	std::vector<std::pair<std::tuple<std::string, std::string, u32>, Entry>> v;
	{
		std::lock_guard lock(g_lock);
		v.assign(g_entries.begin(), g_entries.end());
		g_entries.clear();
	}
	std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
		if (std::get<0>(a.first) != std::get<0>(b.first)) return std::get<0>(a.first) < std::get<0>(b.first);
		return a.second.ns > b.second.ns;
	});
	std::string thread;
	int shown = 0;
	for (const auto& [key, e] : v) {
		const auto& [th, what, number] = key;
		if (th != thread) {
			thread = th;
			shown = 0;
		}
		if (shown++ >= 6 || e.ns < 100'000'000) continue;   // the top few, over 0.1 s in all
		char name[64];
		if (number) std::snprintf(name, sizeof name, "%s %u", what.c_str(), number);
		else std::snprintf(name, sizeof name, "%s", what.c_str());
		LOG_INFO("wait_stats: %-22s %-36s %8llu calls %8.2f s (%.3f ms each)", th.c_str(), name,
		         (unsigned long long)e.count, e.ns / 1e9, e.ns / 1e6 / double(e.count));
	}
}

struct Reporter {
	Reporter() {
		if (!g_enabled) return;
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::seconds(30));
				LOG_INFO("wait_stats: last 30 s");
				report();
			}
		}).detach();
	}
} g_reporter;

} // namespace

bool g_timeline = env_u64("TIMELINE") != 0;

namespace {
struct Event {
	u64 us;
	const std::string* thread;
	const char* what;
	u64 value;
};
const auto g_t0 = std::chrono::steady_clock::now();
const u64 g_from_us = env_u64("TIMELINE") * 1'000'000;
std::vector<Event> g_events;
bool g_written = false;
thread_local std::string* t_name_copy = nullptr;
} // namespace

void event(const char* what, u64 value) {
	if (!g_timeline) return;
	u64 us = u64(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - g_t0).count());
	if (us < g_from_us) return;
	if (!t_name_copy) t_name_copy = new std::string(t_name);   // lives for the run
	std::lock_guard lock(g_lock);
	if (g_written) return;
	if (us < g_from_us + 250'000) {
		g_events.push_back({us, t_name_copy, what, value});
		return;
	}
	g_written = true;
	FILE* f = std::fopen("timeline.txt", "w");
	if (!f) return;
	for (const Event& e : g_events)
		std::fprintf(f, "%10.3f ms  %-22s %s %llx\n", (e.us - g_from_us) / 1000.0, e.thread->c_str(), e.what,
		             (unsigned long long)e.value);
	std::fclose(f);
	LOG_INFO("wait_stats: wrote timeline.txt (%zu events)", g_events.size());
}

void set_thread_name(const char* name) { t_name = name; }

void add(const char* what, u32 number, u64 ns) {
	std::lock_guard lock(g_lock);
	Entry& e = g_entries[{t_name, what, number}];
	e.count++;
	e.ns += ns;
}

} // namespace wait_stats
