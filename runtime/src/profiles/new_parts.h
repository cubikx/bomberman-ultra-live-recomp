// Customize Bomberman: a strip of this session's new costume pieces (settings.ini [game]
// show_new_costumes). See new_parts.cpp.
#pragma once

#include <cstdint>
#include <string>

namespace new_parts {

// Game thread, after profiles has settled which record each slot holds: the first time a
// person (a profile name, or a slot's guest) is seen, their unlocked pieces are noted as
// what they started the session with.
void observe(uint32_t slot, const std::string& person, uint32_t record_ea);

// The Customize scene (CustomizeCharacterScreen.xui, XML) with the strip's elements added;
// empty if the scene does not look as expected.
std::string patch_scene(const std::string& scene);

} // namespace new_parts
