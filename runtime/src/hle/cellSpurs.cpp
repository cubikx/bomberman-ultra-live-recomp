// cellSpurs: SPU job chains, run on the SPU interpreter by a small job manager.
//
// The real SPURS kernel and job manager are SPU programs in the system
// firmware; here the job manager is host code. A job chain runs synchronously
// when the game starts it, which preserves the ordering the game relies on; the
// jobs between two SYNC commands run in parallel on a pool of host threads.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "debug/profiler.h"
#include "debug/wait_stats.h"
#include "runtime/kernel.h"
#include "spu/compiled.h"
#include "spu/spu.h"

namespace {

std::mutex g_lock;
std::map<u32, u32> g_attr_entry;    // job chain attribute -> command list
std::map<u32, u32> g_chain_entry;   // job chain object -> command list
u32 g_last_entry = 0;

// Local store layout for a job
constexpr u32 LS_RETURN_TRAP = 0x00000;   // `stop RETURN_CODE`; jobs return here through $0
constexpr u32 LS_CONTEXT = 0x00100;
constexpr u32 LS_DESCRIPTOR = 0x00200;
constexpr u32 LS_BINARY = 0x01000;
constexpr u32 LS_STACK_TOP = 0x3FFD0;
constexpr u32 RETURN_CODE = 0x3FFF;

u32 align(u32 v, u32 a) { return (v + a - 1) & ~(a - 1); }

// CellSpursJob header (big-endian, at the start of every job descriptor)
struct JobHeader {
	u32 ea_binary, size_binary, size_dma_list, ea_high_input, use_inout, size_in, size_out, size_stack, size_heap,
	    size_scratch;
	static JobHeader read(u32 d) {
		JobHeader h;
		h.ea_binary = u32(ld64(d));
		h.size_binary = u32(ld16(d + 8)) * 16;
		h.size_dma_list = ld16(d + 10);
		h.ea_high_input = ld32(d + 12);
		h.use_inout = ld32(d + 16);
		h.size_in = ld32(d + 20);
		h.size_out = ld32(d + 24);
		h.size_stack = u32(ld16(d + 28)) * 16;
		h.size_heap = u32(ld16(d + 30)) * 16;
		h.size_scratch = u32(ld16(d + 40)) * 16;
		return h;
	}
};

// SPURS_LOG=1: trace the first job chain runs and jobs (headers, descriptors, DMA, timing)
const bool g_spurs_log = [] {
	const char* e = std::getenv("SPURS_LOG");
	return e && *e == '1';
}();

thread_local std::unique_ptr<spu::SPU> t_spu;
std::atomic<u64> g_jobs_run{0};

// A job is SPURS bookkeeping if its only argument is the job chain object it was
// queued on: the completion job takes no DMA input and points at a registered chain.
bool is_spurs_internal_job(const JobHeader& h, u32 desc) {
	if (h.size_dma_list != 0 || h.size_in || h.size_out || h.size_binary > 0x1000) return false;
	u32 user = ld32(desc + 52);   // low word of the first user-data doubleword
	std::lock_guard lock(g_lock);
	return g_chain_entry.count(user) != 0;
}

bool run_job(u32 desc) {
	if (!t_spu) t_spu = std::make_unique<spu::SPU>();
	spu::SPU& s = *t_spu;
	JobHeader h = JobHeader::read(desc);
	static std::atomic<int> traced{0};
	bool trace = g_spurs_log && traced++ < 4;
	if (trace) {
		LOG_INFO("spurs: job 0x%08x header: binary 0x%08x/%u, dma list %u bytes, in %u out %u stack %u scratch %u inout %u",
		         desc, h.ea_binary, h.size_binary, h.size_dma_list, h.size_in, h.size_out, h.size_stack,
		         h.size_scratch, h.use_inout);
		std::string words;
		char buf[24];
		for (u32 i = 0; i < 64; i++) {
			std::snprintf(buf, sizeof buf, "%s%08x", i % 8 ? " " : "\n    ", ld32(desc + i * 4));
			words += buf;
		}
		LOG_INFO("spurs:   descriptor 0x%08x:%s", desc, words.c_str());
	}
	if (!h.ea_binary || h.size_binary > 0x30000) {
		LOG_ERROR("spurs: job 0x%08x has a bad binary (0x%08x, %u bytes)", desc, h.ea_binary, h.size_binary);
		return false;
	}

	// The job chain's completion job only updates SPURS' own job chain object
	// (which the real runtime maintains and this one does not). Chains run
	// synchronously here, so completion is already implied; skip it.
	if (is_spurs_internal_job(h, desc)) {
		static std::atomic<bool> noted{false};
		if (!noted.exchange(true)) {
			if (g_spurs_log) LOG_INFO("spurs: skipping SPURS-internal job binary 0x%08x (%u bytes)", h.ea_binary, h.size_binary);
		}
		return true;
	}

	std::memset(s.ls.get(), 0, spu::LS_SIZE);
	std::memset(s.r, 0, sizeof(s.r));
	s.executed = 0;
	s.dma_fault = false;
	s.set_ls32(LS_RETURN_TRAP, spu::stop_instruction(RETURN_CODE));
	std::memcpy(&s.ls[LS_DESCRIPTOR], vm_ptr(desc), 0x200);
	std::memcpy(&s.ls[LS_BINARY], vm_ptr(h.ea_binary), h.size_binary);

	// buffers after the binary
	u32 io_buffer = align(LS_BINARY + h.size_binary, 128);
	u32 n_elems = h.size_dma_list / 8;
	u32 io = io_buffer;
	struct Elem { u32 ea, size, ls; };
	std::vector<Elem> elems;
	for (u32 i = 0; i < n_elems; i++) {
		u32 hi = ld32(desc + 48 + i * 8), lo = ld32(desc + 48 + i * 8 + 4);
		u32 size = hi & 0x3FFFF;   // element: size in the high word, address in the low word
		if (trace) LOG_INFO("spurs:   dma element %u: 0x%08x 0x%08x", i, hi, lo);
		elems.push_back({lo, size, io});
		if (spu::t_dma_log && size) spu::t_dma_log->push_back({lo, size, false});
		if (size) std::memcpy(&s.ls[io & spu::LS_MASK], vm_ptr(lo), std::min(size, spu::LS_SIZE - io));
		io = align(io + size, 16);
	}
	u32 o_buffer = align(std::max(io, io_buffer + h.size_in), 128);
	u32 s_buffer = align(o_buffer + h.size_out, 128);
	if (s_buffer + h.size_scratch + std::max(h.size_stack, 0x4000u) > spu::LS_SIZE) {
		LOG_ERROR("spurs: job 0x%08x does not fit in local store", desc);
		return false;
	}

	static std::atomic<int> logged{0};
	if (g_spurs_log && n_elems && elems[0].size && logged++ < 2) {
		u32 total = 0;
		for (auto& e : elems) total += e.size;
		LOG_INFO("spurs: job 0x%08x: %u DMA elements, %u bytes (descriptor says in %u, out %u, scratch %u)", desc,
		         n_elems, total, h.size_in, h.size_out, h.size_scratch);
	}

	// CellSpursJobContext2
	u32 c = LS_CONTEXT;
	s.set_ls32(c + 0, io_buffer);    // ioBuffer
	s.set_ls32(c + 20, n_elems);     // numIoBuffer
	s.set_ls32(c + 24, 0);           // numCacheBuffer
	s.set_ls32(c + 28, o_buffer);    // oBuffer
	s.set_ls32(c + 32, s_buffer);    // sBuffer
	s.set_ls32(c + 40, 0);           // eaJobDescriptor (high)
	s.set_ls32(c + 44, desc);        // eaJobDescriptor (low)
	s.set_ls32(c + 48, 0);           // dmaTag

	s.r[0] = spu::Reg{{LS_RETURN_TRAP, 0, 0, 0}};
	s.r[1] = spu::Reg{{LS_STACK_TOP, 0, 0, 0}};
	s.r[3] = spu::Reg{{LS_CONTEXT, 0, 0, 0}};
	s.r[4] = spu::Reg{{LS_DESCRIPTOR, 0, 0, 0}};
	s.pc = LS_BINARY + 0x10;

	u32 code = 0;
	auto t0 = std::chrono::steady_clock::now();
	spu::StopReason why;
	{
		wait_stats::Scope timed("spurs job");
		why = spu::run_program(s, h.ea_binary, h.size_binary, LS_BINARY, &code, 5'000'000);
	}
	double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	static std::atomic<int> timed{0};
	if (g_spurs_log && timed++ < 6)
		LOG_INFO("spurs: job 0x%08x ran %llu instructions in %.2f ms", desc, (unsigned long long)s.executed, ms);
	if (why == spu::StopReason::error && s.executed >= 5'000'000) {
		std::map<u32, int> hot;
		for (u32 p : s.pc_samples) hot[p - LS_BINARY]++;
		std::string list;
		char buf[32];
		for (auto [p, n] : hot) {
			std::snprintf(buf, sizeof buf, " %05x(x%d)", p, n);
			list += buf;
		}
		LOG_ERROR("spurs: job 0x%08x is stuck; sampled pcs (binary-relative):%s; last channel op ch%u %s", desc,
		          list.c_str(), s.last_channel_op >> 1, (s.last_channel_op & 1) ? "write" : "read");
	}
	if (why != spu::StopReason::stop || code != RETURN_CODE) {
		LOG_ERROR("spurs: job 0x%08x (binary 0x%08x) ended with %s, code 0x%x at pc 0x%05x", desc, h.ea_binary,
		          why == spu::StopReason::stop ? "stop" : why == spu::StopReason::halt ? "halt" : "error", code, s.pc);
		return false;
	}
	if (h.use_inout)
		for (auto& e : elems)
			if (e.size) {
				std::memcpy(vm_ptr(e.ea), &s.ls[e.ls & spu::LS_MASK], e.size);
				if (spu::t_dma_log) spu::t_dma_log->push_back({e.ea, e.size, true});
			}
	g_jobs_run++;
	return true;
}

// Jobs between two SYNC commands may run on any SPU in any order, at the same time
// (that is the SPURS contract, and the game queues up to ~64 of them that way), so
// such a batch runs on a pool of host threads: the calling thread plus helpers.
// SPURS_THREADS=<n> sets the total (1 runs every job on the calling thread).
class JobPool {
public:
	static JobPool& get() {
		static JobPool& pool = *new JobPool;   // never destroyed: its threads run until the process exits
		return pool;
	}
	u32 threads() const { return u32(workers_.size()) + 1; }

	// Runs every job in `jobs` and returns when all are done.
	void run(const std::vector<u32>& jobs) {
		{
			std::lock_guard lock(m_);
			jobs_ = jobs.data();
			count_ = u32(jobs.size());
			next_.store(0);
			remaining_.store(count_);
			generation_++;
		}
		work_cv_.notify_all();
		drain(jobs_, count_);
		while (remaining_.load(std::memory_order_acquire)) _mm_pause();   // the last jobs are already running
		std::unique_lock lock(m_);
		done_cv_.wait(lock, [&] { return busy_ == 0; });   // no helper still holds this batch
		jobs_ = nullptr;
		count_ = 0;
	}

private:
	JobPool() {
		u32 n = std::min(6u, std::max(1u, std::thread::hardware_concurrency() / 2));
		if (const char* e = std::getenv("SPURS_THREADS")) n = std::max(1, std::atoi(e));
		if (env_flag("SPU_VERIFY")) n = 1;   // the checker is single-threaded
		for (u32 i = 1; i < n; i++) workers_.emplace_back([this, i] { worker(i); });
		if (n > 1) LOG_INFO("spurs: job chains run on %u threads", n);
	}

	void drain(const u32* jobs, u32 count) {
		for (u32 i; (i = next_.fetch_add(1)) < count;) {
			run_job(jobs[i]);
			remaining_.fetch_sub(1, std::memory_order_release);
		}
	}

	void worker(u32 index) {
		static const char* names[] = {"SPU job 0", "SPU job 1", "SPU job 2", "SPU job 3", "SPU job 4",
		                              "SPU job 5", "SPU job 6", "SPU job 7"};
		profiler::register_current_thread(names[index & 7]);   // also names it for wait_stats
		u64 seen = 0;
		for (;;) {
			const u32* jobs;
			u32 count;
			{
				std::unique_lock lock(m_);
				work_cv_.wait(lock, [&] { return generation_ != seen; });
				seen = generation_;
				if (!jobs_) continue;   // that batch already finished
				jobs = jobs_;
				count = count_;
				busy_++;
			}
			drain(jobs, count);
			{
				std::lock_guard lock(m_);
				if (--busy_ == 0) done_cv_.notify_all();
			}
		}
	}

	std::vector<std::thread> workers_;
	std::mutex m_;
	std::condition_variable work_cv_, done_cv_;
	u64 generation_ = 0;
	const u32* jobs_ = nullptr;
	u32 count_ = 0;
	u32 busy_ = 0;   // helpers working on the current batch
	std::atomic<u32> next_{0}, remaining_{0};
};

// True if no job in the batch writes back (use_inout) memory another job of the batch
// also transfers. Such a batch would depend on the order jobs run in, so it runs in order.
bool independent(const std::vector<u32>& jobs) {
	struct Range { u32 lo, hi, job; bool writes; };
	static thread_local std::vector<Range> ranges;
	ranges.clear();
	for (u32 j = 0; j < jobs.size(); j++) {
		u32 d = jobs[j];
		bool writes = ld32(d + 16) != 0;   // use_inout
		u32 n = ld16(d + 10) / 8;
		for (u32 i = 0; i < n; i++) {
			u32 size = ld32(d + 48 + i * 8) & 0x3FFFF, ea = ld32(d + 48 + i * 8 + 4);
			if (size) ranges.push_back({ea, ea + size, j, writes});
		}
	}
	std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.lo < b.lo; });
	for (size_t i = 0; i < ranges.size(); i++)
		for (size_t k = i + 1; k < ranges.size() && ranges[k].lo < ranges[i].hi; k++)
			if (ranges[k].job != ranges[i].job && (ranges[k].writes || ranges[i].writes)) return false;
	return true;
}

// SPURS_CHECK=1: run each batch in order, recording the memory every job reads and
// writes, and report jobs that write memory another job of the same batch reads or
// writes (the result would then depend on the order the pool happens to run them in).
const bool g_spurs_check = env_flag("SPURS_CHECK");

void check_batch(const std::vector<u32>& batch) {
	static std::vector<std::vector<spu::DmaRecord>> logs;
	static u64 batches = 0, conflicts = 0, jobs = 0;
	logs.resize(batch.size());
	for (u32 j = 0; j < batch.size(); j++) {
		logs[j].clear();
		spu::t_dma_log = &logs[j];
		run_job(batch[j]);
		spu::t_dma_log = nullptr;
	}
	struct Range { u32 lo, hi, job; bool put; };
	std::vector<Range> ranges;
	for (u32 j = 0; j < batch.size(); j++)
		for (auto& r : logs[j])
			if (r.size) ranges.push_back({r.ea, r.ea + r.size, j, r.put});
	std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.lo < b.lo; });
	bool bad = false;
	for (size_t i = 0; i < ranges.size(); i++)
		for (size_t k = i + 1; k < ranges.size() && ranges[k].lo < ranges[i].hi; k++) {
			const Range &a = ranges[i], &b = ranges[k];
			if (a.job == b.job || !(a.put || b.put)) continue;
			bad = true;
			if (conflicts < 20)
				LOG_ERROR("spurs check: job %u (0x%08x) %s 0x%08x+0x%x, job %u (0x%08x) %s 0x%08x+0x%x", a.job,
				          batch[a.job], a.put ? "writes" : "reads", a.lo, a.hi - a.lo, b.job, batch[b.job],
				          b.put ? "writes" : "reads", b.lo, b.hi - b.lo);
		}
	conflicts += bad;
	jobs += batch.size();
	if (++batches % 2000 == 0)
		LOG_INFO("spurs check: %llu batches (%llu jobs), %llu with dependent jobs", (unsigned long long)batches,
		         (unsigned long long)jobs, (unsigned long long)conflicts);
}

void run_batch(std::vector<u32>& batch) {
	if (batch.empty()) return;
	static std::atomic<bool> noted{false};
	if (g_spurs_check) {
		check_batch(batch);
	} else if (batch.size() == 1 || JobPool::get().threads() == 1) {
		for (u32 d : batch) run_job(d);
	} else if (independent(batch)) {
		JobPool::get().run(batch);
	} else {
		if (!noted.exchange(true)) LOG_INFO("spurs: a job batch shares written buffers; running it in order");
		for (u32 d : batch) run_job(d);
	}
	batch.clear();
}

// Execute a job chain command list until END.
void run_chain(u32 entry, bool verbose) {
	u32 pc = entry;
	u32 call_stack[8];
	u32 depth = 0;
	static thread_local std::vector<u32> batch;
	batch.clear();
	struct Flush {   // a batch never outlives the chain run
		std::vector<u32>& b;
		~Flush() { run_batch(b); }
	} flush{batch};
	for (u32 steps = 0; steps < 100000; steps++) {
		u64 cmd = ld64(pc);
		if (verbose) LOG_INFO("spurs:   [0x%08x] command 0x%016llx", pc, (unsigned long long)cmd);
		pc += 8;
		u32 op = u32(cmd & 7);
		if (op == 0 && cmd >= 16) {
			if (verbose) {
				bool ok = run_job(u32(cmd));
				LOG_INFO("spurs:   job 0x%08x %s", u32(cmd), ok ? "completed" : "FAILED");
			} else {
				batch.push_back(u32(cmd));
			}
			continue;
		}
		if (op != 0) run_batch(batch);   // every other command orders the jobs before it
		switch (op) {
		case 0: break;                                   // NOP
		case 1: pc = u32(cmd & ~7ull); break;            // RESET_PC
		case 2: break;                                   // SYNC / LWSYNC (+label): jobs run in order already
		case 3: pc = u32(cmd & ~7ull); break;            // NEXT
		case 4:                                          // CALL
			if (depth < 8) call_stack[depth++] = pc;
			pc = u32(cmd & ~7ull);
			break;
		case 5: break;                                   // FLUSH
		case 6: {                                        // JOBLIST: address and count of descriptors
			u32 list = u32(cmd >> 32) ? u32(cmd & ~7ull) : u32(cmd & ~7ull);
			LOG_WARN("spurs: JOBLIST command (0x%016llx) not supported yet", (unsigned long long)cmd);
			(void)list;
			break;
		}
		case 7: {
			u32 sub = u32(cmd >> 3) & 0xF;
			if (sub == 15) return;                       // END
			if (sub == 14) {                             // RET
				if (!depth) return;
				pc = call_stack[--depth];
				break;
			}
			if (sub == 0) return;                        // ABORT
			break;                                       // GUARD / SET_LABEL: ordering only
		}
		}
	}
	LOG_ERROR("spurs: job chain at 0x%08x did not reach END", entry);
}

} // namespace

// _cellSpursJobChainAttributeInitialize(jmRevision, sdkRevision, attr*, jobChainEntry*, ...)
HLE_FUNC(cellSpurs, _cellSpursJobChainAttributeInitialize) {
	std::lock_guard lock(g_lock);
	g_attr_entry[arg32(ctx, 2)] = arg32(ctx, 3);
	g_last_entry = arg32(ctx, 3);
	ret(ctx, CELL_OK);
}

// cellSpursCreateJobChainWithAttribute(spurs*, jobChain*, attr*)
HLE_FUNC(cellSpurs, cellSpursCreateJobChainWithAttribute) {
	std::lock_guard lock(g_lock);
	auto it = g_attr_entry.find(arg32(ctx, 2));
	g_chain_entry[arg32(ctx, 1)] = it != g_attr_entry.end() ? it->second : g_last_entry;
	ret(ctx, CELL_OK);
}

HLE_FUNC(cellSpurs, cellSpursRunJobChain) {
	u32 entry;
	{
		std::lock_guard lock(g_lock);
		auto it = g_chain_entry.find(arg32(ctx, 0));
		entry = it != g_chain_entry.end() ? it->second : g_last_entry;
	}
	static u64 runs = 0;
	++runs;
	if (g_spurs_log && (runs == 1 || runs % 3000 == 0))
		LOG_INFO("spurs: job chain run #%llu (%llu jobs executed so far)", (unsigned long long)runs,
		         (unsigned long long)g_jobs_run);
	static const u64 trace_from = [] {
		const char* e = std::getenv("SPURS_TRACE_RUN");
		return e ? std::strtoull(e, nullptr, 0) : 0ull;
	}();
	bool verbose = g_spurs_log && (runs <= 2 || (trace_from && runs >= trace_from && runs < trace_from + 8));
	if (entry) run_chain(entry, verbose);
	ret(ctx, CELL_OK);
}

HLE_FUNC(cellSpurs, cellSpursJoinJobChain) { ret(ctx, CELL_OK); }
