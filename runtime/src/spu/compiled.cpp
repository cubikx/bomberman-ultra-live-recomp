// Registry and runner for statically recompiled SPU programs.
#include "spu/compiled.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace spu {
namespace {

struct Entry {
	CompiledProgram p;
	int verified = 0;   // 0 = not checked yet, 1 = bytes match, -1 = mismatch
};

std::map<u32, Entry>& registry() {   // by guest address; filled by static constructors
	static std::map<u32, Entry> r;
	return r;
}
std::mutex g_lock;
const bool g_log_misses = env_flag("SPU_LOG_MISSES");   // jumps the recompiler did not find (one line each)

u64 fnv1a(const u8* p, u32 n) {
	u64 h = 0xcbf29ce484222325ull;
	for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
	return h;
}


// everything an SPU program can observe: registers, local store, channel/MFC state
void copy_state(SPU& d, const SPU& s) {
	std::memcpy(d.r, s.r, sizeof(d.r));
	std::memcpy(d.ls.get(), s.ls.get(), LS_SIZE);
	d.pc = s.pc;
	d.mfc_lsa = s.mfc_lsa, d.mfc_eah = s.mfc_eah, d.mfc_eal = s.mfc_eal, d.mfc_size = s.mfc_size;
	d.mfc_tag = s.mfc_tag, d.tag_mask = s.tag_mask, d.atomic_status = s.atomic_status;
	d.has_reservation = s.has_reservation, d.reservation_ea = s.reservation_ea;
	std::memcpy(d.reservation_data, s.reservation_data, sizeof(d.reservation_data));
	d.event_mask = s.event_mask, d.decrementer = s.decrementer;
}

// SPU_VERIFY: compare a compiled run against the interpreter from the same start
void verify(const SPU& before, const SPU& compiled, StopReason why, u32 code, u32 max_instructions,
            const std::vector<DmaRecord>& compiled_dma) {
	static u64 runs = 0, mismatches = 0, input_changed = 0;
	auto ref = std::make_unique<SPU>();
	copy_state(*ref, before);
	u32 ref_code = 0;
	std::vector<DmaRecord> ref_dma;
	t_dma_log = &ref_dma;
	StopReason ref_why = run(*ref, &ref_code, max_instructions);
	t_dma_log = nullptr;
	runs++;
	bool same = ref_why == why && ref_code == code && ref->pc == compiled.pc;
	int bad_reg = -1;
	for (int i = 0; i < 128 && bad_reg < 0; i++)
		if (std::memcmp(&ref->r[i], &compiled.r[i], sizeof(Reg))) bad_reg = i;
	u32 bad_ls = LS_SIZE;
	for (u32 a = 0; a < LS_SIZE && bad_ls == LS_SIZE; a += 16)
		if (std::memcmp(&ref->ls[a], &compiled.ls[a], 16)) bad_ls = a;
	if (same && bad_reg < 0 && bad_ls == LS_SIZE) {
		if (runs % 1000 == 0) LOG_INFO("spu verify: %llu runs, %llu mismatches", (unsigned long long)runs,
		                               (unsigned long long)mismatches);
		return;
	}
	// main memory a GET read changed between the two runs (another thread wrote it):
	// the runs had different inputs, so a difference says nothing about the compiled code
	bool same_input = compiled_dma.size() == ref_dma.size();
	for (size_t i = 0; same_input && i < ref_dma.size(); i++)
		same_input = compiled_dma[i].ea == ref_dma[i].ea && compiled_dma[i].size == ref_dma[i].size &&
		             compiled_dma[i].hash == ref_dma[i].hash;
	if (!same_input) {
		if (input_changed++ < 3) LOG_INFO("spu verify: a run's DMA input changed before it could be checked; skipped");
		return;
	}
	// Differences only in which NaN a float operation returned: the IEEE operations the SPU
	// float instructions are built on leave that open, and the compiler may reorder operands
	// (the real SPU has no NaNs at all, so neither result is more correct).
	auto is_nan = [](u32 v) { return (v & 0x7F800000u) == 0x7F800000u && (v & 0x007FFFFFu); };
	bool nan_only = ref_why == why && ref_code == code && ref->pc == compiled.pc;
	for (int i = 0; i < 128 && nan_only; i++)
		for (int k = 0; k < 4 && nan_only; k++)
			if (ref->r[i].w[k] != compiled.r[i].w[k])
				nan_only = is_nan(ref->r[i].w[k]) && is_nan(compiled.r[i].w[k]);
	for (u32 a = 0; a < LS_SIZE && nan_only; a += 4)
		if (ref->ls32(a) != compiled.ls32(a)) nan_only = is_nan(ref->ls32(a)) && is_nan(compiled.ls32(a));
	if (nan_only) {
		static u64 nan_runs = 0;
		if (nan_runs++ % 100 == 0)
			LOG_INFO("spu verify: %llu runs differed only in NaN sign/payload (not counted as mismatches)",
			         (unsigned long long)nan_runs);
		return;
	}
	if (mismatches++ < 10) {
		u32 n_bad = 0, last_bad = 0;
		for (u32 a = 0; a < LS_SIZE; a += 16)
			if (std::memcmp(&ref->ls[a], &compiled.ls[a], 16)) n_bad++, last_bad = a;
		LOG_ERROR("spu verify: mismatch (stop %d/%d, code %x/%x, pc %05x/%05x, first reg %d, LS 0x%05x..0x%05x, %u "
		          "quadwords, executed %llu in the interpreter)",
		          int(ref_why), int(why), ref_code, code, ref->pc, compiled.pc, bad_reg, bad_ls, last_bad, n_bad,
		          (unsigned long long)compiled.executed);
		if (bad_ls < LS_SIZE && mismatches <= 3) {
			// replay in the interpreter one instruction at a time; report what writes that quadword
			auto st = std::make_unique<SPU>();
			copy_state(*st, before);
			u8 last[16];
			std::memcpy(last, &st->ls[bad_ls], 16);
			u32 c = 0;
			for (u32 n = 0; n < max_instructions; n++) {
				u32 pc = st->pc;
				u32 w = st->ls32(pc);
				Reg regs_before[128];
				std::memcpy(regs_before, st->r, sizeof regs_before);
				if (step(*st, &c)) break;
				if (std::memcmp(last, &st->ls[bad_ls], 16)) {
					std::memcpy(last, &st->ls[bad_ls], 16);
					LOG_ERROR("spu verify:   pc 0x%05x (word %08x) wrote %08x %08x %08x %08x; source register r%u was "
					          "%08x %08x %08x %08x", pc, w, st->ls32(bad_ls), st->ls32(bad_ls + 4), st->ls32(bad_ls + 8),
					          st->ls32(bad_ls + 12), w & 0x7F, regs_before[w & 0x7F].w[0], regs_before[w & 0x7F].w[1],
					          regs_before[w & 0x7F].w[2], regs_before[w & 0x7F].w[3]);
				}
			}
		}
		if (bad_ls < LS_SIZE)
			LOG_ERROR("spu verify:   at 0x%05x compiled %08x %08x %08x %08x, interpreter %08x %08x %08x %08x", bad_ls,
			          compiled.ls32(bad_ls), compiled.ls32(bad_ls + 4), compiled.ls32(bad_ls + 8), compiled.ls32(bad_ls + 12),
			          ref->ls32(bad_ls), ref->ls32(bad_ls + 4), ref->ls32(bad_ls + 8), ref->ls32(bad_ls + 12));
	}
}

} // namespace

CompiledRegistrar::CompiledRegistrar(const CompiledProgram& p) { registry()[p.ea] = {p}; }

const CompiledProgram* find_compiled(u32 ea, u32 size, u32 ls_base) {
	static const bool off = env_flag("SPU_INTERPRET");
	if (off) return nullptr;
	std::lock_guard lock(g_lock);   // also guards run_program's log
	auto it = registry().find(ea);
	if (it == registry().end()) return nullptr;
	Entry& e = it->second;
	if (e.p.size != size || e.p.ls_base != ls_base) return nullptr;
	if (!e.verified) {
		e.verified = fnv1a(vm_ptr(ea), size) == e.p.hash ? 1 : -1;
		if (e.verified > 0) LOG_INFO("spu: using recompiled %s (0x%08x, %u bytes)", e.p.name, ea, size);
		else LOG_WARN("spu: %s at 0x%08x does not match its recompiled copy; interpreting", e.p.name, ea);
	}
	return e.verified > 0 ? &e.p : nullptr;
}

StopReason run_program(SPU& s, u32 ea, u32 size, u32 ls_base, u32* code, u64 max_instructions) {
	const CompiledProgram* p = find_compiled(ea, size, ls_base);
	if (!p) return run(s, code, max_instructions);
	// programs with host channels have side effects a second run would repeat
	static const bool check_jobs = env_flag("SPU_VERIFY");
	bool check = check_jobs && !s.host;
	std::unique_ptr<SPU> before;
	std::vector<DmaRecord> dma;
	std::vector<DmaRecord>* outer_log = t_dma_log;
	if (check) {
		before = std::make_unique<SPU>();
		copy_state(*before, s);
		t_dma_log = &dma;
	}
	u32 lo = p->ls_base, hi = p->ls_base + p->size;
	StopReason why;
	for (;;) {
		if (u32 status = p->fn(s, code)) {
			why = StopReason(status - 1);
			break;
		}
		// left the compiled code (the return trap, kernel stubs, or an address the recompiler
		// did not find as an entry point): interpret until it reaches an entry point again
		u32 pc = s.pc;
		if (pc >= lo && pc < hi && g_log_misses) {
			std::lock_guard lock(g_lock);
			static std::map<u32, bool> logged;
			if (!logged[pc]) {
				logged[pc] = true;
				LOG_INFO("spu: %s jumped to 0x%05x, which is not a compiled entry point; interpreting from there",
				         p->name, pc);
			}
		}
		why = run_until_in(s, code, max_instructions, lo, hi, p->entries);
		if (why != StopReason::entered) break;
	}
	if (check) {
		t_dma_log = outer_log;
		if (outer_log) outer_log->insert(outer_log->end(), dma.begin(), dma.end());
		verify(*before, s, why, code ? *code : 0, u32(max_instructions), dma);
	}
	return why;
}

} // namespace spu
