/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_AMBIENTINSECT_H
#define REEVENGI_HD_AMBIENTINSECT_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct AmbientPoint {float x,y,z;AmbientPoint(float a=0,float b=0,float c=0):x(a),y(b),z(c){}};
struct AmbientQuaternion {float x,y,z,w;AmbientQuaternion(float a=0,float b=0,float c=0,float d=1):x(a),y(b),z(c),w(d){}};
struct AmbientControl {
 AmbientPoint position,home,forward{0,0,1},up{0,1,0},right{1,0,0},contactNormal{0,1,0};
 AmbientQuaternion orientation;
 uint32_t primary=0,phase=0;
 float speed=0,wait=0,turnWait=0,fleeWait=0,fleeDuration=0;
 bool freeSurface=false;
};
struct AmbientControlHost {
 virtual ~AmbientControlHost()=default;
 virtual uint32_t randomWord()=0;
 // Actual4D4C20 fresh profile: optionsF,group(group1 init/group2 move),
 // bucket1,triangleMask100; no owner/notifications. A source miss writes to.
 // False means missing/refused native query, not a successful clear segment.
 virtual bool segment(unsigned group,const AmbientPoint &from,const AmbientPoint &to,
                      AmbientPoint &point,AmbientPoint &normal,bool &hit)=0;
 // Source4EC600 followed69D990 on an existing player; no guessed state label.
 virtual bool playerAction(bool &present,uint32_t &action)=0;
};
float ambientNormalizeHeading(float);
void ambientPackedSinCos(float,float &sine,float &cosine);
void ambientTurn(AmbientControl &,const AmbientQuaternion &); //68FB60
bool ambientAlignNormal(AmbientControl &,const AmbientPoint &before,const AmbientPoint &after); //68F4F0
void ambientConstraintMatrix(const AmbientControl &,float out[16]);
bool initializeAmbientContact(AmbientControl &,AmbientControlHost &); //6903C0 contact part
bool advanceAmbientContact(AmbientControl &,float units,AmbientControlHost &); //68F070
bool advanceAmbientModel(AmbientControl &,float units,AmbientControlHost &); //68F040/EB20/E7C0
} }
#endif
