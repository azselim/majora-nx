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
