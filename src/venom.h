#pragma once
// Venom Overdrive: bounded effects, the full chainsaw, Kralle X legal marks, player arrows and the bass meter.
// Every effect is cosmetic: it is created from a finished move, never waits, and a newer move shortens it.
struct Fx{int kind=0;float x=0,y=0,u=0,v=0;long long at=0;int ms=0;float ax=0,ay=0;C tone=0;int variant=0,np=0;float px[8]={},py[8]={};}; // ax,ay: where the attacker came from; px,py: a jump path
enum{FX_SAW=1,FX_MATE=2,FX_PROMO=3,FX_CHECK=4,FX_IMPACT=5,FX_VIAL,FX_WINGS,FX_RIFT,FX_CROWN,FX_DUEL,
 FX_SHIV,FX_SEAL,FX_RAM,FX_SHADOW,FX_ROYAL,FX_SPEAR,FX_SLASH,FX_FLAME,FX_SPIRIT,FX_CHAIN,FX_RIPPLE,FX_FLIP,FX_FRACTURE}; // one identity per attacking piece
Fx fxs[8];int fxNext=0; // at most eight at once; the oldest is overwritten
void addFx(int kind,float x,float y,float u,float v,int ms){
 long long t=now();
 for(auto&f:fxs)if(f.ms&&t-f.at>15&&t-f.at<f.ms&&f.kind!=FX_MATE&&f.ms-(t-f.at)>140)f.ms=int(t-f.at)+140; // bullet: never pile up
 fxs[fxNext]={kind,x,y,u,v,t,ms};fxNext=(fxNext+1)%8;
}
void pushFx(Fx f){Fx keep=f;addFx(f.kind,f.x,f.y,f.u,f.v,f.ms);fxs[(fxNext+7)%8]=keep;fxs[(fxNext+7)%8].at=now();} // a full event slot, same bounded pool
bool fxActive(){long long t=now();for(auto&f:fxs)if(f.ms&&t-f.at<f.ms)return true;return false;}
void clearFx(){for(auto&f:fxs)f.ms=0;}

// The chainsaw: engine housing, two handles, a guide bar and a chain that runs around it.
// Drawn along +x from the bar root at (x,y); s is the bar length in pixels; phase moves the chain.
void chainsaw(float x,float y,float deg,float s,float phase,C energy){
 auto z=g->Save();g->TranslateTransform(x,y);g->RotateTransform(deg);g->ScaleTransform(s/100,s/100);
 ln(0,0,96,0,energy,16,46); // venom energy around the bar
 poly({{-3,-8},{93,-7},{100,-3.5f},{102,0},{100,3.5f},{93,7},{-3,8}},0xa7afb8,obsidian,2.2f); // guide bar
 ln(6,0,86,0,0x5f6872,2.2f);for(int r=0;r<4;r++)dot(16+r*20,0,1.6f,obsidian);
 float run=fmodf(phase,1.f)*9;
 for(int i=0;i<12;i++){float a=-3+i*9+run;if(a>92)continue; // cutters along the top run forward, the bottom run returns
  poly({{a,-7.5f},{a+3,-13},{a+7,-12},{a+6,-7.5f}},i%2?0xfff3d6:energy,obsidian,1);
  float b=93-i*9-run;if(b<-3)continue;
  poly({{b,7.5f},{b-3,13},{b-7,12},{b-6,7.5f}},i%2?energy:0xfff3d6,obsidian,1);}
 poly({{-52,-17},{-8,-19},{-1,-11},{-1,11},{-8,17},{-46,18},{-56,8},{-56,-8}},0x1b1f24,obsidian,2.4f); // engine housing
 poly({{-44,-12},{-12,-13},{-8,-6},{-46,-5}},energy); // venom stripe
 for(int v=0;v<3;v++){ln(-40+v*8,4,-36+v*8,12,v%2?0x3d8cff:0xe8463a,2.4f);} // eye-coloured vents
 poly({{-1,-20},{4,-20},{3,-32},{-3,-30}},0x2a2f36,obsidian,1.5f); // hand guard
 {G::Pen h(color(obsidian),8);G::Pen c(color(0x353b44),4.6f); // top handle and rear handle
  G::PointF top[]={{-44,-17},{-38,-33},{-18,-35},{-8,-19}},rear[]={{-56,-6},{-80,-8},{-82,10},{-56,11}};
  g->DrawLines(&h,top,4);g->DrawLines(&c,top,4);g->DrawLines(&h,rear,4);g->DrawLines(&c,rear,4);}
 dot(-20,1,4.5f,0xfff3d6,obsidian,1.5f);
 for(int k=0;k<6;k++){float a=(hsh(int(phase*37)+k*7)-.5f)*1.6f,l=8+16*hsh(int(phase*53)+k); // sparks at the nose
  ln(102,0,102+cosf(a)*l,sinf(a)*l,k%2?0xffd84a:0xfff3d6,1.4f,220);}
 g->Restore(z);
}
float easeOut(float t){t=clamp(t,0.f,1.f);return 1-(1-t)*(1-t)*(1-t);}
#include "spectacle.h"
void drawFx(){
 if(!effects()||menu||view>=0||!choice.empty())return; // never over a dialog or an earlier position
 long long t=now();float d=unit();auto clip=g->Save();g->SetClip(G::RectF(BX-6,BY-6,BW+12,BW+12)); // effects stay on the board
 for(auto&f:fxs){if(!f.ms||t-f.at>=f.ms)continue;float z=(t-f.at)/float(f.ms);
  if(f.kind>=FX_VIAL){vignette(f,z,d);continue;}
  if(f.kind==FX_SAW){ // a short slash through the capture square; the saw passes and leaves
   float e=easeOut(z),ax=f.x-d*1.15f,ay=f.y-d*.95f,bx=f.x+d*1.15f,by=f.y+d*.95f,px=ax+(bx-ax)*e,py=ay+(by-ay)*e;
   float deg=atan2f(by-ay,bx-ax)*57.2958f;
   ln(ax+(bx-ax)*max(0.f,e-.55f),ay+(by-ay)*max(0.f,e-.55f),px,py,0xe8463a,3.5f,int(200*(1-z)));
   ln(ax+(bx-ax)*max(0.f,e-.55f),ay+(by-ay)*max(0.f,e-.55f),px,py,0x3d8cff,1.4f,int(230*(1-z)));
   chainsaw(px-cosf(deg/57.2958f)*d*.95f,py-sinf(deg/57.2958f)*d*.95f,deg,d*.95f,z*7,venom);
  }else if(f.kind==FX_MATE){ // two saws cross over the king and cut a Kralle X
   for(int s:{-1,1}){float e=easeOut(min(1.f,z*1.6f)),ang=(s<0?45:135)*.0174533f,R=d*1.6f;
    float ax=f.x-cosf(ang)*R,ay=f.y-sinf(ang)*R,px=ax+cosf(ang)*R*2*e,py=ay+sinf(ang)*R*2*e;
    ln(ax,ay,px,py,obsidian,9,int(230*(1-z)));ln(ax,ay,px,py,s<0?0xe8463a:0x3d8cff,5,int(240*(1-z)));
    if(z<.7f)chainsaw(px-cosf(ang)*d*.8f,py-sinf(ang)*d*.8f,ang*57.2958f,d*.8f,z*11+s,red);}
   arc(f.x,f.y,d*(.5f+z*.9f),0,360,red,6*(1-z)+1,int(200*(1-z)));
  }else if(f.kind==FX_PROMO){ // a venom spiral climbs the square
   C pt=f.tone?f.tone:mint;for(int i=0;i<10;i++){float a=i*.628f+z*9,r=d*(.3f+.25f*z);ln(f.x+cosf(a)*r,f.y+sinf(a)*r-z*d*.3f,f.x+cosf(a+.3f)*r,f.y+sinf(a+.3f)*r-z*d*.3f,i%2?pt:0xfff3d6,2.4f,int(230*(1-z)));}
  }else if(f.kind==FX_CHECK){ // razor ring closes on the king
   float r=d*(.95f-.4f*easeOut(z));for(int i=0;i<16;i++){float a=i*.3927f+z*2;
    ln(f.x+cosf(a)*r,f.y+sinf(a)*r,f.x+cosf(a+.2f)*(r-6),f.y+sinf(a+.2f)*(r-6),i%2?red:0xfff3d6,2,int(220*(1-z)));}
  }else if(f.kind==FX_IMPACT){ // impact frame: speed lines, no flash
   for(int i=0;i<18;i++){float a=hsh(i*31)*tau,r0=d*(.6f+z*1.2f),r1=r0+d*.5f*(1-z);
    ln(f.x+cosf(a)*r0,f.y+sinf(a)*r0,f.x+cosf(a)*r1,f.y+sinf(a)*r1,i%3?0xfff3d6:ember,2.2f*(1-z)+.5f,int(170*(1-z)));}
  }
 }
 g->Restore(clip);
}
// Serrated ring around the plasma eye: idles slowly, spins up on decisive events.
float sawSpin=0;long long sawLast=0;
void eyeSaw(){
 if(!effects()||menu||lens.size<=0)return;
 long long t=now();float dt=sawLast?min(80LL,t-sawLast)/1000.f:0;sawLast=t;
 float boost=surgeType?max(0.f,1-(t-surgeAt)/(surgeType==4?2400.f:900.f)):0;
 sawSpin=fmodf(sawSpin+dt*(18+(surgeType==4?520:220)*boost),360.f);
 float R=lens.size*.425f,a0=sawSpin*.0174533f;int teeth=animMs==180?36:24;
 arc(lens.x,lens.y,R,0,360,0x303339,6,240);
 for(int i=0;i<teeth;i++){float a=a0+i*tau/teeth,c=cosf(a),s=sinf(a),c2=cosf(a+.11f),s2=sinf(a+.11f);
  float r=R+(i%3?5:9)+4*boost,u=lens.x+cosf(a+.155f)*r,v=lens.y+sinf(a+.155f)*r;
  poly({{lens.x+c*R,lens.y+s*R},{u,v},{lens.x+c2*(R+2),lens.y+s2*(R+2)},{lens.x+c2*R,lens.y+s2*R}},i%2?0xf74d32:0x448ffa);
  if(i%3==0)ln(lens.x+c*R,lens.y+s*R,u,v,skin,1.25f);}
 arc(lens.x,lens.y,R-1,0,360,obsidian,2.5f,200);
}

// Kralle X: the legal-move mark. Red and blue diagonal strokes (the two eyes), dark outline, ivory core.
void kralleX(float x,float y,float d,bool strong){
 float r=d*(strong?.19f:.16f),w=strong?6.f:4.6f;
 box(x-d/2,y-d/2,d,d,0x3d8cff,22);
 ln(x-r,y-r,x+r,y+r,obsidian,w+4);ln(x-r,y+r,x+r,y-r,obsidian,w+4);
 ln(x-r,y-r,x+r,y+r,0xe8463a,w);ln(x-r,y+r,x+r,y-r,0x3d8cff,w);
 dot(x,y,d*.055f,0xfff3d6,obsidian,1.6f);
}
// Legal capture: fang-shaped frames bite into the occupied square from its corners.
void fangFrame(float x,float y,float d,bool strong){
 float k=d*.24f,e=d*.5f-2,w=strong?4.f:3.f;
 for(int a:{-1,1})for(int b:{-1,1}){float u=x+a*e,v=y+b*e;
  poly({{u,v},{u-a*k,v},{u-a*k*.45f,v-b*k*.28f},{u-a*k*.28f,v-b*k*.45f},{u,v-b*k}},0xe8463a,obsidian,1.6f);
  ln(u-a*k*.2f,v-b*k*.2f,u-a*k*.55f,v-b*k*.55f,0x3d8cff,w*.6f);}
}
// Controller and keyboard focus: a crosshair frame with ticks at the edge midpoints.
void focusFrame(float x,float y,float d,C c){
 border(x+3,y+3,d-6,d-6,obsidian,5);border(x+3,y+3,d-6,d-6,c,2.5f);
 float h=d/2;for(int s:{-1,1}){ln(x+h,y+h+s*(h-3),x+h,y+h+s*(h-14),c,4);ln(x+h+s*(h-3),y+h,x+h+s*(h-14),y+h,c,4);}
}
// Player-drawn arrows: hollow brush strokes with an open chevron head, so they never look like engine advice.
const C annot[]={0xf5b638,0xe8463a,0x3d8cff,0x2fe07a,0xfff3d6};int annotColor=0;
void handArrow(int a,int b,C c){
 float d=unit(),h=d/2;
 if(a==b){G::Pen o(color(obsidian,220),7),p(color(c,235),3.5f);g->DrawEllipse(&o,X(a)+5,Y(a)+5,d-10,d-10);g->DrawEllipse(&p,X(a)+5,Y(a)+5,d-10,d-10);return;}
 float x=X(a)+h,y=Y(a)+h,u=X(b)+h,v=Y(b)+h,L=hypotf(u-x,v-y),dx=(u-x)/L,dy=(v-y)/L,nx=-dy,ny=dx;
 float ex=u-dx*d*.22f,ey=v-dy*d*.22f;
 ln(x,y,ex,ey,obsidian,13,200);ln(x,y,ex,ey,c,8,215);ln(x,y,ex,ey,obsidian,2.5f,170); // hollow: a dark spine
 G::Pen o(color(obsidian,230),9),p(color(c,240),5);o.SetLineJoin(G::LineJoinMiter);p.SetLineJoin(G::LineJoinMiter);
 G::PointF head[]={{ex-dx*14+nx*15,ey-dy*14+ny*15},{u-dx*8,v-dy*8},{ex-dx*14-nx*15,ey-dy*14-ny*15}};
 g->DrawLines(&o,head,3);g->DrawLines(&p,head,3);
 dot(x,y,6,c,obsidian,2);
}

// Bass meter beside the dialogue. Bright solid bars with ivory caps follow the real envelope of the
// sound being played; dim hollow bars are the procedural idle animation; a flat line means muted.

void bassMeter(bool live){
 float cx=230,cy=365;long long t=now();
 bool muted=mute||!volume;
 int crit=0;for(int s:{0,1})if(mode!=2&&!(mode==0&&s==seatAI))crit=max(crit,(int)(leftMs[s]+period<=10000&&activeTime&&!st.end));
 bool playing=!muted&&soundKind>=0&&audioBus.ready&&t-soundAt<audioBus.ms[soundKind];
 for(int j=0;j<16;j++){float x=198+j*4;C c=j<8?0x3d8cff:0xe8463a;
  if(muted){ln(x,cy,x+2,cy,gray,1.2f);continue;}
  float h;
  if(playing&&live){int f=int((t-soundAt)/10)-int(fabsf(j-7.5f)*.7f);float e=f>=0&&f<48?audioBus.env[soundKind][f]:0;
   h=3+24*e*(.55f+volume/220.f);ln(x,cy-h/2,x,cy+h/2,c,2.6f);ln(x,cy-h/2,x,cy-h/2+2,0xfff3d6,2.6f);}
  else{float tt=live?t/1000.f:0;h=3+5*(.5f+.5f*sinf(tt*(crit?7.f:2.1f)+j*.55f))*(crit?2.2f:1);
   ln(x,cy-h/2,x,cy+h/2,crit?red:c,1.2f,crit?230:120);}
 }
 (void)cx;
}
int effectIntensity(){bool fast=activeTime&&tcOf(timeMode).base+tcOf(timeMode).byo<=120;return fast||animMs==50?0:animMs==180?2:1;} // 0 bullet or performance, 1 standard, 2 cinematic
// shared move events. Every confirmed move (Play Kralle, Two Players, Analysis, Kralle Link, tournament boards)
// is described once by a MoveFxEvent and turned into effects here, so all modes look alike. History navigation never
// builds an event (accept() only does when a move was just played), so captures are not replayed while browsing.
// Integration point for later art: add an FX_ kind, draw it in vignette(), choose it in attackStyle().
int attackStyle(const MoveFxEvent&e,C&tone){ // the attacking piece chooses the capture; the captured piece only adds to it
 char a=char(toupper(e.attacker));tone=venom;
 if(e.game==CHESS){
  switch(a){case 'P':tone=hair;return FX_VIAL;case 'N':return FX_WINGS;case 'B':tone=0x9a6bff;return FX_FRACTURE;case 'R':tone=0xd9c7a0;return FX_RAM; // pawn alchemy, knight bats, bishop fracture, rook volcanic
   case 'Q':tone=eyeRed;return FX_SHADOW;case 'K':tone=gold;return FX_ROYAL;} // queen: crimson shadow with cobalt arcs
 }else if(e.game==SHOGI){
  bool p=e.wasPromoted;
  if(p&&(a=='P'||a=='L'||a=='N'||a=='S')){tone=gold;return FX_SEAL;} // tokin and the promoted golds keep the gold general's seal
  switch(a){case 'P':tone=0xfff3d6;return FX_SHIV;case 'L':tone=0x7fd0ff;return FX_SPEAR;case 'N':return FX_WINGS;case 'S':tone=0xdfe6ee;return FX_SLASH;
   case 'G':tone=gold;return FX_SEAL;case 'B':tone=p?0x2fe07a:0x9a6bff;return p?FX_SPIRIT:FX_FRACTURE;case 'R':tone=p?0xff7a2a:0xd9c7a0;return p?FX_FLAME:FX_RAM;case 'K':tone=gold;return FX_ROYAL;}
 }else{
  if(e.jumps>=2){tone=mint;return FX_CHAIN;}
  if(a=='K'){tone=gold;return FX_ROYAL;}
  tone=e.variant%2?0xe8463a:0x3d8cff;return FX_SHIV;
 }
 return FX_IMPACT;
}
int eventSound(const MoveFxEvent&e,int style,C tone){ // one sound family per effect family
 switch(style){case FX_SHIV:return e.game==CHESS?SND_GLASS:e.game==SHOGI?SND_INK:SND_CLACK;case FX_WINGS:return SND_WINGS;
  case FX_SEAL:return tone==gold?SND_GOLD:SND_SWEEP;case FX_FRACTURE:return SND_SWEEP;case FX_RAM:return SND_THUD;case FX_SHADOW:return SND_CLASH;case FX_VIAL:return SND_GLASS;case FX_ROYAL:return SND_ROYAL;
  case FX_SPEAR:return SND_SPEAR;case FX_SLASH:return SND_METAL;case FX_FLAME:return SND_FLAME;case FX_SPIRIT:return SND_SPIRIT;case FX_CHAIN:return SND_CHAIN;}
 return 1;}
void playEvent(const MoveFxEvent&e){
 if(!win)return;
 float d=unit();bool on=e.to>=0&&e.to<81;float x=on?X(e.to)+d/2:BX+BW/2,y=on?Y(e.to)+d/2:BY+BW/2;
 auto kingOf=[&](int side){for(int i=0;i<n*n;i++)if(toupper(st.board[i])=='K'&&owner(st.board[i])==side&&game!=TAL)return i;return -1;};
 auto rel=[&](int sq,float&u,float&v){if(sq>=0&&sq<81){u=(X(sq)+d/2-x)*72/d;v=(Y(sq)+d/2-y)*72/d;}else{u=0;v=-60;}}; // another square, in the effect's own units
 char u=char(toupper(e.captured));bool big=e.game==CHESS?(u=='Q'||u=='R'):e.game==SHOGI?(u=='R'||u=='B'):e.jumps>=2;
 bool fast=e.intensity==0;int life=e.intensity==2?820:560;
 if(e.kind==4){bool decisive=st.end==1||st.end==2;int k=kingOf(st.stm);if(k>=0){x=X(k)+d/2;y=Y(k)+d/2;}
  if(decisive){int stage=duelLevel();addFx(stage?FX_DUEL:FX_MATE,stage?BX+BW/2:x,stage?BY+BW*.36f:y,float(stage),0,stage?1250:1100);
   if(animMs>=100)addFx(FX_CROWN,x,y,0,0,animMs==180?1040:660);}
  if(decisive&&e.attacker!='.'&&e.intensity>0&&effects()){C tn;MoveFxEvent v=e;v.captured='.';int sty=attackStyle(v,tn);float ax=0,ay=-60; // the winning piece signs the result over the beaten king
   int src=e.to>=0&&e.to<81?e.to:e.from;if(src>=0&&src<81){ax=(X(src)+d/2-x)*72/d;ay=(Y(src)+d/2-y)*72/d;if(fabsf(ax)+fabsf(ay)<1)ay=-60;} // from the mating piece toward the king
   if(sty!=FX_CHAIN){Fx f{sty,x,y,0,0,now(),900};f.ax=ax;f.ay=ay;f.tone=tn;f.variant=e.variant+3;pushFx(f);}}
  if(decisive)sound(mode==0?(st.end-1==seatAI?12:11):effects()?10:SND_VICTORY); // the chainsaw only with the saws on screen
  pads.rumble(-1,decisive?.85f:.4f,decisive?380:160);
 }
 if(e.captured!='.'||e.jumps>0){ // the capture itself, chosen by the attacker
  C tone;int style=fast?FX_IMPACT:attackStyle(e,tone);float ax=0,ay=0;rel(e.from,ax,ay);
  Fx f{style,x,y,0,0,now(),fast?155:style==FX_SHADOW||style==FX_FLAME?life+120:life};f.ax=ax;f.ay=ay;f.tone=tone;f.variant=e.variant;
  if(style==FX_CHAIN){f.np=0;for(size_t i=0;i<e.path.size()&&f.np<8;i++){rel(e.path[i],f.px[f.np],f.py[f.np]);f.np++;}rel(e.from,f.ax,f.ay);}
  pushFx(f);
  if(!fast)sound(eventSound(e,style,tone)); // the same identity as the picture: never an unrelated sound
  if(big&&!fast){addFx(FX_IMPACT,x,y,0,0,220);pads.rumble(-1,.55f,140);} // a heavy piece lost: a secondary shock, no extra sound
  else pads.rumble(-1,.22f,60);
 }
 if((e.kind==2||e.promoted)&&!fast&&e.captured=='.'&&!e.jumps)sound(e.game==SHOGI?SND_FLIP:SND_CROWN);
 if(e.kind==2||e.promoted){ // promotion: chess spiral, shogi card flip, checkers crown
  int style=e.game==SHOGI?FX_FLIP:e.game==TAL?FX_CROWN:FX_PROMO;
  {char np=e.to>=0&&e.to<81?char(toupper(st.board[e.to])):'Q';Fx f{fast?FX_PROMO:style,x,y,0,0,now(),fast?300:style==FX_CROWN?620:520}; // a chess promotion takes the colour of the piece chosen
   f.tone=e.game!=CHESS?0:np=='Q'?eyeRed:np=='R'?magma:np=='B'?0x9a6bff:np=='N'?0x7379ae:0;pushFx(f);if(e.game==CHESS&&np=='N'&&!fast)addFx(FX_WINGS,x,y,0,0,560);}pads.rumble(-1,.35f,90);}
 if(e.kind==3){int k=kingOf(st.stm);float kx=x,ky=y;if(k>=0){kx=X(k)+d/2;ky=Y(k)+d/2;}addFx(animMs>50&&!fast?FX_RIFT:FX_CHECK,kx,ky,0,0,fast?220:410);pads.rumble(-1,.4f,110);}
 if(e.kind==0&&e.game==SHOGI&&e.from>=81&&!fast){addFx(FX_RIPPLE,x,y,0,0,480);sound(SND_INK);} // a drop from the hand lands like ink
 if(e.kind==5)pads.rumble(-1,.3f,70);
}
void moveEvent(int kind,int square,char taken,int jumps){MoveFxEvent e;e.game=game;e.kind=kind;e.to=square;e.captured=taken;e.jumps=jumps;e.intensity=effectIntensity();playEvent(e);}
