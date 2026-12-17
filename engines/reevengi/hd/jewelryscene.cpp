/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::inspectJewelryBox(){
 if(_examineItem!=103 || !_examineOpen || !_inventoryOpen)return false;
 const int face=jewelryBoxFace(_examinePitch,_examineYaw);if(face==-1){_examineNotice="Turn the box to inspect another side.";return true;}
 const auto *text=findMessageById(_itemMessages,face==-2 ? 325:323);
 if(text && showMessage(text->text)){_jewelryQuestion=face;_inventoryOpen=false;}return true;
}
bool ProbeEngine::jewelryDialog(bool accept){
 const int face=_jewelryQuestion;if(face==-1)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 _jewelryQuestion=-1;_dialogPages.clear();_dialogPage=0;_inventoryOpen=true;
 if(!accept || face<0 || face>3 || _examineItem!=103 || _examineSlot>=_progress.inventory.capacity || _progress.inventory.slots[_examineSlot].item!=103)return true;
 uint message=0;
 if(_jewelryButtons&(1U<<face))message=324;
 else {_jewelryButtons|=1U<<face;if(_sound)_sound->confirm();uint count=0;for(uint i=0;i<4;++i)count+=(_jewelryButtons>>i)&1;
  if(count>=3){_jewelryButtons=0;message=326;}
  else if((_jewelryButtons&3)==3){
   auto candidate=_progress;if(!openJewelryBox(candidate,_examineSlot,_jewelryButtons))return true;
   const auto original=_examineModel;if(!loadInventoryIcon(125) || !loadExamineModel(125)){_examineModel=original;_examineNotice="The mask model could not be loaded.";return true;}
   _itemTransformResult=_examineModel;_examineModel=original;_itemTransform=103;_itemTransformFrame=0;_examinePitch=_examineYaw=0;_examineNotice="Opening the Jewelry Box...";
  }
 }
 if(message){const auto *text=findMessageById(_itemMessages,message);if(text && showMessage(text->text)){_jewelryQuestion=-2;_inventoryOpen=false;}}
 return true;
}
} }
