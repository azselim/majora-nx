// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <cstdint>
#include <string>

namespace SwitchFrontend {
struct InputState;
}

// Switch frontend glue for the DekUI (MM3D presentation) settings overlay.
namespace SwitchFrontend::DekUI {

// The Majora's Mask 3D (USA) title the presentation hooks are written against.
inline constexpr std::uint64_t kTitleId = 0x0004000000125500ULL;

// libnx HidNpadButton bits. dekui.cpp also includes core headers, which clash with <switch.h>.
namespace Button {
inline constexpr std::uint64_t A = 1ULL << 0;
inline constexpr std::uint64_t B = 1ULL << 1;
inline constexpr std::uint64_t X = 1ULL << 2;
inline constexpr std::uint64_t Y = 1ULL << 3;
inline constexpr std::uint64_t StickL = 1ULL << 4;
inline constexpr std::uint64_t StickR = 1ULL << 5;
inline constexpr std::uint64_t L = 1ULL << 6;
inline constexpr std::uint64_t R = 1ULL << 7;
inline constexpr std::uint64_t ZL = 1ULL << 8;
inline constexpr std::uint64_t ZR = 1ULL << 9;
inline constexpr std::uint64_t Plus = 1ULL << 10;
inline constexpr std::uint64_t Minus = 1ULL << 11;
inline constexpr std::uint64_t Left = 1ULL << 12;
inline constexpr std::uint64_t Up = 1ULL << 13;
inline constexpr std::uint64_t Right = 1ULL << 14;
inline constexpr std::uint64_t Down = 1ULL << 15;
inline constexpr std::uint64_t StickLLeft = 1ULL << 16;
inline constexpr std::uint64_t StickLUp = 1ULL << 17;
inline constexpr std::uint64_t StickLRight = 1ULL << 18;
inline constexpr std::uint64_t StickLDown = 1ULL << 19;
inline constexpr std::uint64_t StickRLeft = 1ULL << 20;
inline constexpr std::uint64_t StickRUp = 1ULL << 21;
inline constexpr std::uint64_t StickRRight = 1ULL << 22;
inline constexpr std::uint64_t StickRDown = 1ULL << 23;
} // namespace Button

// Physical buttons (HidNpadButton_*) that open and close the DekUI settings panel.
std::uint64_t ToggleChord();
const char* ToggleChordName();

// Folder the translation importer reads a romfs dump from.
std::string TranslationImportDir();

// Runs before the renderer is created for a new session.
void PrepareBoot(std::uint64_t program_id);

enum class FrameResult {
    Pass,     // DekUI is idle; the guest gets the frame's input.
    Consumed, // DekUI owns the controller and touchscreen this frame.
    ExitGame, // The player chose Quit in the DekUI panel.
    OpenQuickMenu,
};

// Called once per frontend loop iteration while a game runs and the quick menu is closed.
FrameResult Update(std::uint64_t held, std::uint64_t prev_held, const InputState& state);

// Drops all held overlay input.
void ReleaseInput();

// Hides the panel and drops its input, e.g. when the quick menu takes over.
void Suspend();

} // namespace SwitchFrontend::DekUI
