/* ScummVM - Graphic Adventure Engine
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef REEVENGI_HD_ENGINE_H
#define REEVENGI_HD_ENGINE_H

#include "engines/engine.h"
#include "common/file.h"
#include "common/keyboard.h"
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/timing.h"
#include "engines/reevengi/hd/camera.h"
#include "engines/reevengi/hd/cabinledge.h"
#include "engines/reevengi/hd/cabinencounter.h"
#include "engines/reevengi/hd/cabinnativelife.h"
#include "engines/reevengi/hd/gamecontrol.h"
#include "engines/reevengi/hd/nativeexecution.h"
#include "engines/reevengi/hd/actordeltalist.h"
#include "engines/reevengi/hd/crowroute.h"
#include "engines/reevengi/hd/lisanativeplayer.h"
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/modeluniform.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/gameplay.h"
#include "graphics/surface.h"
#include "video/avi_decoder.h"
#include "engines/reevengi/hd/font.h"
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/lighting.h"
#include "engines/reevengi/hd/items.h"
#include "engines/reevengi/hd/piano.h"
#include "engines/reevengi/hd/diningclock.h"
#include "engines/reevengi/hd/diningstatue.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/roomwater.h"
#include "engines/reevengi/hd/hallfloor.h"
#include "engines/reevengi/hd/gamepad.h"
#include "engines/reevengi/hd/gameover.h"
#include "engines/reevengi/hd/ambience.h"
#include "engines/reevengi/hd/itembox.h"
#include "engines/reevengi/hd/kitchen.h"
#include "engines/reevengi/hd/fuelsupplymodel.h"
#include "engines/reevengi/hd/corpsefire.h"
#include "engines/reevengi/hd/shotgun.h"
#include "engines/reevengi/hd/fireplace.h"
#include "engines/reevengi/hd/bathroom.h"
#include "engines/reevengi/hd/greenhouse.h"
#include "engines/reevengi/hd/tiger.h"
#include "engines/reevengi/hd/windgate.h"
#include "engines/reevengi/hd/cresttombs.h"
#include "engines/reevengi/hd/specimenmodel.h"
#include "engines/reevengi/hd/specimen.h"
#include "engines/reevengi/hd/filereferences.h"
#include "engines/reevengi/hd/specimenbeerelease.h"
#include "engines/reevengi/hd/beescene.h"
#include "engines/reevengi/hd/yawnscene.h"
#include "engines/reevengi/hd/gallery.h"
#include "engines/reevengi/hd/armory.h"
#include "engines/reevengi/hd/staticrender.h"
#include "engines/reevengi/hd/map.h"
#include "engines/reevengi/hd/pickupglint.h"
#include "engines/reevengi/hd/inventorypulse.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/crow.h"
#include "engines/reevengi/hd/combat.h"
#include "engines/reevengi/hd/capture.h"
#include "engines/reevengi/hd/weapon.h"
#include "engines/reevengi/hd/handgun.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/customroom.h"
#include "engines/reevengi/hd/doortransition.h"
#include "engines/reevengi/hd/graveyard.h"
#include "engines/reevengi/hd/artroom.h"
#include "engines/reevengi/hd/keeper.h"
#include "engines/reevengi/hd/corridor.h"
#include "engines/reevengi/hd/armor.h"
#include "engines/reevengi/hd/richard.h"
#include "engines/reevengi/hd/darkroom.h"
#include "engines/reevengi/hd/hallwindowroom.h"
#include "engines/reevengi/hd/roofedpassage.h"

namespace Reevengi {
namespace HD {

class RoomProjection;
struct CinematicChoice;
struct ScriptedPlayerState;
class CabinNativeOwner;
class PoolNativeOwner;
class ResidenceBathOwner;
class ResidenceBookcase;
class ResidenceShelfOwner;
class Residence400Owner;
class Residence40dOwner;
class ResidenceBeesOwner;
class ResidenceAquaOwner;
class ResidencePlantOwner;
class MansionReturnOwner;
class UndergroundCavesOwner;
class LaboratoryOwner;
class HeliportEndingOwner;
class NativePlayerPush;
struct MovablePushPlayer;
struct PlayerPushAnchorTarget;
class NativeEnemyBody;
struct NativeEnemyBodyView;
class LisaNativeActor;class LisaNativeChild;
struct LisaNativeResources;
struct CabinChildActorView;
struct LisaPairActor;

class ProbeEngine : public Engine {
 friend class NativePlayerPush;
 bool clearResidenceBookcases();
 void drawResidenceBookcases(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
 bool verifyResidenceBookcaseModels();
 bool verifyResidenceBookcaseFrameOrder();
 bool residenceBookPlayerBody(LisaPairActor&);
 bool residenceBookPlayerBone(uint16,bool&,Math::Vector3d&);
 bool prepareResidenceBookcasePlayer();
 bool resolveResidenceBookcasePlayer(bool &changed);
 bool resolveResidenceBookcaseBodies(ResidenceBookcase&);
 bool residenceBookcaseEnemyContacts(ResidenceBookcase&,uint32,bool&);
 bool verifyNativeEnemyBodies();
 bool publishNativePlayerNormalWorld();
 bool requestNativePlayerPushYaw(float delta);
 bool applyNativePlayerPushYaw();
public:
	explicit ProbeEngine(OSystem *system);
	~ProbeEngine() override;
	Common::Error run() override;
	bool hasFeature(EngineFeature feature) const override;

private:
 friend class ResidenceShelfOwner;
 friend class Residence400Owner;
 friend class Residence40dOwner;
 friend class ResidenceBeesOwner;
 friend class ResidenceAquaOwner;
 friend class ResidencePlantOwner;
 friend class MansionReturnOwner;
 friend class UndergroundCavesOwner;
 friend class LaboratoryOwner;
 friend class HeliportEndingOwner;
 friend uint32 residenceMovablePushInput(const ProbeEngine &);
 friend MovablePushPlayer residenceMovablePushPlayer(const ProbeEngine &);
 friend bool resolveResidencePushTarget(ProbeEngine &,PlayerPushAnchorTarget (&)[3],uint32,uint32,PlayerPushAnchorTarget *&);
 friend bool residencePushTargetYaw(const ProbeEngine &,const PlayerPushAnchorTarget &,float &);
 friend bool residencePushTargetSinCos(ProbeEngine &,float,float &,float &);
 friend bool runResidenceBookcaseController(ProbeEngine &,NativePlayerPush &,ResidenceBookcase &);
 friend bool setupResidenceBee(ProbeEngine &,BeeSceneState &,const EnemyModel &,Common::Array<BeeSceneState> *,uint32,uint32,uint32,const Math::Vector3d &,float,bool);
 friend bool advanceResidenceBeeFrame(ProbeEngine &,BeeSceneState &,const EnemyModel &,Common::Array<BeeSceneState> *,float);
 friend bool assignResidenceBeeMotion(ProbeEngine &,BeeSceneState &,const EnemyModel &,Common::Array<BeeSceneState> *,uint,uint,uint,float);
 Common::SharedPtr<ResidenceShelfOwner> _residenceShelf;
 Common::SharedPtr<Residence400Owner> _residenceEntrance;
 Common::SharedPtr<Residence40dOwner> _residenceBridge;
 Common::SharedPtr<ResidenceBeesOwner> _residenceBees;
 Common::SharedPtr<ResidenceAquaOwner> _residenceAqua;
 Common::SharedPtr<ResidencePlantOwner> _residencePlant;
 Common::SharedPtr<MansionReturnOwner> _mansionReturn;
 Common::SharedPtr<UndergroundCavesOwner> _undergroundCaves;
 Common::SharedPtr<LaboratoryOwner> _laboratory;
 Common::SharedPtr<HeliportEndingOwner> _heliportEnding;
 bool residenceShelfBusy()const;
 bool residencePushOwnerBusy()const;
 bool residenceBeesBusy()const;
 bool campaignOwnersDialogChoice()const;
 bool residenceBeesCaptured()const;
 bool residenceShelfUnsafe()const;
 bool interactResidenceShelf();
 bool interactResidenceRooms();
 bool beforeResidenceShelfPlayer(uint32);
 bool afterResidenceShelfPlayer(uint32);
 bool updateResidenceShelf(uint32);
 bool readResidenceReport(uint);
 bool residenceShelfDialog(bool);
 bool residenceRoomsDialog(bool);
 bool useResidenceRoomsItem(uint);
 bool residenceRoomsKey(Common::KeyCode,bool,bool);
 void drawResidenceRooms(Graphics::Surface &,const RoomProjection &,Common::Array<float> &,const ActorFlash &);
 void drawResidenceOverlay(Graphics::Surface &)const;
 void collectResidenceBeeTargets(Common::Array<KnifeTarget> &,uint)const;
 bool hitResidenceBeeTarget(uint,uint);
 friend class NativeEnemyBody;
 bool clearNativeEnemyBodies();
 bool bindNativeEnemyBodies();
 bool validateNativeEnemyBodies();
 bool nativeEnemyBody(const CabinNativeLifeBinding&,NativeEnemyBodyView&);
 bool queryNativeEnemySegment(const Math::Vector3d&,const Math::Vector3d&,uint32,bool&,Math::Vector3d&);
 friend class LisaNativeChild;
 friend class LisaNativeActor;
 friend class NativeActorPostHost;
 friend class LisaNativeChain;
 friend class LisaNativeLeg1570;
 // One source serial/registry for native source actors, retained across rooms.
 GameControlWords _nativeControl;
 CabinNativeSerial _nativeActorSerial;
 CabinNativeLifeRegistry _nativeActorLives;
 Common::Array<Common::SharedPtr<NativeEnemyBody> > _nativeEnemyBodies;
 Common::SharedPtr<ResidenceBookcase> _residenceBookcases[3];
 NativeExecution _nativeExecution{64,64};
 friend class ResidenceBathOwner;
 Common::SharedPtr<ResidenceBathOwner> _residenceBath;
 bool residenceBathBusy()const;
 bool interactResidenceBath();
 bool updateResidenceBath(uint32 elapsed);
 friend class PoolNativeOwner;
 Common::SharedPtr<PoolNativeOwner> _poolNative;
 bool poolBusy()const;
 bool usePoolCrank(uint item);
 bool interactPool();
 int currentPoolLadder()const;
 int currentPoolPlatform()const;
 const SceneMesh &enemyRoomCollision()const;
 bool verifyPoolTraversal();
 bool verifyResidenceEnvironment();
 bool verifyResidenceHornetAndBridge();
 bool verifyResidenceCampaign();
 bool verifyMansionReturnAndCaves();
 bool verifyLaboratoryAndHeliport();
 bool verifyResidenceControlAccess();
 bool verifyResidenceRoute();
 bool updatePool(uint32 elapsed);
 uint poolSourceCut(uint cut)const;
 void drawPool(Graphics::Surface &,const RoomProjection &,Common::Array<float> &,const ActorFlash &);
 bool verifyPoolGameplay();
 LisaNativePlayer _nativePlayer;
 CrowRouteFilter _nativeRouteManager; //4EF940's actual manager2C/30.
 Common::Array<Common::SharedPtr<LisaNativePlayerReference>> _nativePlayerReferences;
 LisaHitAdmissionManager _nativeHitAdmission;
 bool bindNativePlayer();
 void publishNativePlayerClass(uint32 primary,uint32 action,uint32 phase=0,uint32 parameter=0);
 bool verifyLisaPlayerClass();
 bool verifyLisaRoot();
 bool verifyLisaPost();
 bool verifyLisaRemoval();
 bool publishNativeDeltaList(ActorDeltaList&);
 friend class NativeActorRemovalHost;
 bool removeNativePointer17C8(LisaNativeActor&,uint,Common::String&);
 bool postNativeLisaBody5E2D70(LisaNativeActor&);
 bool removeNativeLisaMain3C(LisaNativeActor&);
 bool removeNativeLisaChild3C(LisaNativeChild&);
 bool removeNativeActorHandle3C(CabinNativeHandle,bool&,Common::String&);
 bool publishRetainedNativeCapture(ActorCaptureFields&);
 bool verifyLisaLink();
 bool resolveNativeCapture(const BeeCaptureIdentity&,ActorCaptureLinkView&);
 bool publishNativeCapture(ActorCaptureFields&,const CabinNativeLife&);
 bool retireNativePlayer();
 bool nativePlayerView(CabinChildActorView&);
 void prepareLisaPlayerMessageFields();
 bool dispatchLisaPlayerMessages(LisaNativeActor&);
 bool lisaMessagesPending()const;
 bool drainLisaPlayerHits(); //Controlled verifier entry to each retained owner's475D50.
 bool verifyLisaAttacks();
 bool verifyLisaTargets();
 bool verifyLisaRouting();
 bool verifyLisaLegs();
 bool verifyLisaChain();
 bool verifyLisaReactions();
 bool verifyLisaMovies();
 Common::SharedPtr<const LisaNativeResources> _lisaResources;
 Common::SharedPtr<LisaNativeActor> _lisaNative[2];
 bool createLisaSourceActor(uint slot,uint pattern,uint local);
 bool verifyLisaConstructor();
 bool createLisaModel(uint slot,const Math::Vector3d&,float yaw,uint motion,uint flags);
 bool updateLisaModels(uint32 elapsed);
 bool lisaModelsPresent()const;
 void clearLisaModels();
 void drawLisaModels(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
 bool verifyLisaNative();
 bool verifyLisaChildren();
 bool verifyYawnRescue();
 bool updateYawnRescue(uint32 elapsed);
 bool beginYawnRescue();
 bool finishYawnRescue();
 bool verifyWallTrap();
 bool verifyYawnWallTrap();
 friend class CabinNativeOwner;
 Common::SharedPtr<CabinNativeOwner> _cabinNative;
 bool cabinRuntimeBusy()const;
 bool cabinControlsLocked()const;
 bool updateCabinRuntime(uint32 elapsed);
 bool verifyCabinNative();
 friend class BeeNativeOwner;
 friend class YawnNativeOwner;
 friend class RoofedPassageNativeOwner;
	Common::SharedPtr<RoofedPassageScene> _roofedPassage;
	bool prepareRoofedPassage(uint stage,uint room,uint cut,const EnemySpawns &spawns,const ProgressState &progress,const Common::Array<GameMessage> &messages,
	 Common::Array<RoomEvent> &events,Common::Array<RoomDoor> &doors,Common::Array<RoomPickup> &pickups,
	 EnemyScene &enemies,CampaignRandom &random,Common::SharedPtr<RoofedPassageScene> &scene,bool restoring);
	bool updateRoofedPassage(uint32 elapsed);
	bool roofedPassageBusy() const;
	bool roofedPassagePlayerVisible() const;
	bool roofedPassagePlayerUpdate() const;
	bool roofedPassageEnemiesVisible() const;
	bool roofedPassageEnemiesUpdate() const;
	bool interactRoofedPassage();
	bool useRoofedPassageItem(uint item);
	void drawRoofedPassage(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	bool verifyRoofedPassage();
	bool verifyRoofedRadio();
	bool verifyCabinPrerequisites();
	bool verifyFileCatalog();
 bool verifyCabinGameplay();
 Common::SharedPtr<CabinEncounter> _cabinEncounter;
 bool updateCabinEncounter(uint32 elapsed);
 bool cabinEncounterCall(const CabinR314Call &,CabinR314Reply &);
 bool createCabinEncounterActor(bool intro);
 bool cabinEncounterBusy()const;
 bool cabinEncounterTarget(KnifeTarget &)const;
 bool hitCabinEncounter(uint kind,const Math::Vector3d &feet);
 bool verifyCabinEncounter();
 bool verifyCabinWalking(bool encounter=false);
 Common::SharedPtr<ScriptedPlayerState> _playerScript;
 bool playerScriptOwned()const;
 bool assignPlayerControlledMotion(uint motion,uint start,uint flags,uint blend);
 bool verifyNativePlayerPush();
 bool verifyNativePlayerFrame();
 bool assignPlayerScript(uint motion,uint start,uint flags,uint blend);
 bool placePlayerScript(const Math::Vector3d &,const Math::Vector3d &);
 bool advancePlayerScript(uint32 elapsed);
 bool releasePlayerScript();
 bool publishPlayerScript(bool worldPublished=false);
 bool playerScriptWorldJoint(int32 animationId,bool previous,Math::Matrix4 &);
 bool showPlayerScriptEquipment(bool visible);
 void drawPlayerScript(Graphics::Surface &,const RoomProjection &,Common::Array<float> &,const ActorFlash &);
 bool verifyPlayerScript();
 CabinLedge _cabinLedge;
 bool cabinLedgeBusy() const {return _cabinLedge.phase!=0;}
 bool interactCabinLedge();
 bool updateCabinLedge(uint32 elapsed);
 bool interactCabinWorldItem(uint pickup);
 bool cabinItemDialog(bool accept);
 void closeCabinMapView();
 uint _cabinMapPhase=0;
 uint _cabinMapItem=0,_cabinMapBit=0,_cabinMapEvent=~0U;
 CampaignFlags _cabinMapBefore;
	friend class HallWindowRuntimeHost;
	HallWindowRoom _hallWindows;
	bool updateHallWindows(uint32 elapsed);
	bool updateHallWindowActor(uint actor,uint32 elapsed);
	bool verifyHallWindows();
	GamepadInput _gamepad;
	bool pollInputEvent(Common::Event &event, bool cinematic = false);
	bool verifyGamepad();
	bool verifySupplyDifficulty();
	bool verifyReturnCombat();
	bool verifyZombieAwareness();
	bool verifyHeadshot();
	bool verifyGameOver();
	bool verifyAmbience();
 bool verifyRoomFlamesAndBedroom();
	bool verifyWeather();
	bool verifyPickupGlints();
 bool verifyStorageRoute();
 bool verifyShotgunTrap();
 bool verifyFireplace();
 bool verifyFireplacePuzzle();
 bool verifyMap();
 bool verifyRoomDoors();
 bool verifyEastDoor();
 bool verifyOutside();
 bool verifyOutdoorEncounters();
 bool verifyDogPressure();
 bool updateCourtyardDogs(uint32 elapsed);
 bool _courtyardDogsPending=false;
 uint32 _courtyardDogRetryAfter=0;
 bool verifyStorageSupplies();
 bool verifyPoolCrank();
 bool verifyGreenhouse();
 bool verifyTiger();
 bool verifyObjectRendering();
 StaticRasterCache _staticRaster;
 ArmoryScene _armory;
 bool armoryBusy() const { return _armory.action!=0; }
 bool interactArmory();
 bool armoryDialog(bool accept);
 bool updatePlayerArmoryKnight(uint32 elapsed,bool &changed);
 bool updateArmory(uint32 elapsed);
 void skipArmory();
 void drawArmory(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyArmory();
 uint _jewelryButtons=0;int _jewelryQuestion=-1;
 bool inspectJewelryBox();
 bool jewelryDialog(bool accept);
 GalleryScene _gallery;
 bool galleryBusy() const { return _gallery.moving; }
 bool interactGallery();
 bool galleryDialog(bool accept);
 bool updateGallery(uint32 elapsed);
 void skipGallery();
 bool verifyGallery();
 void drawGallery(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 Common::SharedPtr<YawnSceneState> _yawnScene;
 bool beginYawnRoom();
 uint yawnSourceCut(uint logical) const;
 bool interactYawnLibrary(uint aev);
 float yawnFadeLevel() const;
 bool publishLibraryYawnPickup(const RoomPickup &pickup,Common::String &error);
 bool completeLibraryYawn(uint category,uint record);
 uint32 _libraryAchievement14=0,_achievementDirtyE0=0,_keyPointFlagsE4784=0;
 bool activateYawnWeather();
 bool yawnWeatherActive() const;
 bool yawnWeatherSuppressed() const;
 bool updateNativeWeather(uint32 elapsed);
 bool updateYawn(uint32 elapsed);
 bool yawnBusy() const;
 bool yawnPlayerOwned() const;
 bool yawnWeaponTarget(KnifeTarget &target) const;
 bool hitYawn(uint weaponClass,uint height,const Math::Vector3d &feet,float yaw,const Common::Array<Math::Matrix4> &bones);
 void drawYawn(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 void drawYawnLibraryPanes(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyYawnGameplay();
 bool verifyLibraryYawnGameplay();
 BeeSceneState _specimenNormal;
 EnemyCooldowns _enemyCooldowns;
 uint32 _beeLifetimeSerial=1,_beeBroadcastPending=0,_nativePlayerSerial=1;
 bool beginSpecimenBeeNormal(bool scripted=false);
 bool specimenBeeMotion(uint motion,uint start,uint flags,float duration);
 bool updateSpecimenBeeNormal(uint32 elapsed);
 bool specimenBeeCaptured() const {return _specimenNormal.active && _specimenNormal.playerCapture.primary1430==5;}
 bool specimenBeeTarget(KnifeTarget &target) const;
 bool hitSpecimenBee(uint weaponClass);
 bool specimenBeeKey(Common::KeyCode key,bool pressed,bool repeat);
 SpecimenScene _specimen;
 SpecimenBeeReleaseState _specimenRelease;
 EnemyActor _specimenBee;
 SceneActorModel _specimenBeeModel,_specimenPlayerModel;
 SceneActorRoot _specimenBeeRoot,_specimenPlayerRoot;
 SceneActorTransform _specimenBeeTransform,_specimenPlayerTransform;
 Common::Array<Math::Vector3d> _specimenPlayerPose,_specimenPlayerNormals;
 bool beginSpecimenBee();
 bool specimenRoomMessage(uint message,bool choice=false);
 uint _specimenDialog=0,_specimenBoard=0,_specimenItem=0,_specimenReturnCut=0,_specimenAction=0;
 float _specimenTime=0,_specimenPanelOffset=0;
 bool _specimenBeeVisible=false;
 bool specimenBusy() const { return _specimenAction!=0 || specimenBeeCaptured(); }
 int currentSpecimen() const;
 bool interactSpecimen();
 bool useSpecimenItem(uint item);
 bool specimenDialog(bool accept);
 bool updateSpecimen(uint32 elapsed);
 void skipSpecimen();
 void drawSpecimen(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 TigerScene _tiger;
 bool tigerBusy() const { return _tiger.action!=0; }
 bool interactTiger();
 bool useTigerGem(uint item);
 bool confirmTigerGem(uint item);
 bool updateTiger(uint32 elapsed);
 void drawTiger(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 CrestTombsScene _crestTombs;
 bool crestTombsBusy() const { return _crestTombs.action!=0; }
 int currentCrestTomb() const;
 bool interactCrestTombs();
 bool useCrestTombItem(uint item);
 bool crestTombsDialog(bool accept);
 bool updateCrestTombs(uint32 elapsed);
 void drawCrestTombs(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyCrestTombs();
 WindGateScene _windGate;
 bool interactWindGate();
 bool windGateDialog(bool accept);
 bool updateWindGate(uint32 elapsed);
 bool windGateBusy() const { return _windGate.action!=0; }
 void drawWindGate(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 GreenhouseScene _greenhouse;
 bool interactGreenhouse();
 bool useGreenhouseChemical(uint item);
 bool greenhouseDialog(bool accept);
 bool greenhouseKey(Common::KeyCode key);
 bool updateGreenhouse(uint32 elapsed);
 bool greenhouseBusy() const { return _greenhouse.action!=0; }
 void drawGreenhouse(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifySpecimen();
 bool verifyBathroom();
 bool verifyInkRibbons();
 bool interactBathroom();
 bool drainBathroom(bool verification=false,bool verifySkip=false);
 bool _bathroomDrained=false,_pendingBathroomDrain=false;
 BathroomAmbushRoom _bathroomAmbush;
 bool updateBathroomAmbushActor(uint actor,uint32 elapsed);
 MapData _mapData;
 MapRoomContext _mapRoomContext;
 bool refreshCurrentRoomMapLayout();
 SceneTexture _mapAtlas,_mapOutline[2],_mapFill[2];
 uint _mapArtStage=0,_mapRegion=0,_mapFloor=2;
 bool _mapOpen=false,_mapReturnInventory=false;
 bool loadMapArt(uint stage);
 bool openMap();
 void mapKey(Common::KeyCode key);
 void drawMap(Graphics::Surface &screen);
 DarkRoomLighting _fireplace;
 bool fireplaceBusy() const { return !_customRoom && _stage==2 && _room==0x0b && (_fireplace.busy() || _fireplaceMapClock>0); }
 bool useFireplaceLighter(uint item);
 bool useFireplaceMount(uint item);
 bool interactFireplaceMap();
 bool collectFireplaceMap();
 void drawFireplaceMount(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 float _fireplaceMapClock=0;
 bool _pendingFireplaceMap=false,_showFireplaceMap=false;
 bool updateFireplace(uint32 elapsed);
 ShotgunRoomScene _shotgunRoom;
 uint _pendingRackTake=0;
 bool shotgunUnsafe() const { return !_customRoom && _shotgunRoom.loaded && !_shotgunRoom.rack && _shotgunRoom.trap.unsafe(); }
 bool shotgunBusy() const { return !_customRoom && _shotgunRoom.loaded && ((_shotgunRoom.rack && _shotgunRoom.animating) || (!_shotgunRoom.rack && _shotgunRoom.trap.phase==CeilingTrap::kWarning)); }
 int currentShotgunRack() const;
 bool interactShotgunRack();
 bool useShotgunItem(uint item);
 bool confirmRackTake(uint item);
 bool confirmRackPlace(uint item);
 bool updateShotgunRoom(uint32 elapsed);
 void drawShotgunRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 ItemBoxScene _itemBoxScene;
 KitchenScene _kitchen;
 bool kitchenBusy()const{return !_customRoom && _stage==2 && (_room==0x1c || _room==0) && _kitchen.loaded && _kitchen.busy();}
 bool updateKitchen(uint32 elapsed);
 bool interactKitchen();
 bool confirmKitchen(bool accept);
 bool beginKitchenAmbush();
 void finishKitchenAmbush();
 bool playKitchenMovie(bool verification=false,bool verifySkip=false);
 void drawKitchen(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
 bool initializeKitchenInsects(KitchenScene&,RoomCollisionScene&,CampaignRandom&);
 bool verifyKitchen();
 FuelSupplyScene _fuelSupplyScene;
 void drawFuelSupply(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 int _pendingFuelRefill=-1;
 int currentFuelRefill() const;
 bool interactFuelRefill();
 bool fuelRefillDialog(bool accept);
 bool verifyFuelRefills();
 struct CorpseBurnAction {
  uint phase=0,id=1024,source=0;bool living=false;float hold=0;
 } _corpseBurn;
 struct BurningBody {uint id=1024,source=0;float frame=0;CorpseFire fire[4];uint effects=0;};
 Common::Array<BurningBody> _burningBodies;
 Common::Array<CorpseFireAssets> _corpseFireAssets;
 SceneActorModel _burnPlayerModel,_burnCanteenModel;
 uint _burnPlayerCharacter=2;
 Common::Array<Math::Vector3d> _burnPlayerPose,_burnPlayerNormals,_burnCanteenRest,_burnCanteenNormals;
 bool corpseBurnBusy() const {return _corpseBurn.phase!=0;}
 bool loadCorpseBurnAssets(uint actor);
 int currentCorpseBurnTarget() const;
 bool useFuelCanteen();
 bool updateCorpseBurn(uint32 elapsed);
 void drawCorpseBurnPlayer(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 void drawCorpseBurnFire(Graphics::Surface &screen,const RoomProjection &projection,const Common::Array<float> &depth);
 float corpseBurnShade(const EnemyActor &actor) const;
 bool verifyCorpseBurn();
 void drawWorldItemBox(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 CrowScene _crows;
 bool prepareCrows(uint stage,uint room,const EnemySpawns &spawns,const ProgressState &progress,CrowScene &scene,CampaignRandom &random);
 bool updateCrows(uint32 elapsed);
 void drawCrows(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyCrows();
	bool verifyYawn();
 bool verifyYawnPlayerContact(const EnemyModel &model);
 bool verifyAtticItems();
	bool updateRoomAmbience(uint32 elapsed);
	RoomFlames _roomFlames;
	PickupGlints _pickupGlints;
	uint32 _thunderSerial=0;
	int32 _thunderSoundMs=-1;
	uint32 _enemyVocalMs[8]={};
	CampaignRandom _ambientRandom;
	bool updateGameOver(uint32 elapsed);
	GameOverState _gameOver;
	GameOverArt _gameOverArt;
	uint32 _gameOverRetryAfter=0;
	void handleInputEvent(const Common::Event &event, uint32 &lastUpdate);
	bool loadCustomRoom(bool followPortal = false, const CustomPortal *connection = nullptr);
	bool verifyCustomRoom();
	bool verifyKitchenPassage();
	bool beginCustomDoor();
	bool updateCustomDoor(uint32 elapsed);
	DoorTransition _doorTransition;
	DoorTransitionArt _doorArt;
	CustomPortal _customDoorPortal;
	bool _doorCuePlayed = false;
	bool _customRoom = false;
	CustomRoom _customData;
	Common::Path _customPath;
	bool prepareCustomEnemies(const CustomRoom &room, EnemyScene &scene);
	bool resetCustomEnemy();
	bool updateCustomEnemy(uint32 elapsed);
	bool verifyCustomEnemy();
	bool _customZombieAwake = false;
	uint _customZombieWaypoint = 0;
	uint32 _customZombieVoiceMs = 0;
	uint _customZombieVoiceVariant = 0;
	bool openArchive(uint selection);
	bool openArchivePath(const Common::String &path);
	bool verifyEntry(uint index);
	bool loadRoom(uint stage = 1, uint room = 6, const Math::Vector3d *spawn = nullptr, uint cut = 0, float yaw = float(M_PI), const ProgressState *progress = nullptr,bool restoring = false,uint sourceContext=0);
	void useDoor(int confirmedFragileDoor = -1,int scenarioDoor = -1);
	void unlockDoor(uint index);
	bool showDoorMessage(uint id, bool choice = false);
	bool loadTransitionData();
	bool loadTransitionModel(const Common::String &name);
	bool renderDoorFrame(Graphics::Surface &screen, const RetailDoorTransition &door, float frame);
	bool playDoorTransition(uint stage, uint room, uint nextStage, uint nextRoom,DoorPlaybackReport *report=nullptr);
	bool verifyDoorTransitions();
	bool verifyDoorAudio();
	bool verifyEnemyData();
	bool verifyEventMessages();
	bool verifySceneActors();
	bool verifyCinematicFrames();
	bool verifyRichardScenes();
	bool verifyRichardGameplay(bool acquired=false);
	bool beginMedicalAftermath(bool verification=false,bool verifySkip=false);
	bool beginMedicalConversation(bool verification=false,bool verifySkip=false,bool verifyAccept=true);
	bool playMedicalTreatmentNotice(bool verification);
	bool interactMedical();
	int medicalActorContact() const;
	bool verifyMedicalGameplay();
	bool verifyAppearance();
	bool loadGameFonts();
	GameFont _dialogFont, _subtitleFont, _hudFont;
	bool loadUiAtlas(const char *archivePath, const char *resource, uint width, SceneTexture &target, uint height = 0, Common::String *errorOut = nullptr);
	bool loadInventoryArt();
	bool loadItemBoxArt();
	bool updateInventoryPulse(uint32 elapsed);
	bool verifyInventoryPulse();
	InventoryPulseData _inventoryPulseData;
	InventoryPulse _inventoryPulse;
	void drawInventory(Graphics::Surface &screen);
	void compactInventoryUI();
	void drawInventorySprite(Graphics::Surface &screen,const Common::Rect &source,const Common::Rect &target,bool dim=false,const SceneTexture *texture=nullptr,uint32 tint=0xffffffff,bool flipX=false);
	void inventoryKey(Common::KeyCode key);
	SceneTexture _inventoryAtlas, _itemBoxAtlas;
	int _inventoryMenu = -1, _inventoryHeader = -1;
	bool verifyDarkRoomAssets();
	bool verifyCupboardController();
	bool verifyDarkRoomLighting();
	bool verifyDarkRoomShelf();
	bool verifyDarkRoomEnemy();
	bool updateDarkRoomAlcove(uint32 elapsed);
	bool updateDarkRoomCupboard(uint32 elapsed);
	bool verifyCupboardGameplay();
	bool verifyPianoAssets();
	bool verifyPianoGameplay();
	bool preparePianoActors(const ProgressState &progress,Common::Array<StoryActor> &actors);
	bool usePianoScore(uint item,bool verification=false,bool verifySkip=false,bool verifyAccept=true);
	bool beginPianoCompletion(bool verification=false,bool verifySkip=false);
	bool interactPiano();
	bool pianoExit();
	bool interactPianoEmblem();
	bool confirmPianoEmblem(uint item);
	bool usePianoEmblem(uint item);
	bool updatePianoGate(uint32 elapsed);
	uint _pendingPianoEmblem=0;
	bool preparePianoOutcome(const ProgressState &progress,PianoScene &scene,Common::Array<StoryActor> &actors,SceneMesh &collision,uint cut);
	bool pianoBusy() const { return !_customRoom && _stage==1 && _room==15 && (_piano.completionPending || _piano.gateMotion.direction); }
	PianoScene _piano;
 CorridorScene _corridor;
 bool corridorPickupVisible(const RoomPickup &pickup)const;
 bool updatePlayerCorridorCabinet(uint32 elapsed,bool &changed);
 void drawCorridorCabinets(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash,CorridorCabinetPass pass=kCabinetAll);
 bool verifyCorridorCabinets();
 GameplayTime _gameplayTime;
 bool updateGameplayFrame(uint32 elapsed);
 bool updateGameplayStep(uint32 elapsed);
 KeeperScene _keeper;
 bool keeperBusy() const;
 bool keeperUnsafe() const {return !_customRoom && _stage==1 && _room==14 && _keeper.loaded && _keeper.event.active;}
 bool interactKeeperRoom();
 bool updateKeeperRoom(uint32 elapsed);
 bool updateKeeperActor(uint index,uint32 elapsed);
 void drawKeeperRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyKeeperRoom();
 ArtRoomScene _artRoom;
 bool _pendingArtMap=false;
 bool artRoomBusy() const {return !_customRoom && _stage==1 && _room==7 && (_artRoom.climbing || _artRoom.encounter);}
 bool updatePlayerArtLadder(uint32 elapsed,bool &changed);
 bool interactArtRoom();
 bool collectArtMap();
 bool updateArtRoom(uint32 elapsed);
 bool finishArtEncounter();
 void drawArtRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyArtRoom();
 DiningStatueScene _diningStatue;
 bool updatePlayerDiningStatue(uint32 elapsed,bool &changed);
 bool updateDiningStatue(uint32 elapsed);
 bool diningStatueBusy() const { return !_customRoom && _stage==2 && _room==2 && _diningStatue.falling; }
 bool diningStatueUnsafe() const { return !_customRoom && _stage==2 && _room==2 && _diningStatue.visible && (_diningStatue.falling || _diningStatue.pushing.active() || (_diningStatue.position-Math::Vector3d(130,400,250)).length()>.001f); }
 void drawDiningStatue(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 bool verifyDiningStatue();
 bool verifyUpstairsEncounter();
	DiningClockScene _diningClock;
	bool diningClockBusy() const {return !_customRoom && _stage==1 && _room==5 && _diningClock.busy();}
	bool clockPrompt(uint phase,uint id);
	bool interactDiningClock();
	bool beginDiningGold(uint slot);
	void finishDiningClock();
	void diningClockKey(Common::KeyCode key);
	bool updateDiningClock(uint32 elapsed);
	void drawDiningClock(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	void drawDiningClockPrompt(Graphics::Surface &screen);
	bool verifyDiningClock();
	RoomGeometryScene _roomGeometry;
	RoomWater _residenceWater;
 SceneMesh _residenceEnemyCollision;
	bool updatePlayerPianoShelf(uint32 elapsed,bool &changed);
	bool pianoUnsafe() const { return !_customRoom && _stage==1 && _room==15 && _piano.loaded && (_piano.pushing.active() || (_piano.bookcasePosition-Math::Vector3d(313,0,-147)).length()>.001f); }
	void drawPiano(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	DarkRoomScene _darkRoom;
	bool darkRoomBusy() const { return !_customRoom && _stage==2 && _room==15 && _darkRoom.loaded && _darkRoom.lighting.busy(); }
	void usePersonalItem();
	bool useDarkRoomLighter(uint item);
	bool updateDarkRoom(uint32 elapsed);
	bool updatePlayerShelf(uint32 elapsed,bool &changed);
	void cancelShelfPush();
	bool rebuildDarkRoomCollision();
	bool shelfUnsafe() const { return !_customRoom && _stage==2 && _room==15 && _darkRoom.loaded &&
		(_darkRoom.pushing.active() || (!_darkRoom.shelfLocked && fabsf(_darkRoom.shelfPosition.z()-19.838001251220703125f)>0.001f)); }
	void drawDarkRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	bool prepareKennethActors(Common::Array<StoryActor> &actors);
	bool kennethContact() const;
	bool interactKenneth();
	bool completeKennethFilm();
	bool verifyKenneth();
	bool _pendingKennethFilm=false;
	bool prepareRichardActors(uint stage,uint room,const ProgressState &progress,Common::Array<StoryActor> &actors);
	bool updateRichard(uint32 elapsed);
	bool beginRichardEvent(RichardEvent event,bool verification=false,bool verifySkip=false);
	bool interactRichard();
	bool atRichardBarrier() const;
	void drawStoryActors(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	Common::Array<StoryActor> _storyActors;
	bool _richardPlayed=false;
	bool _medicalAftermathPending=false;
	bool _medicalConversationPending=false;
	uint32 _richardRetryAfter=0;
	bool verifyShaderPackages();
	bool verifyGpuRenderer();
	bool playCinematicScene(const Common::String &name, bool verification = false, bool verifySkip = false,CinematicChoice *choice=nullptr);
	EnemySpawns _enemySpawns;
	EnemyScene _enemies;
	RouteGraph _roomRoutes;
	CampaignRandom _campaignRandom;
	bool prepareEnemies(uint stage, uint room, const EnemySpawns &spawns, const ProgressState &progress, EnemyScene &scene, CampaignRandom &random, int patternOverride = -1);
	void rememberRoomEnemies(ProgressState &progress) const;
	bool beginOpeningEncounter(bool verification = false);
	bool playOpeningMovie(bool verification, bool verifySkip = false);
	uint32 _openingRetryAfter = 0;
	bool verifyOpeningEncounter();
	bool verifyOpeningDoor();
	bool verifyCaptureAssets();
	bool beginFrontCapture(uint actor,EnemyActor &candidate);
	bool updateFrontCapture(uint32 elapsed);
	bool captureKey(Common::KeyCode key,bool pressed,bool repeat=false);
	bool verifyFrontCaptureGameplay();
	FrontCaptureState _capture;
	bool verifyHandgun();
	bool verifySupplies();
	bool verifyPoison();
	bool beginHallReturn(bool verification=false,bool verifySkip=false);
	bool _hallReturnPending=false;
	void drawHealth(Graphics::Surface &screen, int x, int y);
	bool updateEnemies(uint32 elapsed);
	bool updateEnemySimulation(uint32 elapsed,bool *bodyFrame=nullptr);
	bool prepareBalconyDogs(const EnemySpawns &spawns,const ProgressState &progress,EnemyScene &scene,CampaignRandom &random,bool released);
	bool useDogWhistle();
	bool updateBalcony(uint32 elapsed);
	bool restoreCollarDrop(const ProgressState &progress,Common::Array<RoomEvent> &events,Common::Array<RoomPickup> &pickups);
	float _whistleClock=-1;
	DogGraze _dogGraze;
	bool checkDogGraze(EnemyActor &actor,CampaignRandom &random);
	bool updateDogGraze();
	bool verifyBalconyEncounter();
	bool verifyLiveDogCombat();
	ArmorRoomScene _armorRoom;
	bool prepareArmorRoom(uint stage,uint room,const ProgressState &progress,ArmorRoomScene &scene);
	void drawArmorRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	bool verifyArmorRoom();
	bool verifyArmorGameplay(bool acquired=false);
	bool armorBusy() const { return !_customRoom && _stage==2 && _room==0x17 && _armorRoom.loaded && _armorRoom.trap.busy(); }
	bool armorUnsafe() const { return !_customRoom && _stage==2 && _room==0x17 && _armorRoom.loaded && _armorRoom.trap.unsafe(); }
	int currentArmorPedestal() const;
	bool examineArmorPedestal();
	bool confirmArmorTake();
	bool useArmorItem(uint item);
	bool confirmArmorReturn(uint item);
	bool updateArmor(uint32 elapsed);
	bool rebuildArmorCollision();
	bool _pendingArmorTake=false;
	int _armorInspectCut=-1;
	void drawEnemies(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	bool verifyRoomEnemy();
	Common::Array<RetailDoorTransition> _transitionRules;
	Common::Array<MotionClip> _doorMotions;
	Common::Array<CameraMotion> _doorCameras;
	struct TransitionModel {
		Common::String name;
		SceneMesh mesh;
		Common::Array<PlayerBone> bones;
		Common::Array<SceneMaterial> materials;
		Common::Array<SceneTexture> textures;
	};
	Common::Array<TransitionModel> _transitionModels;
	bool loadMessages(const char *archive, const char *resource, Common::Array<GameMessage> &messages);
	bool loadInventoryIcon(uint item);
	void drawInventoryIcon(Graphics::Surface &screen, uint item, const Common::Rect &area);
	int currentInteraction() const;
	void interact();
	void useInventoryItem();
	bool showMessage(const Common::String &text, bool choice = false);
	void closeDialog(bool accept);
	void drawDialog(Graphics::Surface &screen);
	bool saveProgress(const char *prefix = "openre-hd-progress");
	bool loadProgress(const char *prefix = "openre-hd-progress");
	bool writeProgress(const ProgressState &source, const char *prefix, ProgressState &saved);
	int currentTypewriter() const;
	void useTypewriter();
	enum SaveMenuMode { kSaveMenuNone, kSaveMenuWrite, kSaveMenuLoad };
	bool openGameMenu();
	void closeGameMenu();
	void gameMenuKey(Common::KeyCode key);
	void drawGameMenu(Graphics::Surface &screen);
	bool verifyGameMenu();
	bool verifyRoomRendering();
 bool verifyForestBackdrop();
 bool verifyWindGate();
	bool verifyWorldAudit();
	bool verifyWorldEncounter();
 bool verifyMansionEncounters();
 bool updateMansionEncounters(uint32 elapsed);
 bool rememberCorpseDeath(ProgressState &progress,CampaignRandom &random,const EnemyActor &actor,const EnemyModel &model);
 bool updateCorpseMemory(uint32 elapsed);
 bool corpsePositionGuard(const Math::Vector3d &position,bool &guard);
 bool updateRevivedZombie(uint index,uint32 elapsed);
 bool verifyCorpseRevival();
 bool verifyLibraryInspections();
	bool verifyHallFloor();
	void drawHallReflection(Graphics::Surface &world,const ActorFlash &flash);
	void openSaveMenu(SaveMenuMode mode);
	void saveMenuKey(Common::KeyCode key);
	void chooseSaveSlot();
	void completeSaveSlot();
	void drawSaveMenu(Graphics::Surface &screen);
	int currentItemBox() const;
	void openItemBox();
	void itemBoxKey(Common::KeyCode key);
	void drawItemBox(Graphics::Surface &screen);
	bool updateItemBox(uint32 elapsed);
	bool loadItemBoxIcons();
	bool loadExamineModel(uint item);
	void openItemExamination();
	void examinationKey(Common::KeyCode key);
	void completeExamination(bool accept);
	void drawItemExamination(Graphics::Surface &screen);
	bool verifyItemExamination();
	bool bookFileText(Common::String &text);
	bool originalFileText(uint id,const CampaignFlags &flags,Common::String &text);
	bool collectedFileText(uint id, Common::String &text);
	Common::Array<uint> collectedFiles() const;
	bool openFileDocument(uint id, const Common::String &text, uint returnMode);
	bool showCollectedFile(uint id, uint returnMode);
	void openFiles();
	void fileMenuKey(Common::KeyCode key);
	void drawFiles(Graphics::Surface &screen);
	void drawFileDocument(Graphics::Surface &screen);
	bool loadFileUiArt();
	const SceneTexture *loadFileDocumentArt(uint resolvedId);
	bool verifyWhistle();
	bool verifyStorageKey();
	bool _filesOpen=false;
	uint _fileSelection=0, _fileReturnMode=1; // 0 world, 1 inventory, 2 files.
	int _readingFileId=-1;
	SceneTexture _fileControlsAtlas, _fileSubscrAtlas;
	struct FileDocumentArt {
		Common::String stem;
		SceneTexture texture;
	};
	Common::Array<FileDocumentArt> _fileDocumentCache;
	bool openBookFile();
	bool updateBookReading(uint32 elapsed);
	bool updateItemTransform(uint32 elapsed);
	bool verifyCollarExamination();
	uint _itemTransform=0;
	float _itemTransformFrame=0;
	bool _lastBookNotice=false;
	bool verifyBook();
	uint _bookRead=0; // 1: key notice, 2: original opening motion, 3: file pages.
	int _bookPickupReturnCut=-1;
	int _searchedPickup=-1, _searchedReturnCut=-1;
	float _searchedTimer=0;
	bool beginSearchedPickup(uint pickup);
	bool updateSearchedPickup(uint32 elapsed);
	bool finishSearchedPickup();
	float _bookFrame=0;
	bool _examineOpen=false;
	uint _examineItem=0, _examineSlot=0, _pendingExamineItem=0, _examineDescriptionPage=0;
	float _examinePitch=0, _examineYaw=0;
	Common::String _examineNotice;
	bool _boxOpen = false, _boxPane = false;
	uint _boxSelection = 0, _bagSelection = 0, _boxTop = 0;
	Common::String _boxNotice;
	uint _boxTransferItem=0,_boxTransferMs=0,_boxTransferTarget=0;
	bool _boxTransferToBox=false;
	Common::Rect _boxTransferFrom,_boxTransferTo;
	bool dialogChoice() const { return campaignOwnersDialogChoice() || (_crestTombs.dialog==1 || _crestTombs.dialog==2) || (_windGate.dialog==1 || _windGate.dialog==2) || _cabinMapPhase==1 || _kitchen.question || (_specimenDialog>=1 && _specimenDialog<=5) || _pendingFuelRefill>=0 || _jewelryQuestion>=0 || _armory.dialog || (_gallery.dialog>=1 && _gallery.dialog<=4) || _graveyard.bossRewardQuestion || _greenhouse.dialog || _pendingFragileDoor >= 0 || _pendingArtMap || _pendingBathroomDrain || _pendingFireplaceMap || _pendingRackTake || _pendingPickup || _pendingUseItem || _pendingTypewriter || _pendingSlotAction || _pendingDoor >= 0 || _pendingDiscardKey || _pendingExamineItem; }
	bool loadPlayer(uint character=0);
	uint _playerCharacter=0;
	bool loadKnife(Common::Array<MotionClip> &motions,uint character=0);
	bool loadHandgun(uint character=0);
	bool loadShotgun(uint character=0);
 bool loadMagnum(uint character);
 bool verifyMagnum();
 struct MagnumResources {
  SceneActorModel model;Common::Array<MotionClip> motions,weaponMotions;
  Common::Array<MotionChannelResource> channels;
  Common::Array<Common::Array<EnemyModel::Signal>> signals;
  Common::Array<Math::Vector3d> restPose;
  uint character=~0U;
  bool reloading=false;float reloadFrame=0;uint32 reloadClock=0;
 } _magnum;
	bool verifyShotgunCombat();
	bool selectWeaponBank(uint item);
	bool updatePlayerHandgun(uint32 elapsed);
	bool applyHandgunContact(uint height,const Math::Vector3d &feet,float yaw,const Common::Array<Math::Matrix4> &bones);
	void drawHandgun(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
	HandgunState _handgun;
	bool _handgunReload=false;
	uint _activeWeaponBank=2;
	Common::Array<MotionClip> _knifeMotions,_handgunMotions,_shotgunMotions,_shotgunWeaponMotions;
 Common::Array<Common::Array<EnemyModel::Signal> > _knifeSignals,_handgunSignals,_shotgunSignals;
	SceneActorModel _shotgunModel;
	Common::Array<Math::Vector3d> _shotgunRestPose;
	SceneMesh _handgunMesh;
	Common::Array<SceneMaterial> _handgunMaterials;
	Common::Array<SceneTexture> _handgunTextures;
	Common::Array<Math::Vector3d> _handgunPose;
	bool updatePlayerKnife(uint32 elapsed);
	void drawKnife(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	bool verifyKnife();
	bool applyKnifeContact(uint height, const Math::Vector3d *feet = nullptr, float yaw = 0,
		const Common::Array<Math::Matrix4> *bones = nullptr);
	bool verifyKnifeContact();
	bool verifyEnemyPersistence();
	bool verifyEnemyIdle();
	GraveyardScene _graveyard;
	bool graveyardOpening() const { return !_customRoom && _stage==1 && _room==0x0b && _graveyard.loaded && (_graveyard.tomb.active() || _graveyard.mask.active() || _graveyard.bossBusy()); }
 bool interactCryptMask();
 bool interactCryptCoffin();
 bool beginCryptBoss();
 bool updateCryptBoss(uint32 elapsed);
 bool cryptBossDialog(bool accept);
 void skipCryptBoss();
 bool verifyCryptBoss();
 bool useCryptMask(uint item);
 bool cryptMaskDialog(bool accept);
 bool updateCryptMask(uint32 elapsed);
 void skipCryptMask();
 bool verifyCryptMasks();
 bool prepareGraveyard(uint stage, uint room, const ProgressState &progress, SceneMesh &collision, GraveyardScene &scene,RoomCollisionScene *registry=nullptr);
	int currentGraveyardExamination() const;
	bool useGraveyardItem(uint item);
	bool beginGraveyardOpening();
	bool updateGraveyard(uint32 elapsed);
	void drawGraveyard(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	bool renderGraveyardBackdrop(uint camera);
	bool verifyGraveyard();
	KnifeState _knife;
	KnifeInput _knifeInput;
	SceneMesh _knifeMesh;
	Common::Array<SceneMaterial> _knifeMaterials;
	Common::Array<SceneTexture> _knifeTextures;
	Common::Array<Math::Vector3d> _knifePose;
	void drawPickupGlints(Graphics::Surface &screen,const RoomProjection &projection,const Common::Array<float> &depth);
	bool loadPickupModels(const Common::Array<RoomPickup> &pickups);
	void drawPickups(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	bool loadItemRules();
	const GameMessage *itemMessage(uint item, uint part = 0) const;
	void combineInventoryItems();
	bool loadBackground(uint camera);
 uint sourceBackgroundCamera(uint camera)const;
	bool updatePlayer(uint32 elapsed);
	bool updatePlayerControl(uint32 elapsed);
	bool updatePlayerDamage(uint32 elapsed);
	bool applyEnemyHandContact(const EnemyActor &before, const EnemyActor &after, CampaignRandom &random);
	bool verifyEnemyContact();
	bool updateCameraPan(uint32 elapsed);
	bool updatePose();
	void changeMotion(int direction);
	void draw();
	Common::File _file;
	ArcIndex _archive;
	Common::String _archivePath;
	Common::String _status;
	Common::String _roomStatus;
	uint _selected;
	Common::Array<RoomCamera> _cameras;
	Graphics::Surface _background, _scene, _worldScene;
	Graphics::Surface _hallReflection;
	Common::Array<float> _hallReflectionDepth;
	HallFloor _hallFloor;
	Common::Array<float> _worldDepth;
	WidescreenPan _cameraPan;
	CutScreenParams _cutScreen;
	bool _wide = true;
	uint _cameraIndex;
	uint _sourceWidth;
	uint _sourceHeight;
	bool _roomMode;
	bool _showInfo;
	SceneMesh _playerMesh;
	Common::Array<SceneMaterial> _playerMaterials;
	Common::Array<SceneTexture> _playerTextures;
	Common::Array<PlayerBone> _bones;
	Common::Array<MotionClip> _motions;
 Common::Array<MotionChannelResource> _playerMotionChannels;
 Common::Array<MotionChannelResource> _knifeMotionChannels,_handgunMotionChannels,_shotgunMotionChannels;
 Common::Array<Common::Array<EnemyModel::Signal> > _playerCommonSignals;
 Common::Array<Common::Array<EnemyModel::Signal> > _playerOffsetSignals;
	Common::Array<Math::Vector3d> _pose;
	Common::Array<Math::Matrix4> _playerBonePose;
	ModelJointRows _playerJointRows;
	PlayerDamageState _playerDamage;
	uint _motionIndex;
	float _motionFrame;
	LocomotionBlend _motionBlend;
	bool _animate, _paused;
	SceneMesh _collisionMesh;
	Common::SharedPtr<RoomCollisionScene> _roomCollision;
	uint _stage, _room;
	Common::Array<CameraRegion> _cameraRegions;
	Common::Array<RoomDoor> _doors;
	Common::Array<RoomEvent> _events;
	Common::Array<RoomPickup> _pickups;
	struct PickupModel {
		uint item = 0;
		SceneMesh mesh;
		Common::Array<SceneMaterial> materials;
		Common::Array<SceneTexture> textures;
		Common::Array<PlayerBone> bones;
		Common::Array<MotionClip> motions;
	};
	Common::Array<PickupModel> _pickupModels;
	PickupModel _examineModel;
	PickupModel _bookModel;
	PickupModel _itemTransformResult;
	Common::Array<GameMessage> _fileMessages;
	Common::Array<GameMessage> _roomMessages, _itemMessages, _commonMessages, _saveMessages;
	ProgressState _progress;
	ItemRules _itemRules;
	int _combineSource = -1;
	Common::Array<Common::String> _dialogPages;
	uint _dialogPage = 0;
	uint32 _dialogRevealMs=0;
	bool _dialogRevealAll=false;
	bool dialogRevealing() const;
	bool updateDialogPresentation(uint32 elapsed);
	bool _pendingPickup = false, _inventoryOpen = false;
	uint _pendingUseItem = 0, _inventorySelection = 0;
	int _pendingWorldPickup = -1;
	int _pendingDoor = -1;
	int _pendingFragileDoor = -1;
	bool _pendingEastDoorRepair = false;
	uint _pendingDiscardKey = 0, _discardAfterMessage = 0;
	bool _pendingTypewriter = false, _pendingSlotAction = false;
	SaveMenuMode _saveMenuMode = kSaveMenuNone;
	bool _gameMenuOpen=false,_gameMenuWasPaused=false,_gameMenuYes=false;
	uint _gameMenuSelection=0,_gameMenuConfirm=0;
	uint _gameMenuDifficulty=kSupplyEasy;
	Common::String _gameMenuNotice;
	SceneTexture _gameMenuAtlas,_characterArt[2];
	bool loadCharacterArt();
	bool _titleScreen=false,_titlePaused=false,_frontEndTesting=false;
	enum TitleStage { kTitleAnimation, kTitleLogo, kTitleMenu };
	TitleStage _titleStage=kTitleMenu;
	uint32 _titleLogoElapsed=0,_titleLastUpdate=0;
	uint _newGameCharacter=0,_newGameField=0;
	Common::ScopedPtr<Video::AVIDecoder> _titleMovie;
	Audio::SoundHandle _titleAudio;
	SceneTexture _titleImage;
	bool beginTitleScreen(bool verification=false);
	bool updateTitleScreen();
	void advanceTitleStage();
	void endTitleScreen();
	bool playCapcomIntro(bool verification=false,bool verifySkip=false);
	bool playNewGameMovie(bool verification=false,bool verifySkip=false);
	bool startNewGame(bool verification=false);
	bool verifyFrontEnd();
	uint _saveSelection = 0;
	ProgressState _saveSlots[9];
	bool _saveValid[9] = {};
	Common::String _saveFamily = "openre-hd-slot", _legacySavePrefix = "openre-hd-progress", _saveMenuNotice;
	Common::String _inventoryNotice;
	struct InventoryIcon { uint item = 0; SceneTexture texture; };
	Common::Array<InventoryIcon> _inventoryIcons;
	bool _automaticCamera, _automaticMotion, _running;
	Math::Vector3d _spawnPosition;
	float _spawnYaw;
	Common::String _notice;
	uint32 _noticeUntil;
	Common::Array<float> _roomDepth;
	struct BackdropCache {
  bool bakedObjects=false;
  uint32 geometryKey=0;
		uint stage = 0, room = 0, camera = 0, width = 0, height = 0;
		CutScreenParams screen;
		Common::Array<byte> pixels, lightning;
		Common::Array<float> depth;
		HallFloor hallFloor;
	};
	Common::Array<BackdropCache> _backdrops;
	Common::Array<byte> _lightningBackdrop;
	ThunderLight _thunder;
	LightningClock _lightningClock;
	bool _focusPaused = false;
	// Research control: hold the current cut at peak lightning for comparison.
	bool _holdLightning = false;
	Math::Vector3d _playerPosition;
	float _playerYaw;
	bool _keys[6];
	bool _occlusion;
	bool _showDepth;
	bool _showCollision;
	bool _showPlayer;
	bool _showTextures;
	SoundSystem *_sound = nullptr;
	Common::String _audioStatus;
};

} // namespace HD
} // namespace Reevengi

#endif
