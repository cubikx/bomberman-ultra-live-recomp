// Cell SPU: interpreter, local store and MFC (DMA) for running SPU code from the game.
#pragma once

#if defined(_M_ARM64) || defined(__aarch64__)
#include "host_sse.h"   // SSE intrinsics as NEON (sse2neon) on ARM64
#else
#include <smmintrin.h>
#endif

#include <memory>
#include <mutex>
#include <vector>

#include "runtime/kernel.h"

namespace spu {

struct SPU;

// Channels owned by whoever runs the program (mailboxes, signal notification).
// Reads may block the calling host thread.
struct ChannelHost {
	virtual ~ChannelHost() = default;
	virtual u32 read(SPU& s, u32 ch) = 0;
	virtual void write(SPU& s, u32 ch, u32 v) = 0;
	virtual u32 count(SPU& s, u32 ch) = 0;
};

constexpr u32 LS_SIZE = 0x40000;
constexpr u32 LS_MASK = LS_SIZE - 1;

// 128-bit register; w[0] is the preferred slot (the first word in memory order).
struct alignas(16) Reg {
	u32 w[4];
	u8 byte(u32 i) const { return u8(w[i >> 2] >> (24 - 8 * (i & 3))); }
	void set_byte(u32 i, u8 v) {
		u32 s = 24 - 8 * (i & 3);
		w[i >> 2] = (w[i >> 2] & ~(0xFFu << s)) | (u32(v) << s);
	}
	u16 half(u32 i) const { return u16(w[i >> 1] >> (16 - 16 * (i & 1))); }
	void set_half(u32 i, u16 v) {
		u32 s = 16 - 16 * (i & 1);
		w[i >> 1] = (w[i >> 1] & ~(0xFFFFu << s)) | (u32(v) << s);
	}
	float f(u32 i) const { return std::bit_cast<float>(w[i]); }
	void set_f(u32 i, float v) { w[i] = std::bit_cast<u32>(v); }
	u64 d(u32 i) const { return (u64(w[2 * i]) << 32) | w[2 * i + 1]; }
	void set_d(u32 i, u64 v) { w[2 * i] = u32(v >> 32); w[2 * i + 1] = u32(v); }
	static Reg splat(u32 v) { return {{v, v, v, v}}; }
};

struct SPU {
	Reg r[128];
	u32 pc = 0;
	std::unique_ptr<u8[]> ls{new u8[LS_SIZE]()};

	// MFC command parameters (channels 16..21)
	u32 mfc_lsa = 0, mfc_eah = 0, mfc_eal = 0, mfc_size = 0, mfc_tag = 0;
	u32 tag_mask = 0;
	u32 atomic_status = 0;
	bool has_reservation = false;
	u32 reservation_ea = 0;
	u8 reservation_data[128];
	u32 event_mask = 0, decrementer = 0;
	u64 decrementer_written_ns = 0;   // host time of the last SPU_WrDec
	u64 executed = 0;
	u32 pc_samples[64] = {};   // every 4096th pc, for finding where a stuck program spins
	bool dma_fault = false;    // a DMA addressed unmapped guest memory; the program is stopped
	u32 last_channel_op = 0;   // (ch << 1) | is_write of the most recent channel access
	ChannelHost* host = nullptr;   // mailbox/signal channels; null for SPURS jobs

	u32 ls32(u32 a) const { u32 v; std::memcpy(&v, &ls[a & LS_MASK & ~3u], 4); return std::byteswap(v); }
	void set_ls32(u32 a, u32 v) { v = std::byteswap(v); std::memcpy(&ls[a & LS_MASK & ~3u], &v, 4); }
	// Quadword loads and stores. Inline (and one byte shuffle each): they are the most
	// frequent operations in recompiled SPU code.
#if defined(_M_ARM64) || defined(__aarch64__)
	// ARM64: rev32 swaps the bytes of each word in one instruction
	Reg read_qw(u32 a) const {
		Reg r;
		vst1q_u8(reinterpret_cast<u8*>(r.w), vrev32q_u8(vld1q_u8(&ls[a & LS_MASK & ~15u])));
		return r;
	}
	void write_qw(u32 a, const Reg& v) {
		vst1q_u8(&ls[a & LS_MASK & ~15u], vrev32q_u8(vld1q_u8(reinterpret_cast<const u8*>(v.w))));
	}
#else
	Reg read_qw(u32 a) const {
		Reg r;
		__m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(&ls[a & LS_MASK & ~15u]));
		_mm_store_si128(reinterpret_cast<__m128i*>(r.w), _mm_shuffle_epi8(v, word_swap()));
		return r;
	}
	void write_qw(u32 a, const Reg& v) {
		__m128i x = _mm_shuffle_epi8(_mm_load_si128(reinterpret_cast<const __m128i*>(v.w)), word_swap());
		_mm_storeu_si128(reinterpret_cast<__m128i*>(&ls[a & LS_MASK & ~15u]), x);
	}
#endif
	// big-endian words in memory <-> host-order words in a Reg
	static __m128i word_swap() { return _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12); }
};

// `entered`: run_until_in() reached [lo, hi) (compiled code takes over from there)
enum class StopReason { stop, halt, error, entered };

// Run from spu.pc until a `stop` instruction (its signal code in *code) or an error.
StopReason run(SPU& spu, u32* code, u64 max_instructions = 2'000'000'000ull);

// Same, but also returns `entered` once pc reaches [lo, hi) after at least one instruction
// (and, given `entries`, only at an address whose bit is set: bit i is lo + 4 * i).
StopReason run_until_in(SPU& spu, u32* code, u64 max_instructions, u32 lo, u32 hi, const u64* entries = nullptr);

// Debugging: runs the one instruction at s.pc. Returns 0, or 1 + StopReason if it stopped.
u32 step(SPU& spu, u32* code);

// Serializes the 128-byte atomic MFC commands; host code updating a structure the
// SPU program accesses with GETLLAR/PUTLLC takes it too.
std::mutex& atomic_lock();

// Debugging: while set, every plain DMA transfer of the calling thread's SPU is
// appended here (not the atomic commands), for checking that jobs are independent.
struct DmaRecord { u32 ea, size; bool put; u64 hash = 0; };   // hash: FNV-1a of what a GET read
extern thread_local std::vector<DmaRecord>* t_dma_log;

// The 32-bit stop instruction for a given signal code (for planting return traps).
constexpr u32 stop_instruction(u32 code) { return code & 0x3FFF; }

} // namespace spu
