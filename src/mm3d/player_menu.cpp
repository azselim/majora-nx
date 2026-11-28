// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include <mutex>
#include <optional>
#include <utility>
#include "mm3d/player_menu.h"

namespace MM3D::PlayerMenu {
namespace {
std::mutex mutex;
std::optional<Settings> published;
std::vector<Edit> queued;
} // namespace

bool Available() {
    std::scoped_lock lock{mutex};
    return published.has_value();
}

void Read(const std::function<void(const Settings&)>& read) {
    std::scoped_lock lock{mutex};
    if (published) read(*published);
}

void Apply(const Edit& edit) {
    std::scoped_lock lock{mutex};
    if (!published) return;
    edit(*published);
    queued.push_back(edit);
}

void Publish(const Settings& settings) {
    std::scoped_lock lock{mutex};
    published = settings;
}

void Withdraw() {
    std::scoped_lock lock{mutex};
    published.reset();
    queued.clear();
}

std::vector<Edit> TakeQueued() {
    std::scoped_lock lock{mutex};
    return std::exchange(queued, {});
}
} // namespace MM3D::PlayerMenu
