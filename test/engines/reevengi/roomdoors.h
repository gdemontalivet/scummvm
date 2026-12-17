#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "common/endian.h"
class HDRoomDoorsTestSuite : public CxxTest::TestSuite {
public:
 void testOriginalSceneDepthKeepsTheDoorBehindItsBakedForegroundFrame(){
  using namespace Reevengi::HD;RoomCamera camera;camera.position[0]=camera.position[1]=camera.position[2]=0;camera.target[0]=camera.target[1]=0;camera.target[2]=1;camera.fovY=60;
  ProgressState state;Common::Array<RoomCamera> cameras;cameras.push_back(camera);configureDoorCameraDepth(1,24,state,cameras);TS_ASSERT_EQUALS(cameras[0].nearClip,10.666667f);TS_ASSERT_EQUALS(cameras[0].farClip,6553.6f);
  configureDoorCameraDepth(1,3,state,cameras);RoomProjection projection(cameras[0],800,600);TS_ASSERT_EQUALS(projection.nearPlane(),10.f);TS_ASSERT_EQUALS(projection.farPlane(),10000.f);
  TS_ASSERT_DELTA(projection.depth(10),0.f,.000001f);TS_ASSERT_DELTA(projection.depth(10000),1.f,.000001f);
  // Installed r103 cut11 pixel410,105: the original R32F wall sample.
  // The old fitted clip range incorrectly placed the leaf in front of it.
  TS_ASSERT_LESS_THAN(.987151444f,projection.depth(730.985f));
 }
 void testIntactCorridorEntrySelectsTheOriginalActualCamera(){
  using namespace Reevengi::HD;TS_ASSERT_EQUALS(corridorDoorView(3,false),11U);TS_ASSERT_EQUALS(corridorDoorView(11,false),11U);TS_ASSERT_EQUALS(corridorDoorView(2,false),2U);
  TS_ASSERT_EQUALS(corridorDoorView(3,true),3U);TS_ASSERT_EQUALS(corridorDoorView(11,true),18U);TS_ASSERT_EQUALS(corridorDoorView(18,true),18U);
 }
 void testInternalCorridorDoorUsesOriginalEntrySideInsteadOfOverlappingBothAreas(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();Common::Array<RoomDoor> doors;doors.resize(3);
  doors[1].stage=doors[2].stage=1;doors[1].room=doors[2].room=3;doors[1].key=22;doors[2].key=21;Common::String error;
  for(uint room:{0U,1U,12U,13U,14U}){recordCorridorDoorEntry(1,room,state);TS_ASSERT(state.campaign.get(1,1));}
  recordCorridorDoorEntry(1,1,state);doors[1].enabled=doors[2].enabled=true;TS_ASSERT(configureCorridorDoors(1,3,state,doors,error));TS_ASSERT(!doors[1].enabled);TS_ASSERT(doors[2].enabled);
  recordCorridorDoorEntry(1,3,state);doors[1].enabled=doors[2].enabled=true;TS_ASSERT(configureCorridorDoors(1,3,state,doors,error));TS_ASSERT(doors[1].enabled);TS_ASSERT(!doors[2].enabled);
  recordCorridorDoorEntry(1,3,state);TS_ASSERT(state.campaign.get(1,1));recordCorridorDoorEntry(2,1,state);TS_ASSERT(!state.campaign.get(1,1));
  state.campaign.set(1,16);doors[1].enabled=doors[2].enabled=true;TS_ASSERT(configureCorridorDoors(1,3,state,doors,error));TS_ASSERT(!doors[1].enabled);TS_ASSERT(!doors[2].enabled);
 }
 void testOlderNativeUpperCorridorSavesRecoverTheSectionWithoutChangingUnlocks(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();state.stage=1;state.room=3;state.position=Math::Vector3d(-170,400,59.2859f);state.campaign.set(4,12);restoreCorridorDoorSide(state);TS_ASSERT(state.campaign.get(1,1));TS_ASSERT(state.campaign.get(4,12));
  state.position.set(-170,400,166.5816f);restoreCorridorDoorSide(state);TS_ASSERT(!state.campaign.get(1,1));state.position.set(-170,0,59);restoreCorridorDoorSide(state);TS_ASSERT(!state.campaign.get(1,1));
 }
 void testCommonDoorPassOmitsBridgeCoverageButPreservesOriginalStreams(){
  using namespace Reevengi::HD;SceneMesh mesh;Common::SharedPtr<ModelStreams> streams(new ModelStreams());
  for(uint i=0;i<4;++i){ModelStreamBatch batch;memset(batch.record,0,sizeof(batch.record));batch.firstVertex=i*3;batch.vertexCount=3;
   WRITE_LE_UINT16(batch.record,i==0 ? 0x1020:0xffff);batch.record[7]=i==2 ? 2:1;batch.record[8]=i==3 ? 0:1;streams->batches.push_back(batch);
   SceneTriangle triangle;for(uint c=0;c<3;++c){triangle.vertex[c]=i*3+c;mesh.vertices.push_back(Math::Vector3d(i,c,0));}mesh.triangles.push_back(triangle);
  }
  mesh.streams=streams;Common::String error;
  TS_ASSERT(selectMeshDrawPass(mesh,1,1,error));TS_ASSERT_EQUALS(mesh.triangles.size(),1U);TS_ASSERT_EQUALS(mesh.vertices.size(),12U);
  TS_ASSERT_EQUALS(mesh.streams.get(),streams.get());TS_ASSERT_EQUALS(streams->batches.size(),4U);
  if(!mesh.triangles.empty())TS_ASSERT_EQUALS(mesh.triangles[0].vertex[0],3U);
  // Mask selection, not a format/UV heuristic: bridge data is still available
  // to its authored pass and an opaque color batch needs no alpha treatment.
  SceneMesh bridge;bridge.streams=streams;bridge.vertices=mesh.vertices;SceneTriangle face;for(uint c=0;c<3;++c)face.vertex[c]=c;bridge.triangles.push_back(face);
  TS_ASSERT(selectMeshDrawPass(bridge,1,0x20,error));TS_ASSERT_EQUALS(bridge.triangles.size(),1U);
 }
 void testMalformedDoorDrawOwnershipCannotPartiallyReplaceGeometry(){
  using namespace Reevengi::HD;SceneMesh mesh;Common::SharedPtr<ModelStreams> streams(new ModelStreams());ModelStreamBatch batch;memset(batch.record,0,sizeof(batch.record));batch.firstVertex=0;batch.vertexCount=3;WRITE_LE_UINT16(batch.record,0xffff);batch.record[7]=1;batch.record[8]=1;streams->batches.push_back(batch);mesh.streams=streams;
  for(uint i=0;i<4;++i)mesh.vertices.push_back(Math::Vector3d());SceneTriangle face;face.vertex[0]=0;face.vertex[1]=1;face.vertex[2]=3;mesh.triangles.push_back(face);Common::String error;
  TS_ASSERT(!selectMeshDrawPass(mesh,1,1,error));TS_ASSERT_EQUALS(mesh.triangles.size(),1U);TS_ASSERT_EQUALS(mesh.triangles[0].vertex[2],3U);TS_ASSERT(!error.empty());
 }
 void testBathroomClosedLeafUsesItsOriginalPlacementAndInitialState(){
  using namespace Reevengi::HD;Common::Array<RoomDoorGeometryProfile> p;ProgressState state;state.startChris();
  roomDoorGeometryProfiles(1,9,&state,p);TS_ASSERT_EQUALS(p.size(),1U);if(p.empty())return;
  TS_ASSERT_EQUALS(p[0].model,80U);TS_ASSERT_DELTA(p[0].position.x(),262.3000183105469f,.00001f);
  TS_ASSERT_DELTA(p[0].position.y(),-1.8760000467300415f,.00001f);TS_ASSERT_DELTA(p[0].position.z(),195.10000610351562f,.00001f);TS_ASSERT_EQUALS(p[0].yaw,0.f);
  state.campaign.set(3,69);roomDoorGeometryProfiles(1,9,&state,p);TS_ASSERT(p.empty());
  roomDoorGeometryProfiles(1,9,nullptr,p);TS_ASSERT_EQUALS(p.size(),1U);
 }
 void testOriginalLeavesAreRoomScopedAndHonorTheCorridorReplacementFlag(){using namespace Reevengi::HD;Common::Array<RoomDoorGeometryProfile> p;ProgressState state;roomDoorGeometryProfiles(2,4,&state,p);TS_ASSERT_EQUALS(p.size(),2U);TS_ASSERT_EQUALS(p[0].model,82U);TS_ASSERT_EQUALS(p[1].model,104U);TS_ASSERT_DELTA(p[1].position.z(),627.7000122070312f,.00001f);roomDoorGeometryProfiles(1,3,&state,p);TS_ASSERT_EQUALS(p.size(),1U);TS_ASSERT_EQUALS(p[0].model,81U);TS_ASSERT_DELTA(p[0].position.y(),399.1000061035156f,.00001f);state.campaign.set(1,16);roomDoorGeometryProfiles(1,3,&state,p);TS_ASSERT(p.empty());roomDoorGeometryProfiles(2,4,&state,p);TS_ASSERT_EQUALS(p.size(),2U);roomDoorGeometryProfiles(1,1,&state,p);TS_ASSERT_EQUALS(p.size(),1U);TS_ASSERT_EQUALS(p[0].model,102U);roomDoorGeometryProfiles(1,10,&state,p);TS_ASSERT_EQUALS(p.size(),1U);TS_ASSERT_EQUALS(p[0].model,101U);roomDoorGeometryProfiles(2,7,&state,p);TS_ASSERT_EQUALS(p.size(),1U);TS_ASSERT_EQUALS(p[0].model,103U);roomDoorGeometryProfiles(1,4,&state,p);TS_ASSERT(p.empty());}
};
