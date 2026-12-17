/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINITEMS_H
#define REEVENGI_HD_CABINITEMS_H
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
bool bindCabinWorldItems(const Common::Array<RoomEvent> &,Common::Array<RoomPickup> &,Common::String &);
bool configureCabinWorldItemAreas(Common::Array<RoomEvent> &,const CampaignFlags &,Common::String &);
bool cabinSpecialItemModel(uint item,Common::String &archive,Common::String &resource);
bool canReachWorldPickup(uint stage,uint room,const RoomEvent &,const Math::Vector3d &,float yaw);
} }
#endif
