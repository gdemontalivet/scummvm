######################################################################
# Unit/regression tests, based on CxxTest.
# Use the 'test' target to run them.
# Edit TESTS and TESTLIBS to add more tests.
#
######################################################################

TESTS        := $(srcdir)/test/common/*.h \
	$(srcdir)/test/common/compression/*.h \
	$(srcdir)/test/common/formats/*.h \
	$(srcdir)/test/audio/*.h \
	$(srcdir)/test/math/*.h \
	$(srcdir)/test/image/*.h
TEST_LIBS    :=

ifdef POSIX
TEST_LIBS += test/system/null_osystem.o \
	backends/fs/posix/posix-fs-factory.o \
	backends/fs/posix/posix-fs.o \
	backends/fs/posix/posix-iostream.o \
	backends/fs/abstract-fs.o \
	backends/fs/stdiostream.o \
	backends/modular-backend.o
endif

ifdef WIN32
TEST_LIBS += test/system/null_osystem.o \
	backends/fs/windows/windows-fs-factory.o \
	backends/fs/windows/windows-fs.o \
	backends/fs/abstract-fs.o \
	backends/fs/stdiostream.o \
	backends/modular-backend.o \
	backends/platform/sdl/win32/win32_wrapper.o
endif

ifdef USE_TINYGL
TESTS += $(srcdir)/test/graphics/tinygl*.h
endif

# libcommon needs libformats and libformats needs libcommon: so libcommon is put twice
TEST_LIBS +=	audio/libaudio.a math/libmath.a common/libcommon.a common/formats/libformats.a common/compression/libcompression.a common/libcommon.a image/libimage.a graphics/libgraphics.a

ifeq ($(ENABLE_REEVENGI), STATIC_PLUGIN)
	TEST_LIBS += engines/reevengi/hd/kitchen.o engines/reevengi/hd/ambientinsect.o
	TEST_LIBS += engines/reevengi/hd/corpsememory.o
	TEST_LIBS += engines/reevengi/hd/yawnheadbind.o engines/reevengi/hd/yawncapture.o engines/reevengi/hd/actorcapturelink.o engines/reevengi/hd/actorremoval.o engines/reevengi/hd/actorbodypost.o engines/reevengi/hd/actorframe20.o
	TEST_LIBS += engines/reevengi/hd/libraryyawn.o engines/reevengi/hd/playerclimb.o engines/reevengi/hd/statuer20c.o engines/reevengi/hd/socketr11a.o engines/reevengi/hd/soundwavebindings.o
	TEST_LIBS += engines/reevengi/hd/cabinr314.o engines/reevengi/hd/poolr301.o engines/reevengi/hd/residence402.o engines/reevengi/hd/residence406.o engines/reevengi/hd/movablepushsource.o engines/reevengi/hd/movablepushpostsource.o engines/reevengi/hd/playerpush.o engines/reevengi/hd/playerpushanchor.o engines/reevengi/hd/movableboxscene.o engines/reevengi/hd/movableboxactors.o engines/reevengi/hd/poolcrank.o engines/reevengi/hd/cabinnativelife.o engines/reevengi/hd/cabinnativepost.o engines/reevengi/hd/actordeltalist.o engines/reevengi/hd/crankprop.o engines/reevengi/hd/nativeexecution.o engines/reevengi/hd/crankequipment.o engines/reevengi/hd/ordinarybody.o
	TEST_LIBS += engines/reevengi/hd/cabinmotion.o engines/reevengi/hd/cabinordinarypose.o engines/reevengi/hd/cabintransition.o engines/reevengi/hd/cabinrootloop.o engines/reevengi/hd/cabinmirror.o engines/reevengi/hd/cabinmirrorassets.o engines/reevengi/hd/cabinposecache.o engines/reevengi/hd/cabinplayerassets.o engines/reevengi/hd/cabinplayermotion.o engines/reevengi/hd/cabinplayercontrol.o engines/reevengi/hd/cabinplayercontrolpose.o engines/reevengi/hd/cabinboneworld.o engines/reevengi/hd/cabinleggraph.o engines/reevengi/hd/cabinleglifecycle.o engines/reevengi/hd/cabinplayerhierarchy.o engines/reevengi/hd/lisabody.o engines/reevengi/hd/lisabodypair.o engines/reevengi/hd/lisabodyqueries.o engines/reevengi/hd/lisabodyframe.o engines/reevengi/hd/cabinmslaudio.o
	TEST_LIBS += engines/reevengi/hd/capsulepair.o
	TEST_LIBS += engines/reevengi/hd/lisaactor.o engines/reevengi/hd/lisamath.o engines/reevengi/hd/cabinchildcontrol.o engines/reevengi/hd/cabinchildpresentation.o engines/reevengi/hd/cabinchildsweeps.o
	TEST_LIBS += engines/reevengi/hd/sourceeuler.o engines/reevengi/hd/sourceeuler_cabin.o
	TEST_LIBS += engines/reevengi/hd/sourceworld.o
	TEST_LIBS += engines/reevengi/hd/sourceeuler_read.o
	TEST_LIBS += engines/reevengi/hd/sourcebounds.o
	TEST_LIBS += engines/reevengi/hd/sourcecurve.o engines/reevengi/hd/lisamslaudio.o
	TEST_LIBS += engines/reevengi/hd/lisacurves.o
	TEST_LIBS += engines/reevengi/hd/lisaplayerhit.o
	TEST_LIBS += engines/reevengi/hd/cabinlegik.o engines/reevengi/hd/cabinlegmath.o engines/reevengi/hd/cabinleggather.o engines/reevengi/hd/cabinlegcommit.o engines/reevengi/hd/cabinlegapply.o engines/reevengi/hd/cabinlegsolver.o
	TEST_LIBS += engines/reevengi/hd/cabinlegheight.o engines/reevengi/hd/cabinplayerlegs.o
	TEST_LIBS += engines/reevengi/hd/collisionrootmotion.o engines/reevengi/hd/collisionresponse.o engines/reevengi/hd/collisionquery.o engines/reevengi/hd/collisionline.o engines/reevengi/hd/collisionlineframe.o engines/reevengi/hd/collisionlinebounds.o engines/reevengi/hd/collisionlinequery.o engines/reevengi/hd/collisionextended.o engines/reevengi/hd/collisionlinecustom.o engines/reevengi/hd/collisionlinemodel.o engines/reevengi/hd/collisionlinescene.o engines/reevengi/hd/collisionlinescenepublish.o engines/reevengi/hd/weaponvisibility.o engines/reevengi/hd/collisionqueryframe.o engines/reevengi/hd/collisionproxy.o engines/reevengi/hd/collisionframe.o engines/reevengi/hd/roomcollision.o engines/reevengi/hd/collisionregistrymutation.o engines/reevengi/hd/collisionregistry.o engines/reevengi/hd/collisionrecovery.o engines/reevengi/hd/collisionmotion.o engines/reevengi/hd/collisionslide.o engines/reevengi/hd/collisiontree.o engines/reevengi/hd/map.o engines/reevengi/hd/armory.o engines/reevengi/hd/gallery.o engines/reevengi/hd/filereferences.o engines/reevengi/hd/specimen.o engines/reevengi/hd/specimenbeerelease.o engines/reevengi/hd/beeflight.o engines/reevengi/hd/bee.o engines/reevengi/hd/beeactions.o engines/reevengi/hd/beecombat.o engines/reevengi/hd/beescenequeries.o engines/reevengi/hd/beebody.o engines/reevengi/hd/beecapture.o engines/reevengi/hd/enemycooldowns.o engines/reevengi/hd/motionframeevent.o engines/reevengi/hd/motionsignals.o engines/reevengi/hd/motionsignalframe.o engines/reevengi/hd/motionsignalinterval.o engines/reevengi/hd/motionrefresh.o engines/reevengi/hd/motionbinding.o engines/reevengi/hd/tiger.o engines/reevengi/hd/greenhouse.o engines/reevengi/hd/greenhousewater.o engines/reevengi/hd/bathroom.o engines/reevengi/hd/fireplace.o engines/reevengi/hd/shotgun.o engines/reevengi/hd/ambience.o engines/reevengi/hd/pickupglint.o engines/reevengi/hd/itembox.o engines/reevengi/hd/fuelrefill.o engines/reevengi/hd/outside.o engines/reevengi/hd/roomgeometry.o engines/reevengi/hd/roomdoors.o engines/reevengi/hd/yawn.o engines/reevengi/hd/yawnweapon.o engines/reevengi/hd/yawnweaponframe.o engines/reevengi/hd/yawncontact.o engines/reevengi/hd/playercontact.o engines/reevengi/hd/playerhitingress.o engines/reevengi/hd/yawnbody.o engines/reevengi/hd/yawncontrol.o engines/reevengi/hd/yawnseparation.o engines/reevengi/hd/yawnactor.o engines/reevengi/hd/yawnscenequery.o engines/reevengi/hd/yawnsphere.o engines/reevengi/hd/routeactorbox.o engines/reevengi/hd/routeactorregistry.o engines/reevengi/hd/routeactorquery.o engines/reevengi/hd/atticrouteactors.o engines/reevengi/hd/yawnclearance.o engines/reevengi/hd/motionchannelclock.o engines/reevengi/hd/motioncontroller.o engines/reevengi/hd/motionresources.o engines/reevengi/hd/motionassignment.o engines/reevengi/hd/motionmodelupdate.o engines/reevengi/hd/motionrootsample.o engines/reevengi/hd/atticentry.o engines/reevengi/hd/playerdirectdamage.o
	TEST_LIBS += engines/reevengi/hd/inventorynavigation.o engines/reevengi/hd/inventorypulse.o engines/reevengi/hd/diningclock.o engines/reevengi/hd/gamepad.o engines/reevengi/hd/difficulty.o
	TEST_LIBS += engines/reevengi/hd/keeper.o engines/reevengi/hd/artroom.o engines/reevengi/hd/corridor.o engines/reevengi/hd/crow.o engines/reevengi/hd/crowflight.o engines/reevengi/hd/crowtarget.o engines/reevengi/hd/crowroute.o engines/reevengi/hd/pianostory.o engines/reevengi/hd/cupboard.o engines/reevengi/hd/hallwindow.o engines/reevengi/hd/hallwindowevent.o engines/reevengi/hd/hallwindowtasks.o engines/reevengi/hd/darkroomstate.o engines/reevengi/hd/push.o engines/reevengi/hd/richard.o engines/reevengi/hd/armor.o engines/reevengi/hd/capture.o engines/reevengi/hd/opening.o engines/reevengi/hd/handgun.o
	TESTS += $(srcdir)/test/engines/reevengi/*.h
	TEST_LIBS += engines/reevengi/hd/cresttombs.o engines/reevengi/hd/combat.o engines/reevengi/hd/weapon.o engines/reevengi/hd/enemycombat.o engines/reevengi/hd/enemyidle.o engines/reevengi/hd/graveyard.o engines/reevengi/hd/cryptchains.o engines/reevengi/hd/dog.o engines/reevengi/hd/chain.o engines/reevengi/hd/chainlifecycle.o engines/reevengi/hd/collision.o engines/reevengi/hd/timeline.o engines/reevengi/hd/timing.o engines/reevengi/hd/subtitle.o engines/reevengi/hd/shader.o engines/reevengi/hd/pipeline.o engines/reevengi/hd/binding.o engines/reevengi/hd/vertex.o engines/reevengi/hd/modelstream.o engines/reevengi/hd/modeluniform.o engines/reevengi/hd/mfx.o engines/reevengi/hd/scene.o engines/reevengi/hd/backdrop.o engines/reevengi/hd/cinematic.o
	TEST_LIBS := engines/reevengi/hd/hallfloor.o engines/reevengi/hd/font.o engines/reevengi/hd/enemy.o engines/reevengi/hd/enemychain.o engines/reevengi/hd/doortransition.o engines/reevengi/hd/customroom.o engines/reevengi/hd/saveio.o engines/reevengi/hd/items.o engines/reevengi/hd/shadow.o engines/reevengi/hd/shadowschedule.o engines/reevengi/hd/lighting.o engines/reevengi/hd/lightuniform.o engines/reevengi/hd/sound.o engines/reevengi/hd/vorbis.o engines/reevengi/hd/gameplay.o engines/reevengi/hd/arc.o engines/reevengi/hd/animation.o engines/reevengi/hd/camera.o engines/reevengi/hd/texture.o engines/reevengi/hd/texturedata.o engines/reevengi/hd/sampler.o engines/reevengi/hd/geometry.o engines/reevengi/hd/material.o engines/reevengi/hd/staticrender.o engines/reevengi/hd/render.o engines/reevengi/hd/room.o engines/reevengi/hd/cabinitems.o $(TEST_LIBS)
endif

ifeq ($(ENABLE_WINTERMUTE), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/wintermute/*.h
	TEST_LIBS += engines/wintermute/libwintermute.a
endif

ifeq ($(ENABLE_ULTIMA), STATIC_PLUGIN)
ifdef ENABLE_ULTIMA8
	TESTS += $(srcdir)/test/engines/ultima/ultima8/*/*.h
endif
	TEST_LIBS += engines/ultima/libultima.a
endif

ifeq ($(ENABLE_TWINE), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/twine/*.h
	TEST_LIBS += engines/twine/libtwine.a
endif

#
TEST_FLAGS   := --runner=StdioPrinter --no-std --no-eh
TEST_CFLAGS  := $(CFLAGS) -I$(srcdir)/test/cxxtest
TEST_LDFLAGS := $(LDFLAGS) $(LIBS)
TEST_CXXFLAGS  := $(filter-out -Wglobal-constructors,$(CXXFLAGS))
TEST_CXXFLAGS += -Wno-self-assign-overloaded

ifdef WIN32
TEST_LDFLAGS := $(filter-out -mwindows,$(TEST_LDFLAGS))
endif

ifdef N64
TEST_LDFLAGS := $(filter-out -mno-crt0,$(TEST_LDFLAGS))
endif

ifdef PSP
TEST_LIBS += backends/platform/psp/memory.o \
	backends/platform/psp/mp3.o \
	backends/platform/psp/trace.o
endif

# Enable this to get an X11 GUI for the error reporter.
#TEST_FLAGS   += --gui=X11Gui
#TEST_LDFLAGS += -L/usr/X11R6/lib -lX11


test: test/runner
	./test/runner
test/runner: test/runner.cpp $(TEST_LIBS) copy-dat
	+$(QUIET_CXX)$(LD) $(TEST_CXXFLAGS) $(CPPFLAGS) $(TEST_CFLAGS) -o $@ test/runner.cpp $(TEST_LIBS) $(TEST_LDFLAGS)
test/runner.cpp: $(TESTS) $(srcdir)/test/module.mk
	@mkdir -p test
	$(srcdir)/test/cxxtest/bin/cxxtestgen $(TEST_FLAGS) -o $@ $+

clean: clean-test
clean-test:
	-$(RM) test/runner.cpp test/runner test/engine-data/encoding.dat test/system/null_osystem.o
	-rmdir test/engine-data

test/engine-data/encoding.dat: $(srcdir)/dists/engine-data/encoding.dat
	$(MKDIR) test/engine-data
	$(CP) $(srcdir)/dists/engine-data/encoding.dat test/engine-data/encoding.dat

copy-dat: test/engine-data/encoding.dat

.PHONY: test clean-test copy-dat
