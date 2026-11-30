// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <utility>

#include "citra_switch/config.h"
#include "citra_switch/dekui.h"
#include "common/file_util.h"
#include "common/logging/log.h"
#include "common/settings.h"
#include "core/core.h"
#include "mm3d/diagnostics.h"
#include "mm3d/player_settings.h"
#include "mm3d/player_settings_bridge.h"
#include "mm3d/shader_cache_reset.h"
#include "mm3d/translation.h"
#include "video_core/overlay.h"

namespace SwitchFrontend::DekUI {
namespace {

bool s_hint_pending{};
bool s_supported_title{};
std::uint64_t s_program_id{};

} // namespace

std::string LocalDir() {
    return FileUtil::GetUserPath(FileUtil::UserPath::ConfigDir) + "mm3d-local/";
}

std::string TranslationImportDir() {
    return GetActiveUserDir() + "dekui/translation/romfs";
}

void ImportTranslation() {
    const std::string source = TranslationImportDir();
    if (!FileUtil::IsDirectory(source)) {
        VideoCore::PostOverlayToast("Copy a translated romfs folder to " + source + " first", 6000);
        return;
    }
    const std::string error = MM3D::Translation::Import(source, LocalDir());
    if (error.empty()) {
        VideoCore::PostOverlayToast("Translation imported. Restart the game to use it.", 5000);
    } else {
        LOG_ERROR(Frontend, "Translation import failed: {}", error);
        VideoCore::PostOverlayToast("Translation import failed: " + error, 6000);
    }
}

void PrepareBoot(std::uint64_t program_id) {
    // The previous session's renderer is gone, so its cache can no longer be written back.
    const auto reset = MM3D::ShaderCacheReset::ApplyPending(
        QString::fromStdString(LocalDir()),
        QString::fromStdString(FileUtil::GetUserPath(FileUtil::UserPath::ShaderDir)), program_id,
        false);
    if (!reset.error.isEmpty()) {
        LOG_ERROR(Frontend, "Shader cache reset failed: {}", reset.error.toStdString());
    } else if (reset.reset) {
        LOG_INFO(Frontend, "Reset MM3D shader and pipeline caches before renderer startup");
    }
    s_hint_pending = true;
    s_program_id = program_id;
    s_supported_title = program_id == kTitleId;
    LOG_INFO(Frontend, "DekUI: program id {:016X}, supported title: {}", program_id,
             s_supported_title);
}

bool IsSupportedTitle() {
    return s_supported_title;
}

std::uint64_t BootedProgramId() {
    return s_program_id;
}

void Update() {
    // The presentation code requests emulator setting changes, e.g. hardware shaders for its
    // frame interpolation modes.
    MM3D::PlayerSettings::ApplyPending(
        Settings::values, [] { Core::System::GetInstance().ApplySettings(); },
        [] { SaveConfig(); });
    if (!MM3D::presentation_available.load() || !std::exchange(s_hint_pending, false)) {
        return;
    }
    VideoCore::PostOverlayToast(
        s_supported_title ? "DekUI settings: Quick Menu (+ and -) > Majora's Mask"
                          : "DekUI enhancements only apply to Majora's Mask 3D (USA)",
        5000);
}

} // namespace SwitchFrontend::DekUI
