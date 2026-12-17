/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebookcase.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::clearResidenceBookcases(){
 for(auto&book:_residenceBookcases){if(book&&!book->retire(_status))return false;book.reset();}return true;
}
void ProbeEngine::drawResidenceBookcases(Graphics::Surface&surface,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(_customRoom)return;
 bool present=false;for(const auto&book:_residenceBookcases)present|=book&&book->ready();if(!present)return;
 //Runtime props use the same authored actor light mask as the current room
 //player/other dynamic objects. A zero mask selects no lights at all.
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,flash.roomCut,flash.lightGroup,lighting,_status))return;
 for(const auto&book:_residenceBookcases)if(book&&book->ready())drawRoomModelBanded(surface,book->asset(),projection,Math::Vector3d(),0,depth,book->vertices(),book->normals(),lighting,flash);
}
} }
