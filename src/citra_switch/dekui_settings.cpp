// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <deque>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <fmt/format.h>

#include "citra_switch/dekui.h"
#include "citra_switch/settings_registry.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/player_menu.h"
#include "mm3d/shader_cache_reset.h"
#include "mm3d/stick_controls.h"
#include "mm3d/translation.h"
#include "video_core/overlay.h"

namespace SwitchFrontend {
namespace {

using MM3D::Settings;
namespace Hud = MM3D::HudAdjustments;
namespace PlayerMenu = MM3D::PlayerMenu;

template <typename T>
using Field = std::function<T&(Settings&)>;

template <typename T>
T Read(const std::function<T(const Settings&)>& read) {
    T out{};
    PlayerMenu::Read([&](const Settings& settings) { out = read(settings); });
    return out;
}

template <typename T>
T Get(const Field<T>& field) {
    // Fields are only read through the reference.
    return Read<T>([&](const Settings& settings) { return field(const_cast<Settings&>(settings)); });
}

std::string BoolText(bool on) {
    return on ? "On" : "Off";
}

std::string Percent(float value) {
    return fmt::format("{:.0f}%", value * 100.f);
}

std::string Signed(int value) {
    return fmt::format("{:+d}", value);
}

// Entry labels and headings must outlive the registry, which only keeps pointers.
const char* Keep(std::string text) {
    static std::deque<std::string> pool;
    return pool.emplace_back(std::move(text)).c_str();
}

Hud::Options HudDefaults(const Settings& settings) {
    return Hud::UiDefaults(settings.player_hud, true);
}

class Page {
public:
    Page(std::vector<SettingEntry>& out, QuickSection section) : out{out}, section{section} {}

    void Group(const char* name) {
        group = name;
    }

    SettingEntry& Add(const char* label, const char* description,
                      std::function<std::string()> value, std::function<void(int)> step,
                      std::uint32_t flags = EntryFlag::None) {
        SettingEntry entry;
        entry.id = label;
        entry.label = label;
        entry.description = description;
        entry.group = group;
        entry.subgroup = group;
        entry.quick = section;
        entry.flags = flags | EntryFlag::QuickOnly;
        entry.value = std::move(value);
        entry.step = std::move(step);
        entry.quick_visible = [] {
            return DekUI::IsSupportedTitle() && PlayerMenu::Available();
        };
        return out.emplace_back(std::move(entry));
    }

    void Toggle(const char* label, const char* description, Field<bool> field,
                std::uint32_t flags = EntryFlag::None) {
        SettingEntry& entry = Add(
            label, description, [field] { return BoolText(Get(field)); },
            [field](int dir) {
                PlayerMenu::Apply([field, on = dir > 0](Settings& s) { field(s) = on; });
            },
            flags);
        entry.boolean = [field] { return Get(field); };
    }

    void Int(const char* label, const char* description, Field<int> field, int low, int high,
             int step, std::function<std::string(int)> format) {
        Add(
            label, description, [field, format] { return format(Get(field)); },
            [field, low, high, step](int dir) {
                PlayerMenu::Apply([=](Settings& s) {
                    field(s) = std::clamp(field(s) + dir * step, low, high);
                });
            });
    }

    void Float(const char* label, const char* description, Field<float> field, float low,
               float high, float step, std::function<std::string(float)> format) {
        Add(
            label, description, [field, format] { return format(Get(field)); },
            [field, low, high, step](int dir) {
                PlayerMenu::Apply([=](Settings& s) {
                    // Snap to the step so repeated presses never drift off the grid.
                    const float next = std::round(field(s) / step + dir) * step;
                    field(s) = std::clamp(next, low, high);
                });
            });
    }

    // `index` maps the settings to an option, `select` writes option `i` back.
    void Choice(const char* label, const char* description, std::span<const char* const> names,
                std::function<int(const Settings&)> index,
                std::function<void(Settings&, int)> select,
                std::uint32_t flags = EntryFlag::None) {
        const int count = static_cast<int>(names.size());
        Add(
            label, description,
            [names, index] {
                return std::string{names[static_cast<std::size_t>(Read<int>(index))]};
            },
            [index, select, count](int dir) {
                const int next = std::clamp(Read<int>(index) + dir, 0, count - 1);
                PlayerMenu::Apply([select, next](Settings& s) { select(s, next); });
            },
            flags);
    }

    // Runs `action` on A. Resets ask for a second press so a stray A doesn't undo a layout.
    void Action(const char* label, const char* description, std::function<void()> action,
                bool confirm = false, std::uint32_t flags = EntryFlag::None) {
        const int id = ++actions;
        Add(
            label, description,
            [id, confirm] { return confirm && IsArmed(id) ? "Press again" : ""; },
            [id, action, confirm](int dir) {
                if (dir < 0) {
                    return;
                }
                if (confirm && !IsArmed(id)) {
                    Arm(id);
                    return;
                }
                Arm(0);
                action();
            },
            flags);
    }

private:
    static constexpr auto kArmedFor = std::chrono::seconds{3};
    static inline int actions{};
    static inline int armed{};
    static inline std::chrono::steady_clock::time_point armed_at{};

    static bool IsArmed(int id) {
        return armed == id && std::chrono::steady_clock::now() - armed_at < kArmedFor;
    }
    static void Arm(int id) {
        armed = id;
        armed_at = std::chrono::steady_clock::now();
    }

    std::vector<SettingEntry>& out;
    QuickSection section;
    const char* group{};
};

constexpr std::array<const char*, 3> kFrameRates{"Original (30 FPS)", "60 FPS (GPU)",
                                                 "60 FPS (CPU)"};
constexpr std::array<const char*, 3> kPrices{"Off", "2x", "3x"};
constexpr std::array<const char*, 2> kAudioModes{"Balanced", "Accurate HLE"};

void BuildGame(std::vector<SettingEntry>& out) {
    Page page{out, QuickSection::MM3D};

    page.Group("Status");
    {
        SettingEntry& entry = page.Add(
            "DekUI unavailable", "",
            [] {
                if (!DekUI::IsSupportedTitle()) {
                    return fmt::format("Game {:016X} is not MM3D (USA)", DekUI::BootedProgramId());
                }
                return std::string{"Overlay not running"};
            },
            [](int) {});
        entry.quick_visible = [] {
            return !(DekUI::IsSupportedTitle() && PlayerMenu::Available());
        };
    }

    page.Group("Graphics");
    page.Choice(
        "Frame rate",
        "60 FPS (CPU) turns hardware shaders off, which is too slow on the Switch. Leaving it turns "
        "them back on.",
        kFrameRates,
        [](const Settings& s) {
            return !s.interpolation_60fps ? 0 : s.interpolation_cpu_vertices ? 2 : 1;
        },
        [](Settings& s, int i) {
            s.interpolation_60fps = i != 0;
            if (i != 0) {
                s.interpolation_cpu_vertices = i == 2;
            }
        });
    const auto fov = [](float value) { return fmt::format("{:.0f} deg", value); };
    page.Add(
        "Camera FOV", "45 degrees is the original camera. Higher values show a wider view.",
        [fov] { return fov(Get<float>([](Settings& s) -> float& { return s.game_camera_fov; })); },
        [](int dir) {
            PlayerMenu::Apply([dir](Settings& s) {
                s.game_camera_fov = std::clamp(std::round(s.game_camera_fov) + dir, 45.f, 70.f);
                // The native FOV replaces the old projection zoom; stacking both overzooms.
                s.camera_zoom_out = 1.f;
            });
        });
    page.Float(
        "Cutscene camera FOV",
        "45 degrees is the original. Values above 49 may reveal missing geometry in cutscenes.",
        [](Settings& s) -> float& { return s.cutscene_camera_fov; }, 45.f, 70.f, 1.f, fov);
    const auto times = [](float value) { return fmt::format("{:.2f}x", value); };
    page.Float("Enemy / NPC draw distance", "Extends how far loaded enemies and NPCs stay visible.",
               [](Settings& s) -> float& { return s.actor_draw_distance; }, 1.f, 3.f, .25f, times);
    page.Float("Vegetation / prop draw distance",
               "Extends how far bushes, flowers, signs and rocks stay visible.",
               [](Settings& s) -> float& { return s.prop_draw_distance; }, 1.f, 3.f, .25f, times);
    page.Toggle("Fix bloom", "Fixes inaccurate bloom at higher resolutions.",
                [](Settings& s) -> bool& { return s.fix_bloom; });
    page.Toggle("Disable fog", "Removes distance fog.",
                [](Settings& s) -> bool& { return s.disable_fog; });
    page.Toggle("HD Pictograph photos", "Saves pictograph photos at the internal resolution.",
                [](Settings& s) -> bool& { return s.hd_pictograph_photos; }, EntryFlag::Restart);
    page.Toggle("Show frame rate", "Shows the game's frame rate in the corner.",
                [](Settings& s) -> bool& { return s.show_performance; });

    page.Group("Difficulty");
    page.Int("Damage taken", "Multiplies the damage Link takes.",
             [](Settings& s) -> int& { return s.damage_multiplier; }, 1, 16, 1,
             [](int v) { return fmt::format("{}x", v); });
    const auto hearts = [](int v) { return fmt::format("{} hearts", v); };
    page.Int("Red potion healing", "Hearts restored, up to your maximum health.",
             [](Settings& s) -> int& { return s.red_potion_hearts; }, 1, 20, 1, hearts);
    page.Int("Blue potion healing", "Hearts restored. Blue potions still refill magic.",
             [](Settings& s) -> int& { return s.blue_potion_hearts; }, 1, 20, 1, hearts);
    page.Int("Bottled fairy healing", "Hearts restored when a bottled fairy is used.",
             [](Settings& s) -> int& { return s.bottled_fairy_hearts; }, 1, 20, 1, hearts);
    page.Toggle("Weaker enhanced defense",
                "Enhanced defense reduces damage by one-third instead of one-half.",
                [](Settings& s) -> bool& { return s.weaker_enhanced_defense; });
    page.Toggle("Disable heart drops", "",
                [](Settings& s) -> bool& { return s.disable_heart_drops; });
    page.Toggle("Disable rupee drops", "",
                [](Settings& s) -> bool& { return s.disable_rupee_drops; });
    page.Toggle("Disable fairy drops", "",
                [](Settings& s) -> bool& { return s.disable_fairy_drops; });
    page.Toggle("Disable magic drops", "",
                [](Settings& s) -> bool& { return s.disable_magic_drops; });
    page.Toggle("Disable ammo pickups", "Removes loose arrows, bombs, Deku sticks and Deku nuts.",
                [](Settings& s) -> bool& { return s.disable_ammo_pickups; });
    page.Toggle("Lose rupees on death", "Bank savings are unaffected.",
                [](Settings& s) -> bool& { return s.lose_rupees_on_death; });
    page.Toggle("Dying moves time forward 6 hours",
                "Continuing after a death advances the clock by six hours.",
                [](Settings& s) -> bool& { return s.advance_six_hours_on_death; });
    page.Toggle("Fast time", "Uses the first cycle's faster clock in every cycle.",
                [](Settings& s) -> bool& { return s.fast_time; });
    page.Toggle("World ends on death", "",
                [](Settings& s) -> bool& { return s.world_ends_on_death; });
    page.Choice(
        "Higher prices", "Multiplies purchase prices and fees.", kPrices,
        [](const Settings& s) { return s.double_prices ? std::clamp(s.price_multiplier - 1, 1, 2) : 0; },
        [](Settings& s, int i) {
            s.double_prices = i != 0;
            if (i != 0) {
                s.price_multiplier = i + 1;
            }
        },
        EntryFlag::Restart);
    page.Action(
        "Reset difficulty", "Restores every option in this group.",
        [] {
            PlayerMenu::Apply([](Settings& s) {
                const Settings fresh;
                s.damage_multiplier = fresh.damage_multiplier;
                s.weaker_enhanced_defense = fresh.weaker_enhanced_defense;
                s.red_potion_hearts = fresh.red_potion_hearts;
                s.blue_potion_hearts = fresh.blue_potion_hearts;
                s.bottled_fairy_hearts = fresh.bottled_fairy_hearts;
                s.disable_heart_drops = fresh.disable_heart_drops;
                s.disable_rupee_drops = fresh.disable_rupee_drops;
                s.disable_fairy_drops = fresh.disable_fairy_drops;
                s.disable_magic_drops = fresh.disable_magic_drops;
                s.disable_ammo_pickups = fresh.disable_ammo_pickups;
                s.double_prices = fresh.double_prices;
                s.price_multiplier = fresh.price_multiplier;
                s.lose_rupees_on_death = fresh.lose_rupees_on_death;
                s.world_ends_on_death = fresh.world_ends_on_death;
                s.advance_six_hours_on_death = fresh.advance_six_hours_on_death;
                s.fast_time = fresh.fast_time;
            });
        },
        true);

    page.Group("Restoration");
    page.Toggle("Bombers don't approach", "Stops Bombers running up to offer rumors.",
                [](Settings& s) -> bool& { return s.disable_bomber_approach; });
    page.Toggle("Activate owls with a sword",
                "Strike an owl statue with a sword or Deku Stick to activate it.",
                [](Settings& s) -> bool& { return s.sword_activate_owls; });
    page.Toggle("Classic Song of Double Time",
                "Asks Yes/No to advance to the next dawn or night instead of choosing an hour.",
                [](Settings& s) -> bool& { return s.classic_double_time; });
    page.Toggle("Classic saving", "Saves automatically when the Song of Time starts a new cycle.",
                [](Settings& s) -> bool& { return s.classic_saving; });

    page.Group("Quality of life");
    page.Toggle("Disable low-heart beeping", "",
                [](Settings& s) -> bool& { return s.disable_low_health_beep; });
    page.Toggle("Disable Tatl reminders", "Alarms you set in the notebook still appear.",
                [](Settings& s) -> bool& { return s.disable_tatl_reminders; });

    page.Group("Controls");
    page.Toggle("Stick-click controls",
                "ZL/ZR use items I and II, R3 is first person, L3 hides the minimap.",
                [](Settings& s) -> bool& { return s.stick_click_controls; });
    page.Toggle("Hide item menu prompts", "Hides the button hints on Items, Masks and Gear.",
                [](Settings& s) -> bool& { return s.player_hud.hide_menu_prompts; });
    page.Toggle("Single-screen instructions",
                "Rewrites in-game instructions for the chosen controls and one screen.",
                [](Settings& s) -> bool& { return s.single_screen_text; });

    page.Group("Audio");
    page.Choice(
        "Audio mode", "Accurate HLE applies accurate decoding and resampling to all audio.",
        kAudioModes, [](const Settings& s) { return s.hle_audio_accuracy == 2 ? 1 : 0; },
        [](Settings& s, int i) { s.hle_audio_accuracy = i + 1; });
    page.Toggle("Mute music", "Keeps sound effects, jingles and playable songs.",
                [](Settings& s) -> bool& { return s.mute_music; });

    page.Group("Maintenance");
    page.Action("Import translation",
                "Imports a translated romfs copied to the user folder's dekui/translation/romfs.",
                [] { DekUI::ImportTranslation(); });
    {
        SettingEntry& entry = page.Add(
            "Use imported translation", "",
            [] { return BoolText(MM3D::Translation::Requested(DekUI::LocalDir())); },
            [](int dir) {
                const std::string dir_path = DekUI::LocalDir();
                const bool on = dir > 0;
                if (on && !MM3D::Translation::Installed(dir_path)) {
                    VideoCore::PostOverlayToast("Import a translation first");
                } else if (!MM3D::Translation::SetEnabled(dir_path, on)) {
                    VideoCore::PostOverlayToast("Could not change the translation setting");
                }
            },
            EntryFlag::Restart);
        entry.boolean = [] { return MM3D::Translation::Requested(DekUI::LocalDir()); };
    }
    page.Action(
        "Reset shader cache", "Clears this game's shader caches the next time it starts.",
        [] {
            const QString error =
                MM3D::ShaderCacheReset::Request(QString::fromStdString(DekUI::LocalDir()));
            VideoCore::PostOverlayToast(error.isEmpty()
                                            ? "Shader cache will reset when the game restarts"
                                            : error.toStdString());
        },
        true, EntryFlag::Restart);
}

void BuildHud(std::vector<SettingEntry>& out) {
    Page page{out, QuickSection::MM3DHud};

    page.Group("HUD");
    page.Int("Overall HUD scale", "Each step changes size by 5%.",
             [](Settings& s) -> int& { return s.player_hud.overall; }, -10, 10, 1, Signed);
    page.Float("HUD opacity", "Includes the minimap.",
               [](Settings& s) -> float& { return s.player_hud.opacity; }, 0.f, 1.f, .05f,
               Percent);
    page.Toggle("Mirror item button backgrounds", "Hides the original B lettering on X/Y/I/II.",
                [](Settings& s) -> bool& { return s.player_hud.mirror_item_buttons; });
    page.Toggle("Hide minimap", "", [](Settings& s) -> bool& { return s.player_hud.hide_minimap; });
    page.Int("Location banner position", "Moves the location banner vertically.",
             [](Settings& s) -> int& { return s.player_hud.banner_y; }, -240, 240, 2, Signed);
    page.Float("Location banner darkness", "",
               [](Settings& s) -> float& { return s.player_hud.banner_darkness; }, 0.f, 1.f, .05f,
               Percent);
    page.Action(
        "Reset HUD layout", "Restores the default size, spacing and positions.",
        [] {
            PlayerMenu::Apply([](Settings& s) {
                Hud::ResetPlayer(s.player_hud);
                s.minimap_opacity = Hud::DefaultMinimapOpacity(s.player_hud);
            });
        },
        true);

    page.Group("Padding");
    page.Int("Top padding", "Positive moves the upper HUD down.",
             [](Settings& s) -> int& { return s.player_hud.top; }, -Hud::VerticalPaddingLimit,
             Hud::VerticalPaddingLimit, 1, Signed);
    page.Int("Bottom padding", "Positive moves the lower HUD up.",
             [](Settings& s) -> int& { return s.player_hud.bottom; }, -Hud::VerticalPaddingLimit,
             Hud::VerticalPaddingLimit, 1, Signed);
    page.Int("Left padding", "Positive moves the left-side HUD inward.",
             [](Settings& s) -> int& { return s.player_hud.left; }, -Hud::SidePaddingLimit,
             Hud::SidePaddingLimit, 2, Signed);
    page.Int("Right padding", "Positive moves the right-side HUD inward.",
             [](Settings& s) -> int& { return s.player_hud.right; }, -Hud::SidePaddingLimit,
             Hud::SidePaddingLimit, 2, Signed);

    // Element values are stored absolute but shown relative to the layout's default, like the
    // DekUI panel did, so 0 always means "where it started".
    using Member = std::array<int, Hud::Count> Hud::Options::*;
    const auto relative = [&page](const char* label, std::size_t i, Member member, int limit,
                                  int step) {
        page.Add(
            label, "",
            [i, member] {
                return Signed(Read<int>([&](const Settings& s) {
                    return (s.player_hud.*member)[i] - (HudDefaults(s).*member)[i];
                }));
            },
            [i, member, limit, step](int dir) {
                PlayerMenu::Apply([=](Settings& s) {
                    int& value = (s.player_hud.*member)[i];
                    value = std::clamp(value + dir * step, -limit, limit);
                });
            });
    };
    for (std::size_t i = 0; i < Hud::Count; ++i) {
        page.Group(Hud::Labels[i]);
        relative("Scale", i, &Hud::Options::elements, 10, 1);
        relative("X position", i, &Hud::Options::x, 400, 2);
        relative("Y position", i, &Hud::Options::y, 240, 2);
        if (i == Hud::Hearts) {
            page.Add(
                "Heart spacing", "Each step changes spacing by 0.5%.",
                [] {
                    return Signed(Read<int>([](const Settings& s) {
                        return s.player_hud.heart_spacing - HudDefaults(s).heart_spacing;
                    }));
                },
                [](int dir) {
                    PlayerMenu::Apply([dir](Settings& s) {
                        s.player_hud.heart_spacing =
                            std::clamp(s.player_hud.heart_spacing + dir, -Hud::HeartSpacingLimit,
                                       Hud::HeartSpacingLimit);
                    });
                });
        }
        if (i == Hud::Magic) {
            page.Add(
                "Width", "1.00x is the default width.",
                [] {
                    return fmt::format("{:.2f}x", Read<float>([](const Settings& s) {
                                           return s.player_hud.magic_width /
                                                  HudDefaults(s).magic_width;
                                       }));
                },
                [](int dir) {
                    PlayerMenu::Apply([dir](Settings& s) {
                        const float base = HudDefaults(s).magic_width;
                        const float ratio =
                            std::round(s.player_hud.magic_width / base / .05f + dir) * .05f;
                        s.player_hud.magic_width = std::clamp(ratio * base, .5f, 3.f);
                    });
                });
            page.Add(
                "Height", "Each step is 5% of the default height.",
                [] {
                    return Signed(Read<int>([](const Settings& s) {
                        return s.player_hud.magic_height_steps - HudDefaults(s).magic_height_steps;
                    }));
                },
                [](int dir) {
                    PlayerMenu::Apply([dir](Settings& s) {
                        s.player_hud.magic_height_steps =
                            std::clamp(s.player_hud.magic_height_steps + dir, -10, 10);
                    });
                });
        }
        if (i == Hud::Minimap) {
            page.Float("Opacity", "Combines with the overall HUD opacity.",
                       [](Settings& s) -> float& { return s.minimap_opacity; }, 0.f, 1.f, .05f,
                       Percent);
        }
        page.Action(
            "Reset element", "",
            [i] {
                PlayerMenu::Apply([i](Settings& s) {
                    auto& hud = s.player_hud;
                    const Hud::Options defaults = HudDefaults(s);
                    hud.elements[i] = defaults.elements[i];
                    hud.x[i] = defaults.x[i];
                    hud.y[i] = defaults.y[i];
                    if (i == Hud::Buttons) {
                        hud.button_x = {};
                        hud.button_y = {};
                    }
                    if (i == Hud::Hearts) {
                        hud.heart_spacing = defaults.heart_spacing;
                    }
                    if (i == Hud::Magic) {
                        hud.magic_height_steps = defaults.magic_height_steps;
                        hud.magic_width = defaults.magic_width;
                    }
                    if (i == Hud::Minimap) {
                        s.minimap_opacity = Hud::DefaultMinimapOpacity(hud);
                    }
                });
            },
            true);
    }

    page.Group("Individual buttons");
    for (unsigned b = 0; b < Hud::ButtonLabels.size(); ++b) {
        for (const bool vertical : {false, true}) {
            const int limit = vertical ? 240 : 400;
            page.Add(
                Keep(fmt::format("{} button {} position", Hud::ButtonLabels[b],
                                 vertical ? "Y" : "X")),
                "",
                [b, vertical] {
                    return Signed(Read<int>([=](const Settings& s) {
                        const auto slot = MM3D::StickControls::ItemLayoutIndex(b, 2);
                        return vertical ? s.player_hud.button_y[slot] : s.player_hud.button_x[slot];
                    }));
                },
                [b, vertical, limit](int dir) {
                    PlayerMenu::Apply([=](Settings& s) {
                        const auto slot = MM3D::StickControls::ItemLayoutIndex(b, 2);
                        int& value = vertical ? s.player_hud.button_y[slot] : s.player_hud.button_x[slot];
                        value = std::clamp(value + dir * 2, -limit, limit);
                    });
                });
        }
    }
}

} // namespace

void BuildDekUI(std::vector<SettingEntry>& out) {
    BuildGame(out);
    BuildHud(out);
}

} // namespace SwitchFrontend
