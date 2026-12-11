// Ultimate Trainer - menu helpers (owner: Paket B). GPL-3.0-or-later.
// Toasts (design.md §3.6): top centre, max 3, 2.5 s (errors 4 s), the same text within 2 s counts up "x3".
// Script fiber only.
#pragma once
#include <cstdint>
#include <string>

namespace ut::menu {

enum class ToastKind : std::uint8_t { Info, Ok, Warn, Err };
void Toast(ToastKind kind, const std::string& text, std::uint32_t ms = 0);  // ms 0 = default duration

}  // namespace ut::menu
