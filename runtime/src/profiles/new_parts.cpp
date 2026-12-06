// Customize Bomberman: the costume pieces picked up this session, in a strip at the top
// left of the screen with a NEW tag under each (settings.ini [game] show_new_costumes).
//
// Unlocks: each player record (Framework+32, 272 bytes per slot) has one 64-bit mask per
// part list at +0x68 (heads), +0x70 (faces), +0x78 (bodies); bit n is part n (0-53, the
// 10 bits above are always set). observe() keeps each person's masks from the first time
// they are seen this session; a bit set now but not then is a new piece.
//
// How the screen draws its pieces: the three lists (CCharacterPartsList) show each cell as
// a figure ("modelFig") filled with part of one render texture, tex:://parttexture. The
// parts preview object (Customize object +0x3C) draws the parts into it every frame in
// sub_00062478 (vtable slot 0x1b037c): a 1024x1024 target in 3x3 cells of 340 px, column =
// list (head, face, body), row = visible row; the part in a cell is taken from the
// object's part lists (+0x633: all head ids, then faces, then bodies; counts at +0x630/1,
// each list's top row at +0x620..0x622). A list cell's figure is made 340 x 340 units (TOC
// float 0x1b74ec), which shows one cell of the texture at its own size, with fill
// translate (column, row) x 1/3 (0x1b74e0), and scaled by 0.3775 (0x1b74e4) to 128 units.
//
// The strip: while it has pieces, the renderer's viewports (call hooks on sub_000A0798)
// are moved to 256 px cells, leaving room at the right and bottom of the texture, and the
// list figures' constants are changed to match (256 units, 1/4, scale x 340/256). Then the
// renderer runs a second time on a copy of the object whose lists hold the new pieces, with
// its viewports moved into the free cells and its clear skipped. The strip's figures
// (newFig0-5, added to the scene by media_patch.cpp with patch_scene()) take those cells
// the same way the lists do.
#include "profiles/new_parts.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

#include "config/config.h"
#include "ppu/recomp.h"
#include "runtime/kernel.h"

namespace {

constexpr u32 PARTS = 54;               // part ids per list
constexpr u32 MASKS = 0x68;             // record: head, face, body masks (u64 each)
constexpr u64 ALWAYS = 0xFFC0000000000000ull;   // bits above the last part, always set

// The game's functions and data
constexpr u32 RENDER_VTABLE_SLOT = 0x1b037c;   // parts preview: draw the parts (sub_00062478)
constexpr u32 RENDER_PARTS = 0x62478;
constexpr u32 GET_CHILD = 0xc8458;             // (hParent, id, HXUIOBJ* out)
constexpr u32 SHOW = 0x12d5c0;                 // (hObj, bool)
constexpr u32 SET_FILL_IMAGE = 0xf77b0;        // (hFigure, path)
constexpr u32 SET_SIZE = 0xc7740;              // (hElement; f1 height, f2 width)
constexpr u32 SET_SCALE = 0xc7808;             // (hElement, float[3])
constexpr u32 SET_FILL_TRANSLATE = 0xe5338;    // (hFigure, float[3])
constexpr u32 PART_TEXTURE_PATH = 0x17bf68;    // L"tex:://parttexture"
constexpr u32 CELL_STEP = 0x1b74e0;            // list figure fill translate per cell (1/3)
constexpr u32 CELL_SCALE = 0x1b74e4;           // list figure scale (0.3775)
constexpr u32 CELL_SIZE = 0x1b74ec;            // list figure size (340: one cell of the texture)
constexpr float CELL_STEP_340 = 1.0f / 3.0f, CELL_SCALE_340 = 0.3775f, CELL_SIZE_340 = 340.0f;
constexpr float STRIP_PX = 104.0f;             // a strip figure on screen (1280x720 units)

// The parts preview object
constexpr u32 OBJ_ANGLES = 0x614, OBJ_TOPS = 0x620, OBJ_COUNTS = 0x630, OBJ_LISTS = 0x633;
constexpr u32 OBJ_COPY = 0x800;

// The Customize object (CCustomizeCharacter)
constexpr u32 CUST_SCENE = 0x4, CUST_SLOT = 0x40;   // (+0x3C: the parts preview object)

constexpr int STRIP = 6;                       // figures in the strip
constexpr int PER_LIST = 3;                    // rows the renderer draws per list

// Texture cells: the lists' 3x3 at 256 px, then the strip's (column, row) and one more
// for cells the second pass draws but nothing shows.
constexpr int SMALL = 256;
constexpr int STRIP_CELLS[STRIP + 1][2] = {{3, 0}, {3, 1}, {3, 2}, {3, 3}, {0, 3}, {1, 3}, {2, 3}};

struct Piece {
	int list, id;
};

std::mutex g_lock;
std::map<std::string, std::array<u64, 3>> g_start;   // person -> masks when first seen
std::string g_slot_person[8];
u32 g_slot_record[8] = {};

// Game thread (screen update and the renderer)
std::vector<Piece> g_strip;        // shown now
int g_pass = 0;                    // renderer pass: 0 untouched, 1 lists, 2 strip
int g_draws_since_update = 0;      // renderer runs since Customize last updated
int g_cell_slot[3][PER_LIST];      // pass 2: (list, row) -> strip cell (STRIP = unused)
bool g_installed = false;
u32 g_fake = 0;                    // copy of the preview object for pass 2
float g_angles[PER_LIST] = {};     // pass 2's spin, kept between frames
u32 g_scratch = 0;
u32 g_scene = 0;                   // the scene the figures below belong to
u32 g_figs[STRIP] = {}, g_tags[STRIP] = {};
int g_shown = -1;

u32 call(PPUContext& ctx, u32 fn, u64 a = 0, u64 b = 0, u64 c = 0) {
	ctx.r[3] = a;
	ctx.r[4] = b;
	ctx.r[5] = c;
	ppu_icall(ctx, fn);
	return u32(ctx.r[3]);
}

u32 wstr(const char* s, u32 at) {
	u32 i = 0;
	for (; s[i]; i++) st16(at + 2 * i, u16(u8(s[i])));
	st16(at + 2 * i, 0);
	return at;
}

u32 child(PPUContext& ctx, u32 scene, const char* id) {
	st32(g_scratch, 0);
	call(ctx, GET_CHILD, scene, wstr(id, g_scratch + 0x40), g_scratch);
	return ld32(g_scratch);
}

std::vector<Piece> new_pieces(u32 slot) {
	std::lock_guard lock(g_lock);
	std::vector<Piece> out;
	if (slot >= 8 || !g_slot_record[slot]) return out;
	auto it = g_start.find(g_slot_person[slot]);
	if (it == g_start.end()) return out;
	int per_list[3] = {};
	for (int list = 0; list < 3; list++) {
		u64 now = ld64(g_slot_record[slot] + MASKS + 8 * list), added = now & ~it->second[list] & ~ALWAYS;
		for (int id = 0; id < int(PARTS) && out.size() < STRIP; id++)
			if (added >> id & 1 && per_list[list] < PER_LIST) {
				out.push_back({list, id});
				per_list[list]++;
			}
	}
	return out;
}

void set_cell_constants(bool small) {
	stf32(CELL_STEP, small ? 0.25f : CELL_STEP_340);
	stf32(CELL_SCALE, small ? CELL_SCALE_340 * CELL_SIZE_340 / SMALL : CELL_SCALE_340);
	stf32(CELL_SIZE, small ? float(SMALL) : CELL_SIZE_340);
}

// The parts preview's draw, through its vtable while the feature is on.
void render_parts(PPUContext& ctx) {
	PPUContext saved = ctx;
	u32 obj = u32(ctx.r[3]);
	// only while Customize is up (its update and this draw alternate every frame)
	if (++g_draws_since_update > 2) g_strip.clear();
	g_pass = g_strip.empty() ? 0 : 1;
	ppu_icall(ctx, RENDER_PARTS);
	if (!g_strip.empty()) {
		if (!g_fake) g_fake = vm::alloc(vm::MAIN_BASE, OBJ_COPY, 16);
		std::memcpy(vm_ptr(g_fake), vm_ptr(obj), OBJ_COPY);
		// each list's rows: its new pieces, padded with part 0 drawn into the spare cell
		int rows[3] = {};
		for (auto& l : g_cell_slot)
			for (int& s : l) s = STRIP;
		for (size_t i = 0; i < g_strip.size(); i++) {
			const Piece& p = g_strip[i];
			int row = rows[p.list]++;
			st8(g_fake + OBJ_LISTS + p.list * PER_LIST + row, u8(p.id));
			g_cell_slot[p.list][row] = int(i);
		}
		for (int list = 0; list < 3; list++)
			for (int row = rows[list]; row < PER_LIST; row++) st8(g_fake + OBJ_LISTS + list * PER_LIST + row, 0);
		for (int list = 0; list < 3; list++) {
			st8(g_fake + OBJ_TOPS + list, 0);
			st8(g_fake + OBJ_COUNTS + list, PER_LIST);
		}
		for (int row = 0; row < PER_LIST; row++) stf32(g_fake + OBJ_ANGLES + 4 * row, g_angles[row]);
		ctx = saved;
		ctx.r[3] = g_fake;
		g_pass = 2;
		ppu_icall(ctx, RENDER_PARTS);
		for (int row = 0; row < PER_LIST; row++) g_angles[row] = ldf32(g_fake + OBJ_ANGLES + 4 * row);
	}
	g_pass = 0;
	ctx = saved;
}

void install() {
	if (g_installed) return;
	g_installed = true;
	g_scratch = vm::alloc(vm::MAIN_BASE, 0x100, 16);
	st32(RENDER_VTABLE_SLOT, hle_trampoline(render_parts, "parts preview draw (new costume pieces)"));
}

void show(PPUContext& ctx, u32 obj, int n) {
	if (obj == g_scene && n == g_shown) return;
	g_shown = n;
	for (int i = 0; i < STRIP; i++) {
		if (g_figs[i]) call(ctx, SHOW, g_figs[i], i < n);
		if (g_tags[i]) call(ctx, SHOW, g_tags[i], i < n);
	}
}

// Find the strip's figures in a newly opened scene and point them at their cells.
void attach(PPUContext& ctx, u32 scene) {
	g_scene = scene;
	g_shown = -1;
	char id[16];
	int found = 0;
	for (int i = 0; i < STRIP; i++) {
		std::snprintf(id, sizeof id, "newFig%d", i);
		g_figs[i] = child(ctx, scene, id);
		std::snprintf(id, sizeof id, "newTag%d", i);
		g_tags[i] = child(ctx, scene, id);
		if (!g_figs[i]) continue;
		found++;
		u32 fig = g_figs[i];
		call(ctx, SET_FILL_IMAGE, fig, PART_TEXTURE_PATH);
		ctx.f[1] = ctx.f[2] = SMALL;
		call(ctx, SET_SIZE, fig);
		stf32(g_scratch + 0x80, STRIP_PX / SMALL);
		stf32(g_scratch + 0x84, STRIP_PX / SMALL);
		stf32(g_scratch + 0x88, 1.0f);
		call(ctx, SET_SCALE, fig, g_scratch + 0x80);
		stf32(g_scratch + 0x80, STRIP_CELLS[i][0] * 0.25f);
		stf32(g_scratch + 0x84, STRIP_CELLS[i][1] * 0.25f);
		stf32(g_scratch + 0x88, 0.0f);
		call(ctx, SET_FILL_TRANSLATE, fig, g_scratch + 0x80);
	}
	if (!found) LOG_WARN("new costumes: the Customize scene has no strip (media.zip not patched?)");
}

} // namespace

namespace new_parts {

void observe(uint32_t slot, const std::string& person, uint32_t record_ea) {
	if (slot >= 8) return;
	std::array<u64, 3> m;
	for (int list = 0; list < 3; list++) m[list] = ld64(record_ea + MASKS + 8 * list);
	// a record not loaded yet (or never written) has no sensible masks
	if (std::any_of(m.begin(), m.end(), [](u64 v) { return (v & ALWAYS) != ALWAYS; })) return;
	// NEW_COSTUMES_TEST=1: the two highest unlocked pieces of each list count as new
	if (const char* t = std::getenv("NEW_COSTUMES_TEST"); t && *t && *t != '0')
		for (u64& v : m)
			for (int n = 0, id = int(PARTS) - 1; id >= 0 && n < 2; id--)
				if (v >> id & 1) {
					v &= ~(1ull << id);
					n++;
				}
	std::lock_guard lock(g_lock);
	g_slot_person[slot] = person;
	g_slot_record[slot] = record_ea;
	if (g_start.emplace(person, m).second)
		LOG_INFO("new costumes: %s starts with %016llx %016llx %016llx", person.c_str(), (unsigned long long)m[0],
		         (unsigned long long)m[1], (unsigned long long)m[2]);
}

std::string patch_scene(const std::string& scene) {
	size_t at = scene.find("<Timelines>");
	if (at == std::string::npos) at = scene.rfind("</XuiScene>");
	if (at == std::string::npos || scene.find("CCustomizeCharacter") == std::string::npos) return {};
	std::string add;
	char buf[2048];
	for (int i = 0; i < STRIP; i++) {
		int x = 26 + i * 80, y = 0;
		std::snprintf(buf, sizeof buf,
		              "<XuiFigure>\r\n<Properties>\r\n<Id>newFig%d</Id>\r\n<Width>85.000000</Width>\r\n"
		              "<Height>85.000000</Height>\r\n<Position>%d.000000,%d.000000,0.000000</Position>\r\n"
		              "<Scale>0.850000,0.850000,1.000000</Scale>\r\n<Show>false</Show>\r\n"
		              "<Stroke>\r\n<Properties>\r\n<StrokeColor>0xff0f0f80</StrokeColor>\r\n</Properties>\r\n</Stroke>\r\n"
		              "<Fill>\r\n<Properties>\r\n<FillType>4</FillType>\r\n</Properties>\r\n</Fill>\r\n"
		              "<Closed>true</Closed>\r\n<Points>4,0.000000,0.000000,0.000000,0.000000,87.000000,0.000000,0,"
		              "87.000000,0.000000,87.000000,0.000000,87.000000,104.000000,0,87.000000,104.000000,87.000000,"
		              "104.000000,0.000000,104.000000,0,0.000000,104.000000,0.000000,104.000000,0.000000,0.000000,0,"
		              "</Points>\r\n</Properties>\r\n</XuiFigure>\r\n"
		              "<XuiImage>\r\n<Properties>\r\n<Id>newTag%d</Id>\r\n<Width>60.000000</Width>\r\n"
		              "<Height>40.000000</Height>\r\n<Position>%d.000000,%d.000000,0.000000</Position>\r\n"
		              "<Show>false</Show>\r\n<SizeMode>2</SizeMode>\r\n<ImagePath>..\\fe_images\\NEW.png</ImagePath>\r\n"
		              "</Properties>\r\n</XuiImage>\r\n",
		              i, x, y, i, x + 22, y + 84);
		add += buf;
	}
	std::string out = scene;
	out.insert(at, add);
	return out;
}

} // namespace new_parts

// Customize's per-frame update (sub_0010F2C0), at its first call (sub_000E4E80, the
// scenes' common update): r3 = the Customize object. Picks this player's new pieces and
// shows that many figures.
void hook_customize_update(PPUContext& ctx, PPUFunc original) {
	u32 obj = u32(ctx.r[3]);
	original(ctx);
	if (!config::get().show_new_costumes) return;
	PPUContext saved = ctx;
	install();
	u32 scene = ld32(obj + CUST_SCENE);
	if (scene != g_scene) attach(ctx, scene);
	g_strip = new_pieces(ld8(obj + CUST_SLOT));
	g_draws_since_update = 0;
	set_cell_constants(!g_strip.empty());
	show(ctx, obj, int(g_strip.size()));
	ctx = saved;
}

// The renderer's viewports (x0, y0, x1, y1 in the 1024x1024 target), moved to 256 px
// cells (pass 1) or into the strip's cells (pass 2). The full-target viewport it sets on
// its way out is left alone.
void hook_parts_viewport(PPUContext& ctx, PPUFunc original) {
	int x0 = int(ctx.r[3]), y0 = int(ctx.r[4]), x1 = int(ctx.r[5]);
	if (g_pass && x1 - x0 == 339) {
		int col = x0 / 340, row = y0 / 340;
		if (g_pass == 2) {
			const int* cell = STRIP_CELLS[g_cell_slot[std::min(col, 2)][std::min(row, PER_LIST - 1)]];
			col = cell[0];
			row = cell[1];
		}
		ctx.r[3] = u64(col * SMALL);
		ctx.r[4] = u64(row * SMALL);
		ctx.r[5] = u64(col * SMALL + SMALL - 1);
		ctx.r[6] = u64(row * SMALL + SMALL - 1);
	}
	original(ctx);
}

// The renderer's clear of the whole target: not again in pass 2, which draws over pass 1.
void hook_parts_clear(PPUContext& ctx, PPUFunc original) {
	if (g_pass == 2) return;
	original(ctx);
}
