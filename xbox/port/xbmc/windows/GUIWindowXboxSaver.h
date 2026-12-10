// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "guilib/GUIWindow.h"
#include "guilib/Texture.h"
#include "savers/Effect.h"

class CGUIWindowXboxSaver final : public CGUIWindow
{
public:
  CGUIWindowXboxSaver();
  bool OnMessage(CGUIMessage& message) override;
  void OnInitWindow() override;
  void OnDeinitWindow(int nextWindow) override;
  void Process(unsigned int now, CDirtyRegionList& dirty) override;
  void Render() override;

private:
  std::unique_ptr<XboxSavers::Effect> m_effect;
  std::unique_ptr<CTexture> m_texture;
  unsigned int m_lastFrame{};
};
