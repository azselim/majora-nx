// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <functional>
#include <vector>
#include "mm3d/settings.h"

// Lets a frontend's own settings menu edit the player's DekUI settings. The overlay owns the
// settings on the presentation thread; edits are applied to a published copy right away, so the
// menu reads back what it just set, and replayed on the overlay's copy at its next frame.
namespace MM3D::PlayerMenu {
using Edit = std::function<void(Settings&)>;

// True while an overlay has published settings for the running game.
bool Available();
// Calls `read` with the published settings. Does nothing when unavailable.
void Read(const std::function<void(const Settings&)>& read);
void Apply(const Edit& edit);

// Overlay side.
void Publish(const Settings& settings);
void Withdraw();
std::vector<Edit> TakeQueued();
} // namespace MM3D::PlayerMenu
