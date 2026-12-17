/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/collision.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/endian.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyEnemyData() {
	const Common::Path game=ConfMan.getPath("path");
	Common::FSList stages;
	if (!Common::FSNode(game.join("nativePC/arc/room")).getChildren(stages,Common::FSNode::kListDirectoriesOnly)) return false;
	uint rooms=0, patterns=0, actors=0, areas=0, routes=0, routePoints=0, routeLines=0, routeNext=0;
	for (uint s=0;s<stages.size();++s) {
		Common::FSList files; if (!stages[s].getChildren(files,Common::FSNode::kListFilesOnly)) return false;
		for (uint f=0;f<files.size();++f) {
			if (!files[f].getName().hasSuffix(".arc")) continue;
			Common::File file; ArcIndex archive;
			if (!file.open(files[f]) || !archive.load(file,_status)) return false;
			for (uint i=0;i<archive.entries().size();++i) {
				if (archive.entries()[i].type==0x18e56339) {
					Common::Array<byte> data; RouteGraph graph;
					if (!archive.readEntry(file,i,data,_status) || !decodeRouteGraph(data,graph,_status)) return false;
					++routes; routePoints+=graph.points.size(); routeLines+=graph.lines.size(); routeNext+=graph.next.size(); continue;
				}
				if (archive.entries()[i].type!=0x73e3831e) continue;
				Common::Array<byte> data; EnemySpawns decoded;
				if (!archive.readEntry(file,i,data,_status) || !decodeEnemySpawns(data,decoded,_status)) {
					warning("HD enemy data: %s",files[f].getName().c_str()); return false;
				}
				++rooms; patterns+=decoded.patterns.size(); actors+=decoded.spawns.size(); areas+=decoded.areas.size();
				if (files[f].getName()=="r103.arc" && (decoded.patterns.size()!=32 || decoded.spawns.size()!=35 ||
				    decoded.patterns[0].resources[0]!=32 || decoded.patterns[0].count!=2 || decoded.spawns[0].type!=5 || decoded.spawns[0].setting!=5)) {
					_status="Northern corridor EMS source profile changed"; return false;
				}
			}
		}
	}
	if (!rooms || !actors) { _status="Original enemy spawn data is absent"; return false; }
	debug("HD enemy data: PASS: %u room EMS files, %u patterns, %u authored actor records, %u areas",rooms,patterns,actors,areas);
	if (!routes || !routePoints) { _status="Original route data is absent"; return false; }
	debug("HD route data: PASS: %u RTP resources, %u points, %u directed lines and %u validated next hops",routes,routePoints,routeLines,routeNext);
	const char *names[]={"em00","em002","em01","em03","em05","em10","em12","em16","em17","em20"};
	uint clips=0;
	for (uint m=0;m<ARRAYSIZE(names);++m) {
		Common::File file; ArcIndex archive; EnemyModel model;
		// Diagnostic intact-body candidates, not recovered damage-state masks.
		// Zombie assets have no group 0; loading only player-style group 0
		// discards the whole body. Runtime part-state selection is still pending.
		Common::Array<uint> groups; groups.push_back(1); groups.push_back(10); groups.push_back(23); groups.push_back(33);
		groups.push_back(Common::String(names[m])=="em10" ? 41 : 40);
		const bool zombie=Common::String(names[m]).hasPrefix("em1");
		const bool collarDog=Common::String(names[m])=="em002";
		if (collarDog) {
			EnemySpawn spawn; spawn.type=2; spawn.setting=6; DogPresentation presentation;
			if (!dogPresentation(9,spawn,presentation) || presentation.archive!=names[m] || presentation.model!=names[m]) return false;
			groups=presentation.groups;
		}
		if (!file.open(Common::FSNode(game.join(Common::String("nativePC/arc/em/")+names[m]+".arc"))) || !archive.load(file,_status) ||
		    !loadEnemyModel(file,archive,names[m],model,_status,zombie || collarDog ? &groups : nullptr)) { warning("HD enemy model: %s: %s",names[m],_status.c_str()); return false; }
		Common::Array<Math::Vector3d> pose;
		uint sampled=0, moving=0; int display=-1; float displayFrame=0;
		for (uint i=0;i<model.motions.size();++i) {
			const MotionClip &clip=model.motions[i]; if (!clip.frames) continue;
			Common::Array<Math::Vector3d> firstPose; bool changed=false;
			for (uint j=0;j<3;++j) {
				if (!posePlayer(model.mesh,model.bones,&clip,(clip.frames-1)*j*0.5f,pose,_status)) { warning("HD enemy pose: %s clip %u",names[m],i); return false; }
				for (uint v=0;v<pose.size();++v) if (!(fabsf(pose[v].x())<100000 && fabsf(pose[v].y())<100000 && fabsf(pose[v].z())<100000)) {
					_status="Nonfinite or excessive enemy skin pose"; return false;
				}
				if (!j) firstPose=pose;
				else for (uint v=0;v<pose.size();++v) if ((pose[v]-firstPose[v]).length()>0.01f) {
					changed=true;
					if (display<0) { display=i; displayFrame=(clip.frames-1)*j*0.5f; }
					break;
				}
			}
			if (changed) ++moving;
			++sampled;
		}
		if (!sampled || display<0 || !posePlayer(model.mesh,model.bones,&model.motions[display],0,pose,_status)) { _status="Enemy library has no changing skinned poses"; return false; }
		RoomCamera camera={}; camera.position[1]=100; camera.position[2]=400; camera.target[1]=90; camera.fovY=45;
		Graphics::Surface screen; screen.create(600,600,Graphics::PixelFormat::createFormatRGBA32()); screen.fillRect(screen.getRect(),0);
		Common::Array<float> depth; depth.resize(600*600); for (uint i=0;i<depth.size();++i) depth[i]=1;
		drawPlayer(screen,model.mesh,RoomProjection(camera,600,600,5,3000),Math::Vector3d(),0,depth,&model.materials,&model.textures,&pose);
		uint pixels=0; for (uint i=0;i<depth.size();++i) if (depth[i]<1) ++pixels;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String(names[m])+".png")).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) { screen.free(); return false; }
		}
		uint32 hashes[2]={};
		for (uint i=0;i<depth.size();++i) hashes[0]=hashes[0]*33+READ_UINT32(screen.getBasePtr(i%600,i/600));
		if (!posePlayer(model.mesh,model.bones,&model.motions[display],displayFrame,pose,_status)) { screen.free(); return false; }
		screen.fillRect(screen.getRect(),0); for (uint i=0;i<depth.size();++i) depth[i]=1;
		drawPlayer(screen,model.mesh,RoomProjection(camera,600,600,5,3000),Math::Vector3d(),0,depth,&model.materials,&model.textures,&pose);
		for (uint i=0;i<depth.size();++i) hashes[1]=hashes[1]*33+READ_UINT32(screen.getBasePtr(i%600,i/600));
		screen.free();
		if (hashes[0]==hashes[1]) { _status="Enemy animation did not change visible pixels"; return false; }
		if (!pixels) { _status="Enemy model did not render"; return false; }
		debug("HD enemy assets: %s: %u bones, %u clips sampled (%u changing poses), %u visible model pixels; animated pixels change",names[m],model.bones.size(),sampled,moving,pixels); clips+=sampled;
		if (collarDog) {
			const ChainDefinition &chain=model.chain; const ChainBinding &binding=model.chainBinding;
			if (chain.groups.size()!=1 || chain.nodes.size()!=9 || chain.collisions.size()!=2 || binding.nodes.size()!=9 ||
			    binding.collisionA.size()!=2 || binding.collisionB.size()!=2 || chain.groups[0].attributes!=0x241f ||
			    chain.groups[0].gravity!=Math::Vector3d(0,-900,0) || fabsf(chain.step-0.016666000708937645f)>0.0000001f ||
			    chain.collisions[0].type!=1 || chain.collisions[1].type!=1 || chain.collisions[0].radius!=15 || chain.collisions[1].radius!=13 ||
			    binding.collisionA[0]!=0 || binding.collisionB[0]!=3 || binding.collisionA[1]!=3 || binding.collisionB[1]!=14) {
				_status="Original collar dog CTC/CCL profile or bone binding changed"; return false;
			}
			for (uint n=0;n<9;++n) {
				if (chain.nodes[n].animationId!=150+n || binding.nodes[n]!=4+n ||
				    (n && model.bones[binding.nodes[n]].parent!=binding.nodes[n-1]) ||
				    chain.nodes[n].radius!=(n==0 ? 1 : n==1 ? 2 : 5)) { _status="Original collar chain node order/radius changed"; return false; }
			}
			debug("HD dog chain data: PASS: original CTC v22, 1 group/9 frames, gravity -900, animation IDs 150..158 bound to MOD indices 4..12; two CCL capsules/radii 15 and 13 bind original body bones; solver not yet applied");
			EnemyActor rest; rest.motion=3; rest.frame=4;
			if (!poseEnemy(model,rest,_status)) return false;
			Common::Array<ChainPoint> points; Common::Array<ChainFrame> chainFrames;
			for (uint n=0;n<binding.nodes.size();++n) {
				ChainPoint point; point.position=point.previous=rest.bonePose[binding.nodes[n]].getPosition();
				if (n+1<binding.nodes.size()) point.length=model.bones[binding.nodes[n+1]].localBind.getPosition().length();
				points.push_back(point);
				ChainFrame frame; frame.frame=rest.bonePose[binding.nodes[n]];
				if (n+1<binding.nodes.size()) {
					frame.restDirection=model.bones[binding.nodes[n+1]].localBind.getPosition();
					const float length=frame.restDirection.length(); frame.restDirection=length>1.1920928955078125e-7f ? frame.restDirection/length : Math::Vector3d(0,1,0);
				}
				chainFrames.push_back(frame);
			}
			const uint chainParent=model.bones[binding.nodes[0]].parent; if (chainParent>=rest.bonePose.size()) return false;
			// Original mode-1 preparation uses the root's parent axes. Root
			// local rotation participates in anchor placement separately.
			const Math::Matrix4 chainReference=rest.bonePose[chainParent];
			const Math::Vector3d anchor=points[0].position;
			points.back().position+=Math::Vector3d(50,-30,10);
			float before=0,after=0,history=0;
			for (uint n=0;n+1<points.size();++n) before=MAX(before,fabsf((points[n+1].position-points[n].position).length()-points[n].length));
			for (uint pass=0;pass<64;++pass) if (!solveChainStretch(chain,0,points)) { _status="Original collar-chain stretch pass failed"; return false; }
			for (uint n=0;n<points.size();++n) {
				if (n+1<points.size()) after=MAX(after,fabsf((points[n+1].position-points[n].position).length()-points[n].length));
				history=MAX(history,(points[n].previous-rest.bonePose[binding.nodes[n]].getPosition()).length());
			}
			if ((points[0].position-anchor).length()>0.00001f || before<1 || after>0.001f || history<1) { _status="Collar-chain stretch did not preserve anchor, converge or retain source history coupling"; return false; }
			debug("HD dog chain stretch: PASS: 64 source constraint passes on actual 9-node posed chain; fixed anchor, maximum edge error %.4f to %.6f, previous-position correction %.4f; isolated diagnostic, no live physics/flags changed",before,after,history);
			for (uint n=0;n<points.size();++n) points[n].position=points[n].previous=rest.bonePose[binding.nodes[n]].getPosition();
			const Math::Vector3d tail=points.back().position;
			ChainForceInput force; force.delta=force.previousDelta=chain.step;
			for (uint step=0;step<240;++step) {
				if (!advanceChainForces(chain,0,force,points)) { _status="Original collar-chain force path failed"; return false; }
				for (uint pass=0;pass<chain.iterations[0];++pass) if (!solveChainStretch(chain,0,points)) return false;
			}
			float edgeError=0;
			for (uint n=0;n+1<points.size();++n) edgeError=MAX(edgeError,fabsf((points[n+1].position-points[n].position).length()-points[n].length));
			const float fall=tail.y()-points.back().position.y();
			if ((points[0].position-anchor).length()>0.00001f || fall<20 || edgeError>5) { _status="Collar-chain force/stretch trajectory lost its anchor, gravity response or link bounds"; return false; }
			debug("HD dog chain forces: PASS: 240 source force/stretch steps on actual 9-node chain, CTC step %.9f and %u stretch pass per step; fixed anchor, tail falls %.3f units, maximum link error %.6f; collision and bone-frame publication still pending",chain.step,chain.iterations[0],fall,edgeError);
			Common::Array<ChainCapsule> capsules;
			if (!buildChainCapsules(chain,binding,rest.bonePose,1,capsules) || capsules.size()!=2) return false;
			uint penetrations=0;
			for (uint c=0;c<capsules.size();++c) {
				const ChainCapsule &capsule=capsules[c]; const Math::Vector3d axis=capsule.end-capsule.start;
				Math::Vector3d perpendicular=Math::Vector3d::crossProduct(axis,Math::Vector3d(0,1,0));
				if (perpendicular.length()<0.001f) perpendicular=Math::Vector3d::crossProduct(axis,Math::Vector3d(1,0,0));
				if (perpendicular.length()<0.001f) return false;
				perpendicular/=perpendicular.length(); const Math::Vector3d center=(capsule.start+capsule.end)*0.5f;
				ChainContact contact;
				if (!chainCapsuleContact(capsule,center+perpendicular*(capsule.radius*0.5f),2,contact) || !contact.hit || contact.separation>=0 ||
				    Math::Vector3d::dotProduct(contact.normal,perpendicular)>-0.99f) return false;
				if (!chainCapsuleContact(capsule,center+perpendicular*(capsule.radius+20),2,contact) || contact.hit) return false;
				for (uint n=0;n<points.size();++n) {
					if (!chainCapsuleContact(capsule,points[n].position,chain.nodes[n].radius,contact)) return false;
					if (contact.hit) ++penetrations;
				}
			}
			debug("HD dog chain body queries: PASS: two original posed CCL capsules; interior normals and distant refusal, 18 trajectory-node queries (%u contacts); response/history correction not yet applied",penetrations);
			const Math::Vector3d freeTail=points.back().position;
			for (uint n=0;n<points.size();++n) { points[n].position=points[n].previous=rest.bonePose[binding.nodes[n]].getPosition(); points[n].contactFlags=0; }
			uint resolved=0;
			for (uint step=0;step<240;++step) {
				// The full source frame-prepare pass resets +0x184; this
				// isolated fixed-step fixture retains that reset explicitly.
				for (uint n=0;n<points.size();++n) points[n].contactFlags=0;
				if (!advanceChainForces(chain,0,force,points)) return false;
				for (uint pass=0;pass<chain.iterations[0];++pass) if (!solveChainStretch(chain,0,points)) return false;
				for (uint pass=0;pass<chain.iterations[2];++pass) if (!resolveChainBodyContacts(chain,0,capsules,points)) return false;
				for (uint n=0;n<points.size();++n) if (points[n].contactFlags&2) ++resolved;
			}
			const float bodyDifference=(points.back().position-freeTail).length();
			if (!resolved || bodyDifference<0.001f || (points[0].position-anchor).length()>0.00001f) { _status="Collar-chain body response did not retain anchor or affect the falling trajectory"; return false; }
			debug("HD dog chain body response: PASS: 240 force/stretch/body steps with original two CCL capsules, restitution/history correction and source iterations; %u node-step contacts, fixed anchor, tail differs %.4f units from uncollided trajectory; self/scene collision and skinned-frame publication still pending",resolved,bodyDifference);
			for (uint n=0;n<points.size();++n) { points[n].position=points[n].previous=rest.bonePose[binding.nodes[n]].getPosition(); points[n].contactFlags=0; }
			points[4].position=points[1].position+Math::Vector3d(0.1f,0.2f,0.1f); points[4].previous=points[4].position;
			const float foldedBefore=(points[4].position-points[1].position).length();
			const Common::Array<ChainPoint> folded=points;
			if (!resolveChainSelfContacts(chain,0,1,points)) return false;
			const float foldedAfter=(points[4].position-points[1].position).length(); uint foldContacts=0;
			for (uint n=0;n<points.size();++n) {
				if ((points[n].previous-folded[n].previous).length()>0.000001f) { _status="Self-collision unexpectedly rewrote velocity history"; return false; }
				if (points[n].contactFlags&1) ++foldContacts;
			}
			if (!foldContacts || foldedAfter<=foldedBefore+0.01f || (points[0].position-anchor).length()>0.00001f) { _status="Original folded-chain self-contact did not separate free links or retain its anchor"; return false; }
			uint selfContacts=0,bodyContacts=0; float frameError=0,frameChange=0;
			for (uint step=0;step<240;++step) {
				for (uint n=0;n<points.size();++n) points[n].contactFlags=0;
				if (!advanceChainForces(chain,0,force,points)) return false;
				for (uint pass=0;pass<chain.iterations[0];++pass) if (!solveChainStretch(chain,0,points)) return false;
				for (uint pass=0;pass<chain.iterations[3];++pass) if (!resolveChainSelfContacts(chain,0,1,points)) return false;
				for (uint pass=0;pass<chain.iterations[2];++pass) if (!resolveChainBodyContacts(chain,0,capsules,points)) return false;
				for (uint n=0;n<points.size();++n) { if (points[n].contactFlags&1) ++selfContacts; if (points[n].contactFlags&2) ++bodyContacts; }
				for (uint n=0;n<points.size();++n) chainFrames[n].frame.setPosition(points[n].position);
				if (!finalizeChainFrames(chain,0,chainReference,false,points,chainFrames)) { _status="Original collar-chain solved-frame finalization failed"; return false; }
				for (uint n=0;n+1<points.size();++n) {
					Math::Vector3d direction=chainFrames[n].restDirection; chainFrames[n].frame.transform(&direction,false);
					const Math::Vector3d edge=points[n+1].position-points[n].position; const float length=edge.length();
					if (length>0.001f) frameError=MAX(frameError,(direction-edge/length).length());
					if (fabsf(chainFrames[n+1].currentLength-length)>0.0001f || chainFrames[n].frame.getPosition()!=points[n].position) { _status="Chain finalization changed position or lost solved edge length"; return false; }
					for (uint r=0;r<3;++r) for (uint c=0;c<3;++c) frameChange=MAX(frameChange,fabsf(chainFrames[n].frame(r,c)-rest.bonePose[binding.nodes[n]](r,c)));
				}
			}
			if ((points[0].position-anchor).length()>0.00001f) { _status="Composed self/body collision moved the pinned chain anchor"; return false; }
			debug("HD dog chain self response: PASS: deliberate fold on original 9-node chain separates %.4f to %.4f units (%u flagged nodes), source history retained; 240 force/stretch/self/body steps, %u self and %u body node-step contacts, fixed anchor; scene collision and skinned-frame publication still pending",foldedBefore,foldedAfter,foldContacts,selfContacts,bodyContacts);
			if (frameError>0.001f || frameChange<0.1f) { _status="Original chain frames failed to follow solved directions or remained in bind pose"; return false; }
			if (!chain.nodes.back().flags[2]) for (uint r=0;r<4;++r) for (uint c=0;c<3;++c) if (chainFrames.back().frame(r,c)!=chainFrames[chainFrames.size()-2].frame(r,c)) return false;
			debug("HD dog chain frames: PASS: original 9-node rest directions, parent reference axes, 240 composed steps; maximum solved-direction error %.7f, frame change %.4f, positions retained and source tail mode; model-bone callback and skinned publication still pending",frameError,frameChange);
			Common::File balconyFile; ArcIndex balconyArchive; SceneMesh balconyCollision;
			if (!balconyFile.open(Common::FSNode(game.join("nativePC/arc/room/st02/r203.arc")))) { _status="Original balcony archive is absent for scene geometry verification"; return false; }
			if (!balconyArchive.load(balconyFile,_status)) return false;
			for (uint entry=0;entry<balconyArchive.entries().size();++entry) {
				if (balconyArchive.entries()[entry].path!="room\\sbc\\st02\\r203\\r203") continue;
				Common::Array<byte> data; if (!balconyArchive.readEntry(balconyFile,entry,data,_status) || !decodeCollisionMesh(data,balconyCollision,_status)) return false;
			}
			uint maskCounts[8]={}; bool retainedEdgeFour=false;
			for (const SceneTriangle &triangle:balconyCollision.triangles) {
				++maskCounts[collisionEdgeMask(triangle)];
				for (uint n=0;n<3;++n) if (triangle.collisionEdges[n]==4) retainedEdgeFour=true;
			}
			const uint expectedMasks[]={0,28,7,38,21,39,3,5};
			for (uint n=0;n<8;++n) if (maskCounts[n]!=expectedMasks[n]) { _status="Original balcony SBC edge-byte profile changed"; return false; }
			if (!retainedEdgeFour) { _status="Original SBC edge bytes lost their non-bit-1 flags"; return false; }
			uint floorTriangles=0,triangleQueries=0,triangleContacts=0,planeQueries=0,planeCrossings=0,finiteQueries=0,finiteHits=0,edgeQueries=0;
			uint authoredQueries=0,authoredHits=0,authoredEdgeQueries=0,authoredEdgeHits=0;
			for (const SceneTriangle &triangle:balconyCollision.triangles) {
				Math::Vector3d vertices[3]; for (uint c=0;c<3;++c) vertices[c]=balconyCollision.vertices[triangle.vertex[c]];
				Math::Vector3d normal=Math::Vector3d::crossProduct(vertices[1]-vertices[0],vertices[2]-vertices[0]);
				const float area=normal.length(); if (area<0.01f) continue;
				normal/=area; if (fabsf(normal.y())<0.7f) continue;
				const Math::Vector3d center=(vertices[0]+vertices[1]+vertices[2])/3;
				++floorTriangles;
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) for (uint side=0;side<2;++side) for (uint overlap=0;overlap<2;++overlap) {
					const float radius=chain.nodes[radiusIndex].radius,distance=overlap ? radius*0.5f : radius+2;
					const Math::Vector3d direction=normal*(side ? -1 : 1),position=center+direction*distance;
					SphereTriangleContact contact; TriangleDistance nearest;
					if (!sphereTriangleContact(vertices,position,radius,contact) || !pointTriangleDistance(vertices,position,nearest) ||
					    contact.hit!=(overlap!=0) || fabsf(contact.separation-(distance-radius))>0.02f ||
					    Math::Vector3d::dotProduct(contact.normal,direction)>-0.99f) { _status="Original balcony triangle static contact failed its face/side/radius check"; return false; }
					++triangleQueries; if (contact.hit) ++triangleContacts;
				}
				CollisionPlane plane; plane.normal=normal; plane.offset=-Math::Vector3d::dotProduct(normal,vertices[0]);
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) for (uint side=0;side<2;++side) for (uint variant=0;variant<3;++variant) {
					const float radius=chain.nodes[radiusIndex].radius;
					const Math::Vector3d direction=normal*(side ? -1 : 1),position=center+direction*(radius+5);
					const Math::Vector3d movement=direction*(variant==0 ? -20 : variant==1 ? 20 : -2);
					SphereSweepContact contact;
					if (!sweepSpherePlane(plane,position,radius,movement,contact) || contact.hit!=(variant==0) ||
					    fabsf(contact.travel-(variant==1 ? -5 : 5))>0.02f || fabsf(Math::Vector3d::dotProduct(plane.normal,contact.point)+plane.offset)>0.02f ||
					    Math::Vector3d::dotProduct(contact.normal,direction)>-0.99f || contact.separation!=0) { _status="Original balcony plane sweep failed its crossing/miss/travel check"; return false; }
					++planeQueries; if (contact.hit) ++planeCrossings;
					SphereSweepContact finite; bool finiteHit=false;
					if (!sweepSphereTriangle(vertices,normal,position,radius,movement,7,finite,finiteHit) || finiteHit!=(variant==0)) { _status="Original finite balcony triangle sweep disagreed with its interior crossing/miss"; return false; }
					++finiteQueries; if (finiteHit) ++finiteHits;
				}
				const Math::Vector3d sourceNormal=triangle.surfaceNormal;
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) for (uint variant=0;variant<4;++variant) {
					const float radius=chain.nodes[radiusIndex].radius;
					const Math::Vector3d position=center+sourceNormal*((variant==3 ? -1 : 1)*(radius+5));
					const Math::Vector3d movement=sourceNormal*(variant==0 ? -20 : variant==2 ? -2 : 20);
					SphereSweepContact contact; contact.point=Math::Vector3d(19,23,29); contact.normal=Math::Vector3d(0.1f,0.2f,0.3f); contact.separation=31; contact.travel=37; contact.hit=true;
					bool hit=true,changed=true;
					if (!querySphereTriangle(vertices,triangle,position,radius,movement,contact,hit,changed) || hit!=(variant==0) ||
					    (hit && (changed || fabsf(contact.travel-5)>0.02f)) ||
					    ((variant==1 || variant==3) && (contact.point!=Math::Vector3d(19,23,29) || contact.travel!=37 || !changed))) {
						_status="Original authored balcony scene query lost side/movement filtering, source normal or miss payload"; return false;
					}
					++authoredQueries; if (hit) ++authoredHits;
				}
				Math::Vector3d outward=Math::Vector3d::crossProduct(vertices[1]-vertices[0],normal);
				const float outwardLength=outward.length(); if (outwardLength<0.0001f) continue;
				outward/=outwardLength;
				const Math::Vector3d midpoint=(vertices[0]+vertices[1])*0.5f;
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) for (uint enabled=0;enabled<2;++enabled) {
					const float radius=chain.nodes[radiusIndex].radius;
					const Math::Vector3d position=midpoint+outward*(radius*0.5f)+normal*(radius+5);
					SphereSweepContact contact; bool hit=false;
					if (!sweepSphereTriangle(vertices,normal,position,radius,normal*-20,enabled ? 7 : 0,contact,hit) || hit!=(enabled!=0)) { _status="Original balcony finite-edge capsule or disabled-seam check failed"; return false; }
					++edgeQueries; ++finiteQueries; if (hit) ++finiteHits;
				}
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) {
					const float radius=chain.nodes[radiusIndex].radius;
					const Math::Vector3d position=midpoint+outward*(radius*0.5f)+sourceNormal*(radius+5);
					SphereSweepContact contact; bool hit=false,changed=false;
					if (!querySphereTriangle(vertices,triangle,position,radius,sourceNormal*-20,contact,hit,changed)) { _status="Original authored balcony edge scene query failed"; return false; }
					++authoredEdgeQueries; if (hit) ++authoredEdgeHits;
				}
			}
			if (!floorTriangles || triangleContacts*2!=triangleQueries) { _status="Original balcony geometry did not exercise static sphere/triangle contact"; return false; }
			debug("HD dog scene geometry: PASS: original balcony SBC, %u floor triangles, %u two-sided face queries using original chain radii 1/2/5 (%u contacts); static narrow phase only, swept room-query ordering and live scene response still pending",floorTriangles,triangleQueries,triangleContacts);
			if (planeQueries!=floorTriangles*18 || planeCrossings*3!=planeQueries) { _status="Original balcony plane sweeps did not cover expected crossing/miss cases"; return false; }
			debug("HD dog scene plane sweeps: PASS: %u sweeps on original balcony floor planes with radii 1/2/5, %u crossings, separating/short-motion misses, source distance/normal and plane contact; plane-only fixture, finite triangle/scene integration remains separate",planeQueries,planeCrossings);
			if (!edgeQueries || finiteQueries!=planeQueries+edgeQueries) { _status="Finite balcony triangle sweeps did not cover edge approaches"; return false; }
			debug("HD dog scene finite sweeps: PASS: %u original balcony triangle queries, %u hits, %u enabled/disabled-edge approaches with original radii 1/2/5; explicit diagnostic edge masks, scene metadata/filtering/order and live response still pending",finiteQueries,finiteHits,edgeQueries);
			if (authoredQueries!=floorTriangles*12 || authoredHits*4!=authoredQueries || !authoredEdgeHits || authoredEdgeHits==authoredEdgeQueries) { _status="Original scene wrapper did not exercise authored front/back and enabled/disabled edge paths"; return false; }
			debug("HD dog scene authored triangles: PASS: original 141-face SBC edge profile (136 faces with disabled edges), authored normals/radii, %u side/movement queries (%u hits), %u authored-edge approaches (%u hits), missed payload retained; room candidate filtering/order/sliding and live response still pending",authoredQueries,authoredHits,authoredEdgeQueries,authoredEdgeHits);
			// Fold every source face in explicit forward/reverse diagnostic
			// order. Retail BVH traversal and category filtering are separate.
			CollisionSurfaceRules selectionRules; selectionRules.upperY=0.7f; selectionRules.middleY=0.3f; selectionRules.lowerY=-0.3f;
			uint selectionQueries=0,selectionSteps=0,selectionReplacements=0,staticSelections=0;
			for (const SceneTriangle &sample:balconyCollision.triangles) {
				if (fabsf(sample.surfaceNormal.y())<0.7f) continue;
				const Math::Vector3d center=(balconyCollision.vertices[sample.vertex[0]]+balconyCollision.vertices[sample.vertex[1]]+balconyCollision.vertices[sample.vertex[2]])/3;
				for (uint radiusIndex=0;radiusIndex<3;++radiusIndex) for (uint stationary=0;stationary<2;++stationary) for (uint reverse=0;reverse<2;++reverse) {
					const float radius=chain.nodes[radiusIndex].radius;
					const Math::Vector3d position=center+sample.surfaceNormal*(stationary ? radius*0.5f : radius+5);
					const Math::Vector3d movement=stationary ? Math::Vector3d() : sample.surfaceNormal*-20;
					CollisionTriangleSelection selection; uint selected=balconyCollision.triangles.size();
					for (uint index=0;index<balconyCollision.triangles.size();++index) {
						const uint source=reverse ? balconyCollision.triangles.size()-1-index : index;
						const SceneTriangle &candidate=balconyCollision.triangles[source];
						Math::Vector3d vertices[3]; for (uint c=0;c<3;++c) vertices[c]=balconyCollision.vertices[candidate.vertex[c]];
						bool accepted=false;
						if (!accumulateSphereTriangle(vertices,candidate,position,radius,movement,selectionRules,0,0.01f,true,selection,accepted)) { _status="Original balcony SBC candidate accumulation refused source geometry"; return false; }
						++selectionSteps; if (accepted) { selected=source; ++selectionReplacements; }
					}
					if (!selection.hit || selected>=balconyCollision.triangles.size() || !selection.contact.hit || selection.sweep.fraction<0 || selection.sweep.fraction>1 ||
					    selection.sweep.category!=balconyCollision.triangles[selected].collisionFlags || selection.plane.normal!=balconyCollision.triangles[selected].surfaceNormal ||
					    (stationary && (selection.sweep.fraction!=0 || selection.contact.separation>=0 || selection.backSide))) {
						_status="Original balcony ordered contact lost selected source category/normal, overlap priority or hit"; return false;
					}
					++selectionQueries; if (stationary) ++staticSelections;
				}
			}
			if (!selectionQueries || selectionSteps!=selectionQueries*balconyCollision.triangles.size() || staticSelections*2!=selectionQueries) { _status="Original balcony ordered queries did not cover moving and static states"; return false; }
			debug("HD dog scene selection: PASS: %u full 141-face queries, %u candidate steps, %u replacements, %u static results; actual source categories/normals/edge flags, chain radii 1/2/5, explicit forward/reverse orders and diagnostic normal rules; retail filtering/BVH order/sliding and live chain response still pending",selectionQueries,selectionSteps,selectionReplacements,staticSelections);
			// Exercise the actual dual-channel enemy pose path. This is an
			// asset/controller diagnostic, not campaign encounter activation.
			if (model.motions.size()<=6 || model.motions[3].frames!=15 || model.motions[5].frames!=15 || model.motions[6].frames!=15) return false;
			uint checked=0,changedPixels=0; float largestArc=0;
			for (uint turn=5;turn<=6;++turn) {
				EnemyActor actor; actor.motion=3; actor.frame=4; actor.secondaryMotion=turn; actor.secondaryFrame=9;
				Common::Array<Math::Vector3d> endpoints[2];
				if (!posePlayer(model.mesh,model.bones,&model.motions[3],4,endpoints[0],_status) ||
				    !posePlayer(model.mesh,model.bones,&model.motions[turn],9,endpoints[1],_status)) return false;
				uint32 poseHashes[3]={};
				for (uint step=0;step<3;++step) {
					actor.secondaryWeight=step==2 ? 255 : step==1 ? 128 : 0;
					if (!poseEnemy(model,actor,_status) || actor.pose.size()!=endpoints[0].size()) return false;
					for (uint v=0;v<actor.pose.size();++v) {
						const Math::Vector3d &p=actor.pose[v];
						if (!(fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000)) return false;
						if (step!=1 && (p-endpoints[step==2][v]).length()>0.001f) { _status="Dog blend endpoint changed the original clip pose"; return false; }
						if (step==1) largestArc=MAX(largestArc,(p-(endpoints[0][v]+(endpoints[1][v]-endpoints[0][v])*(128*0.003921568859368563f))).length());
					}
					Graphics::Surface image; image.create(600,600,Graphics::PixelFormat::createFormatRGBA32()); image.fillRect(image.getRect(),0);
					for (uint i=0;i<depth.size();++i) depth[i]=1;
					drawPlayer(image,model.mesh,RoomProjection(camera,600,600,5,3000),Math::Vector3d(),0,depth,&model.materials,&model.textures,&actor.pose);
					uint visible=0;
					for (uint i=0;i<depth.size();++i) { if (depth[i]<1) ++visible; poseHashes[step]=poseHashes[step]*33+READ_UINT32(image.getBasePtr(i%600,i/600)); }
					if (ConfMan.hasKey("hd_transition_capture")) {
						const Common::String name=Common::String::format("em002-walk-%u-%u.png",turn,actor.secondaryWeight);
						Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
						if (!out || !Image::writePNG(*out,image)) { image.free(); return false; }
					}
					image.free(); if (!visible) { _status="Blended dog did not render"; return false; } ++checked;
				}
				if (poseHashes[0]==poseHashes[1] || poseHashes[1]==poseHashes[2] || poseHashes[0]==poseHashes[2]) { _status="Dog blend did not change visible pixels"; return false; }
				++changedPixels;
			}
			if (largestArc<0.01f) { _status="Dog bone blend behaved like a vertex cross-fade"; return false; }
			debug("HD dog blend: PASS: %u original walk/left/right poses at independent phases and byte weights 0/128/255; %u changing rendered sequences; %.3f units from vertex interpolation; no campaign actor/flags changed",checked,changedPixels,largestArc);
		}
	}
	debug("HD enemy assets: PASS: %u models and %u common clips sampled; campaign selection, AI and combat remain pending",uint(ARRAYSIZE(names)),clips);
	return true;
}
} // namespace HD
} // namespace Reevengi
