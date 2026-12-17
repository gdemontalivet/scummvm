/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_GAMEOVER_H
#define REEVENGI_HD_GAMEOVER_H
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/timeline.h"
#include "common/path.h"
#include "graphics/surface.h"
namespace Reevengi { namespace HD {
struct GameOverArt {
	SceneTimeline timeline;
	SceneTexture title;
	Common::Array<SceneTexture> blood;
	uint first=0,loop=0,titleStart=0,flashTrack=0,bloodRows=0;
};
struct GameOverState {
	bool active=false;
	uint32 milliseconds=0;
};
// Installed standard death scene. Original effect textures and SDL scheduling;
// E2D particle transforms and the dedicated death camera remain approximate.
bool loadGameOverArt(const Common::Path &game,GameOverArt &art,Common::String &error);
void drawGameOver(Graphics::Surface &screen,const GameOverArt &art,float frame);
} }
#endif
