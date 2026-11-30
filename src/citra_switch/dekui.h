// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <cstdint>
#include <string>

// Switch frontend glue for DekUI (MM3D presentation). Its settings live in the quick menu's
// Majora's Mask and HUD Layout pages (dekui_settings.cpp).
namespace SwitchFrontend::DekUI {

// The Majora's Mask 3D (USA) title the presentation hooks are written against.
inline constexpr std::uint64_t kTitleId = 0x0004000000125500ULL;

// DekUI's per-user folder: presentation.json, translations and shader cache reset requests.
std::string LocalDir();

// Folder the translation importer reads a romfs dump from.
std::string TranslationImportDir();

// Imports a translated romfs from TranslationImportDir() and reports the result in a toast.
void ImportTranslation();

// Runs before the renderer is created for a new session.
void PrepareBoot(std::uint64_t program_id);

// Whether the running game is the one DekUI supports, so its settings apply.
bool IsSupportedTitle();

// The program id the current session booted with.
std::uint64_t BootedProgramId();

// Called once per frontend loop iteration while a game runs.
void Update();

} // namespace SwitchFrontend::DekUI
