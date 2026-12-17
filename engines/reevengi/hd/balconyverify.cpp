/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyBalconyEncounter() {
	if (_stage!=2 || _room!=3 || !_progress.inventory.count(96) || !_progress.inventory.count(2) || _progress.campaign.get(1,337) || _progress.campaign.get(3,215)) {
		_status="Balcony replay requires an unused owned whistle and knife at the original terrace"; return false;
	}
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32(); initGraphics(kSceneWidth, screenHeight(_wide),&format);
	if(!_sound->verifyOutdoorAudio(_status))return false;
	const ProgressState original=_progress; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw; const uint cut=_cameraIndex;
	const auto fail=[&](const char *message) { _status=message; warning("HD balcony replay: %s",message); return false; };
	const auto finish=[&](bool accept) { for (uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
	const auto capture=[&](const char *name)->bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==96) _inventorySelection=i;
	_inventoryOpen=true; _playerPosition.x()+=10000; useInventoryItem(); _playerPosition=position;
	if (!_inventoryOpen || !_enemies.actors.empty() || _progress.campaign.get(1,337)) return fail("Whistle triggered outside its authored feet region");
	const Common::Path game=ConfMan.getPath("path"); ConfMan.setPath("path",game.join("missing-dog-resource-fixture"));
	useInventoryItem(); ConfMan.setPath("path",game);
	if (!_inventoryOpen || !_enemies.actors.empty() || _progress.campaign.get(1,337) || memcmp(&random,&_campaignRandom,sizeof(random))) return fail("Failed dog loading published encounter state");
	useInventoryItem();
	if (_inventoryOpen || !_progress.campaign.get(1,337) || _progress.inventory.count(96)!=1 || _enemies.actors.size()!=2 || _whistleClock!=0)
		return fail("Normal whistle use did not create its two original dogs");
	if (_enemies.actors[0].persistentId!=395 || _enemies.actors[1].persistentId!=398 ||
	    _enemies.models[_enemies.actors[0].model].name!="em002" || _enemies.models[_enemies.actors[1].model].name!="em00" ||
	    _enemies.actors[0].dog.playback!=1.0499999523162842f || _enemies.actors[0].health<900 || _enemies.actors[0].health>1300)
		return fail("Summoned dog identity, model, speed or health differs from original configuration0");
	const RoomEvent &exit=_events[18];
	if (_events[0].enabled || _events[1].enabled || !exit.enabled || exit.areaType!=18 || exit.number!=2 || _events[8].enabled)
		return fail("Whistle area transfer overwrote callback metadata or failed to disable reuse");
	const CampaignRandom accepted=_campaignRandom; _inventoryOpen=true; useInventoryItem();
	if (_enemies.actors.size()!=2 || memcmp(&accepted,&_campaignRandom,sizeof(accepted))) return fail("Repeated whistle duplicated dogs or consumed RNG");
	const float clock=_whistleClock,frame=_enemies.actors[0].frame;
	if (updateEnemies(100) || _whistleClock!=clock || _enemies.actors[0].frame!=frame) return fail("Inventory did not freeze whistle and dog clocks");
	_inventoryOpen=false; _focusPaused=true; const bool focused=updateEnemies(100); _focusPaused=false;
	if (focused || _whistleClock!=clock) return fail("Focus loss advanced the whistle encounter");
	const Math::Vector3d start=_enemies.actors[0].position;
	for (uint i=0;i<160;++i) { updatePlayer(100); updateEnemies(100); }
	if (_whistleClock>=0 || !_enemies.actors[0].dog.released || (_enemies.actors[0].position-start).length()<1)
		return fail("Source whistle release and live dog root movement could not advance");
	debug("HD balcony live movement: collar dog %.3f units, state%u/%u motion%u frame%.3f; second state%u/%u",(_enemies.actors[0].position-start).length(),_enemies.actors[0].controller,_enemies.actors[0].dog.substate,_enemies.actors[0].motion,_enemies.actors[0].frame,_enemies.actors[1].controller,_enemies.actors[1].dog.substate);
	if (!capture("balcony-dogs-summoned.png")) return false;
	// Isolate the rendered dogs from the hero and background. The source
	// walking camera at the entry door need not frame their distant spawns.
	uint witnessCut=_cameraIndex,witnessPixels=0;
	for (uint view=0;view<_cameras.size();++view) {
		if (!loadBackground(view)) return false;
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawEnemies(screen,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,ActorFlash());
		uint pixels=0;
		for (int y=0;y<screen.h;++y) for (int x=0;x<screen.w;++x) if (READ_UINT32(screen.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y))) ++pixels;
		if (pixels>witnessPixels) { witnessPixels=pixels; witnessCut=view; }
		screen.free();
	}
	if (witnessPixels<30 || !loadBackground(witnessCut)) return fail("Original dog bodies are not visible in any room camera");
	if (ConfMan.hasKey("hd_transition_capture")) {
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawEnemies(screen,RoomProjection(_cameras[witnessCut], kSceneWidth, kSceneHeight),depth,ActorFlash());
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("balcony-dog-body-witness.png")).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); if (!ok) return false;
	}
	debug("HD balcony body witness: original cut%u, %u changing enemy pixels; no hero or UI",witnessCut,witnessPixels);

	if(!verifyLiveDogCombat())return false;
	// Controlled ordinary graze, outside the original rear-capture angle.
	// Keep other actors out of this contact fixture; normal use still updates all.
	for (uint actor=1;actor<_enemies.actors.size();++actor) _enemies.actors[actor].frozen=true;
	const EnemyActor beforeGraze=_enemies.actors[0]; bool contact=false;
	for (uint angle=0;angle<16 && !contact;++angle) {
		EnemyActor &probe=_enemies.actors[0]; probe=beforeGraze;
		probe.yaw=angle*float(M_PI/8); probe.controller=7; probe.motion=8; probe.frame=9; probe.secondaryWeight=0; probe.mirrored=false;
		probe.dog.substate=0; probe.dog.entered=true; probe.dog.contactDone=false;
		Math::Vector3d feet=probe.position+Math::Vector3d(sinf(probe.yaw)*60,0,cosf(probe.yaw)*60); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),probe.position.y(),40,40,floor)) continue;
		feet.y()=floor; uint reaction;
		if (!poseEnemy(_enemies.models[probe.model],probe,_status) || !dogGrazeContact(_enemies.models[probe.model],probe,feet,probe.yaw,reaction)) continue;
		_playerPosition=feet; _playerYaw=probe.yaw; _playerDamage=PlayerDamageState(); _motionIndex=0; _motionFrame=0;
		if (!updatePose()) return false;
		contact=true;
	}
	if (!contact) return fail("No original floor/posed-joint contact for the ordinary dog graze");
	const uint grazeHp=_progress.health;
	if (!updateEnemies(33) || !_dogGraze.pending || _progress.health!=grazeHp) return fail("Dog frame9 contact did not queue its80-HP graze");
	ProgressState refusedSave;
	if (writeProgress(_progress,"hd-pending-dog-hit-verification",refusedSave)) return fail("A pending dog hit was saved without its packet");
	_inventoryOpen=true; const bool menuHit=updatePlayer(100); _inventoryOpen=false;
	_focusPaused=true; const bool focusHit=updatePlayer(100); _focusPaused=false;
	if (menuHit || focusHit || !_dogGraze.pending || _progress.health!=grazeHp) return fail("Queued dog hit advanced through modal/focus pause");
	const uint painBefore=_sound->playerCombatSoundsPlayed();
	if (!updatePlayer(33) || _dogGraze.pending || _progress.health!=grazeHp-80 || _playerDamage.reaction!=1 ||
	    !capture("balcony-player-graze.png")) return fail("Queued dog graze did not apply80 and the source front reaction");
	if(_sound->playerCombatSoundsPlayed()!=painBefore+1)return fail("Accepted dog graze did not play Chris pain once");
	for (uint i=0;i<100 && _playerDamage.reaction>=0;++i) updatePlayer(100);
	if (_playerDamage.reaction>=0) return fail("Ordinary dog graze reaction did not recover");
	_enemies.actors[0]=beforeGraze;
	// A controlled weapon stance holds pursuit while exercising real knife
	// frame8 queries and the installed body's hit/fall animations. No HP edit.
	if (!_progress.equipWeapon(2)) return false;
	EnemyActor &dog=_enemies.actors[0];
	bool stance=false;
	for (uint angle=0;angle<16 && !stance;++angle) {
		const float heading=angle*float(M_PI/8); Math::Vector3d feet=dog.position-Math::Vector3d(sinf(heading)*65,0,cosf(heading)*65); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),dog.position.y(),40,40,floor)) continue;
		feet.y()=floor; _playerPosition=feet; _playerYaw=heading; stance=true;
	}
	if (!stance) return fail("No original floor for the controlled knife stance");
	_playerDamage=PlayerDamageState(); _knife=KnifeState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _knifeInput.attack=true; _knifeInput.height=2;
	uint hits=0,previous=dog.health;
	for (uint i=0;i<1600 && dog.health;++i) {
		updatePlayer(100);
		if (dog.health!=previous) { ++hits; previous=dog.health; }
		if (dog.combatPhase) updateEnemies(100);
	}
	if (dog.health || !_progress.campaign.get(2,395) || !hits) return fail("Real low knife queries did not defeat the original collar dog");
	_knifeInput=KnifeInput(); _knife=KnifeState();
	for (uint i=0;i<150 && dog.combatPhase!=3;++i) updateEnemies(100);
	if (dog.combatPhase!=3 || !_progress.campaign.get(1,112) || !_progress.campaign.get(1,114) || !_progress.collarDrop.present ||
	    _progress.campaign.get(3,215) || _progress.inventory.count(24)) return fail("Collar dog death did not release an uncollected world Collar");
	const CollarDrop drop=_progress.collarDrop;
	const char *prefix="hd-balcony-drop-verification";
	if (!saveProgress(prefix) || !loadProgress(prefix) || (_progress.collarDrop.position-drop.position).length()>0.001f ||
	    _progress.collarDrop.yaw!=drop.yaw || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=398)
		return fail("Dog death and dynamic Collar pose were lost or respawned on disk restoration");
	_playerPosition=drop.position; _playerPosition.y()-=5; _playerYaw=drop.yaw;
	if (_automaticCamera && !loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex))) return false;
	if (!capture("balcony-collar-released.png")) return false;
	const Inventory bag=_progress.inventory; while (_progress.inventory.add(34)) {}
	interact(); finish(true);
	if (_progress.campaign.get(3,215) || _progress.inventory.count(24)) return fail("Full inventory lost the released Collar");
	_progress.inventory=bag;
	interact(); finish(false);
	if (_progress.campaign.get(3,215)) return fail("Cancelled Collar pickup set collection flag");
	interact(); finish(true);
	if (!_progress.campaign.get(3,215) || _progress.inventory.count(24)!=1 || !saveProgress(prefix) || !loadProgress(prefix) ||
	    !_progress.campaign.get(3,215) || _progress.inventory.count(24)!=1 || pickupAvailable(_pickups[0],_progress))
		return fail("Actual released Collar pickup or collected disk persistence failed");
	// Continue with this actually collected Collar, preserving the original
	// acquisition/drop flags through both examination transformations.
	_inventoryOpen=true;
	for (uint slot=0;slot<_progress.inventory.capacity;++slot) if (_progress.inventory.slots[slot].item==24) _inventorySelection=slot;
	openItemExamination(); examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_itemTransform!=24) return fail("Actual acquired Collar did not start its button animation");
	for (uint step=0;step<50 && _itemTransform;++step) updateItemTransform(100);
	if (_progress.inventory.count(24) || _progress.inventory.count(23)!=1) return fail("Acquired Collar did not produce its Coin");
	for (uint step=0;step<6;++step) examinationKey(Common::KEYCODE_RIGHT);
	examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_itemTransform!=23) return fail("Actual Coin back did not start unfolding");
	for (uint step=0;step<20 && _itemTransform;++step) updateItemTransform(100);
	if (_progress.inventory.count(23) || _progress.inventory.count(29)!=1 || !_progress.campaign.get(3,215) || !_progress.collarDrop.present ||
	    !capture("balcony-earned-imitation-key.png")) return fail("Earned Coin transformation lost ownership, acquisition or world-drop state");
	_inventoryOpen=false; _examineOpen=false;
	if (!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(29)!=1 || pickupAvailable(_pickups[0],_progress)) return fail("Earned Imitation save respawned its Collar or lost the key");
	if (!verifyArmorGameplay(true)) return false;
	// Isolated firearm ownership fixture; acquisition is already covered by
	// the separate hall-return replay. All reserve/loaded state is restored.
	if (_enemies.actors.size()!=1 || !_progress.inventory.addHandgun(15) || !_progress.equipWeapon(3)) return fail("Cannot prepare the isolated dog firearm fixture");
	EnemyActor &second=_enemies.actors[0]; second.frozen=false; bool gunStance=false;
	for (uint angle=0;angle<16 && !gunStance;++angle) {
		const float heading=angle*float(M_PI/8); Math::Vector3d feet=second.position-Math::Vector3d(sinf(heading)*140,0,cosf(heading)*140); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),second.position.y(),40,40,floor)) continue;
		feet.y()=floor;
		KnifeTarget target; Common::Array<KnifeTarget> candidates; Common::Array<uint> selected;
		if (!dogWeaponTarget(_enemies.models[second.model],second,target)) continue;
		target.actor=0; candidates.push_back(target);
		if (!selectHandgunTargets(2,feet,heading,feet+Math::Vector3d(0,100,0),_collisionMesh,candidates,selected) || selected.empty()) continue;
		_playerPosition=feet; _playerYaw=heading; gunStance=true;
	}
	if (!gunStance) return fail("No original floor for the controlled firearm stance");
	_handgun=HandgunState(); _knife=KnifeState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _knifeInput.attack=true; _knifeInput.height=1;
	_playerDamage=PlayerDamageState();
	const uint secondHealth=second.health;
	for (uint step=0;step<1600 && second.health && _progress.handgunRounds();++step) {
		updatePlayer(100); if (second.combatPhase) updateEnemies(100);
	}
	const uint spent=15-_progress.handgunRounds();
	if (second.health || !_progress.campaign.get(2,398) || !spent || spent!=(secondHealth+199)/200 || !capture("balcony-handgun-contact.png")) { warning("HD dog firearm detail: HP%u/%u spent%u, player(%.2f %.2f %.2f) yaw%.3f, dog(%.2f %.2f %.2f) phase%u; %s",second.health,secondHealth,spent,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_playerYaw,second.position.x(),second.position.y(),second.position.z(),second.combatPhase,_status.c_str()); return fail("Actual low-aim firearm controller did not conserve rounds while defeating the second dog"); }
	_knifeInput=KnifeInput(); _handgun=HandgunState();
	debug("HD balcony firearm: %u actual shots, original em00 HP%u,200 per shot; ownership fixture restored with the campaign",spent,secondHealth);
	for (const char *suffix:{"-a.sav","-b.sav"}) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	_progress=original;
	if (!loadRoom(2,3,&position,cut,yaw,&original)) return false;
	_campaignRandom=random;
	debug("HD balcony encounter: PASS: owned whistle (full replay acquires via original route), feet region and failed-asset refusal, EMS9/12 and source395/398, retained whistle, source area transfers, modal/focus clocks, live source motion/root, queued80-HP non-latching graze/reaction/pause, controlled real knife (%u hits) through dog death and real low-aim handgun/round conservation, dynamic world Collar/AEV0, no collection before pickup, full/cancel refusal, original24/215 pickup -> animated Coin -> earned Imitation29 and pre/post disk persistence; source campaign restored; paired dog attacks and full retail AI remain incomplete",hits);
	return true;
}
} // namespace HD
} // namespace Reevengi
