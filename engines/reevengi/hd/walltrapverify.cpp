/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyWallTrap(){
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 return verifyYawnWallTrap();
}
} }
