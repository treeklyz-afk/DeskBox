#pragma once

#include "app_state.h"

namespace deskbox::ui {

void RenderBootSplash(AppState& state);
void RenderDesktopsTab(AppState& state, float contentHeight);
void RenderPackagesTab(AppState& state, float contentHeight);
void RenderExeManagerTab(AppState& state, float contentHeight);
void RenderControlsLogsTab(AppState& state, float contentHeight);
void RenderLiveDesktop(AppState& state);
void RenderBottomNav(AppState& state, float navHeight);

} // namespace deskbox::ui
