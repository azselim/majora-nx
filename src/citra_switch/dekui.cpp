// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <array>
#include <cstdlib>
#include <utility>
#include <imgui.h>
#include <switch.h>

#include "citra_switch/config.h"
#include "citra_switch/dekui.h"
#include "citra_switch/emu_window.h"
#include "citra_switch/input.h"
#include "common/file_util.h"
#include "common/logging/log.h"
#include "common/settings.h"
#include "core/core.h"
#include "mm3d/diagnostics.h"
#include "mm3d/pause_control.h"
#include "mm3d/player_settings.h"
#include "mm3d/player_settings_bridge.h"
#include "mm3d/shader_cache_reset.h"
#include "mm3d/translation.h"
#include "video_core/overlay.h"

namespace SwitchFrontend::DekUI {
namespace {

constexpr std::uint64_t kChord = HidNpadButton_L | HidNpadButton_R | HidNpadButton_Minus;
// Horizon reports touches in handheld panel pixels regardless of the output resolution.
constexpr float kTouchWidth = 1280.f;
constexpr float kTouchHeight = 720.f;

constexpr std::array<std::pair<std::uint64_t, ImGuiKey>, 22> kGamepad{{
    // ImGui's navigation semantics: FaceDown activates and FaceRight cancels, which is where
    // Nintendo puts confirm (A) and back (B) in its own UI.
    {HidNpadButton_A, ImGuiKey_GamepadFaceDown},
    {HidNpadButton_B, ImGuiKey_GamepadFaceRight},
    {HidNpadButton_X, ImGuiKey_GamepadFaceUp},
    {HidNpadButton_Y, ImGuiKey_GamepadFaceLeft},
    {HidNpadButton_Up, ImGuiKey_GamepadDpadUp},
    {HidNpadButton_Down, ImGuiKey_GamepadDpadDown},
    {HidNpadButton_Left, ImGuiKey_GamepadDpadLeft},
    {HidNpadButton_Right, ImGuiKey_GamepadDpadRight},
    {HidNpadButton_L, ImGuiKey_GamepadL1},
    {HidNpadButton_R, ImGuiKey_GamepadR1},
    {HidNpadButton_ZL, ImGuiKey_GamepadL2},
    {HidNpadButton_ZR, ImGuiKey_GamepadR2},
    {HidNpadButton_StickL, ImGuiKey_GamepadL3},
    {HidNpadButton_StickR, ImGuiKey_GamepadR3},
    {HidNpadButton_StickLUp, ImGuiKey_GamepadLStickUp},
    {HidNpadButton_StickLDown, ImGuiKey_GamepadLStickDown},
    {HidNpadButton_StickLLeft, ImGuiKey_GamepadLStickLeft},
    {HidNpadButton_StickLRight, ImGuiKey_GamepadLStickRight},
    {HidNpadButton_StickRUp, ImGuiKey_GamepadRStickUp},
    {HidNpadButton_StickRDown, ImGuiKey_GamepadRStickDown},
    {HidNpadButton_StickRLeft, ImGuiKey_GamepadRStickLeft},
    {HidNpadButton_StickRRight, ImGuiKey_GamepadRStickRight},
}};

std::uint64_t s_sent_keys{};
// Buttons held through the toggle chord stay hidden from ImGui until released.
std::uint64_t s_suppressed{};
bool s_hint_pending{};
bool s_supported_title{};
bool s_touch_down{};
float s_touch_x{};
float s_touch_y{};

std::string LocalDir() {
    return FileUtil::GetUserPath(FileUtil::UserPath::ConfigDir) + "mm3d-local/";
}

void SendKeys(std::uint64_t held) {
    for (const auto& [button, key] : kGamepad) {
        const bool down = (held & button) != 0;
        if (down != ((s_sent_keys & button) != 0)) {
            MM3D::KeyInput(key, down);
        }
    }
    s_sent_keys = held;
}

void ReleaseTouch() {
    if (s_touch_down) {
        MM3D::Pointer(s_touch_x, s_touch_y, 0, false);
        s_touch_down = false;
    }
}

void UpdateTouch(const InputState& state) {
    if (!state.touch_pressed) {
        ReleaseTouch();
        return;
    }
    const EmuWindow_Switch* window = GetEmuWindow();
    if (!window) {
        return;
    }
    const auto& layout = window->GetFramebufferLayout();
    s_touch_x = static_cast<float>(state.touch_x) * static_cast<float>(layout.width) / kTouchWidth;
    s_touch_y = static_cast<float>(state.touch_y) * static_cast<float>(layout.height) / kTouchHeight;
    if (s_touch_down) {
        MM3D::Pointer(s_touch_x, s_touch_y);
    } else {
        MM3D::Pointer(s_touch_x, s_touch_y, 0, true);
        s_touch_down = true;
    }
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

// Requests raised by buttons in the DekUI panel. Desktop-only requests (file dialogs, fullscreen,
// shortcut editors) are compiled out of the player UI on Switch, so only these can arrive.
FrameResult PumpRequests() {
    using namespace MM3D::PlayerSettings;
    ApplyPending(
        Settings::values, [] { Core::System::GetInstance().ApplySettings(); },
        [] { SaveConfig(); });
    if (MM3D::Translation::import_requested.exchange(false)) {
        ImportTranslation();
    }
    auto& system = Core::System::GetInstance();
    if (MM3D::step_requested.exchange(false) && system.IsPoweredOn() &&
        system.frame_limiter.IsFrameAdvancing()) {
        for (unsigned i = 0; i < MM3D::inspection_step_count.load(); ++i) {
            system.frame_limiter.AdvanceFrame();
        }
    }
    open_textures.store(false);
    open_cheats.store(false);
    fullscreen_shortcut.store(false);
    textures_shortcut.store(false);
    fullscreen.store(false);
    about.store(false);
    if (quit.exchange(false)) {
        return FrameResult::ExitGame;
    }
    if (controls.exchange(false)) {
        return FrameResult::OpenQuickMenu;
    }
    return FrameResult::Pass;
}

} // namespace

std::uint64_t ToggleChord() {
    return kChord;
}

const char* ToggleChordName() {
    return "L + R + Minus";
}

std::string TranslationImportDir() {
    return GetActiveUserDir() + "dekui/translation/romfs";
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
    s_supported_title = program_id == kTitleId;
}

FrameResult Update(std::uint64_t held, std::uint64_t prev_held, const InputState& state) {
    const FrameResult request = PumpRequests();
    if (request != FrameResult::Pass) {
        Suspend();
        return request;
    }
    if (!MM3D::presentation_available.load()) {
        ReleaseInput();
        return FrameResult::Pass;
    }
    if (std::exchange(s_hint_pending, false)) {
        VideoCore::PostOverlayToast(
            s_supported_title ? std::string("DekUI settings: ") + ToggleChordName()
                              : std::string("DekUI enhancements only apply to Majora's Mask 3D (USA)"),
            5000);
    }

    const bool chord_edge = (held & kChord) == kChord && (prev_held & kChord) != kChord;
    if (chord_edge) {
        MM3D::ToggleOverlay();
    }
    if (!MM3D::overlay_visible.load()) {
        ReleaseInput();
        // Swallow the frame that closed the panel so the chord's buttons don't reach the game.
        return chord_edge ? FrameResult::Consumed : FrameResult::Pass;
    }
    if ((held & HidNpadButton_Plus) && !(prev_held & HidNpadButton_Plus)) {
        Suspend();
        return FrameResult::Consumed;
    }
    if (chord_edge) {
        s_suppressed = kChord;
    }
    s_suppressed &= held;
    SendKeys(held & ~s_suppressed);
    UpdateTouch(state);
    return FrameResult::Consumed;
}

void ReleaseInput() {
    SendKeys(0);
    ReleaseTouch();
}

void Suspend() {
    MM3D::overlay_visible.store(false);
    ReleaseInput();
}

} // namespace SwitchFrontend::DekUI
