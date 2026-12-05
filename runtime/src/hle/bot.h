// CPU players: see bot.cpp.
#pragma once

#include "input/input.h"
#include "runtime/kernel.h"

namespace bot {

void game_thread_tick();   // game main thread, from cellPadGetData

// What a bot-driven pad port reports; false for ports no bot drives.
bool pad(u32 port, input::PadState& out);

// A round's results screen opened (match lock). Testing: TEST_EXIT_AT_RESULTS=n logs the bots'
// round summary and ends the program at the nth one, so test runs stop when the match is over.
void results_screen();

// Whether a bot drives this pad port (its keystrokes are kept from the menus).
bool drives(u32 port);

} // namespace bot
