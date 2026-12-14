#pragma once
#include <array>
#include "lava.h"
struct Hit{float x,y,w,h;int id;};
vector<Hit> hits;
int hit(float x,float y){for(auto h:hits)if(x>=h.x&&y>=h.y&&x<h.x+h.w&&y<h.y+h.h)return h.id;return -1;}
W fillWords(W,const vector<pair<W,W>>&);W sideName(int);W player(int);W resultText();W activityName();
void button(int,W,float,float,float,float,bool=false,float=16);
#include "trim.h"
#include "pressure.h"
void act(int);
void linkBadge();
S rowMove[3];int rowAt=-1,rowPage=-1;VS frameLines,frameMoves;
void bindRows(){
 linePage=clamp(linePage,0,max(0,((int)lines.size()-1)/3));
 const bool valid=mode==2&&!pending&&!failed&&!st.end&&linesAt==cur&&linesFen==st.fen;
 frameLines=valid?lines:VS{};frameMoves=valid?suggested:VS{};
 rowPage=linePage;rowAt=valid?cur:-1;
 for(auto&r:rowMove)r.clear();
}S rowFen; // the suggestion rows as last drawn
#include "tools.h"
void button(int id,W t,float x,float y,float w,float h,bool active,float sz){
 hits.push_back({x,y,w,h,id});
 bevelButton(x,y,w,h,active,hover==id,id);
 float tw=w-8-((id==7||id==352)?30:0);bool two=h>=26&&!fitsLine(t,tw,10,active); // a long translation takes two lines instead of being cut
 txt(t,x+4,y+(two?1:0),tw,h-(two?2:0),sz,active?bg:ink,1,active,two);
}
constexpr float BX=310,BY=110,BW=610;
extern float scale,ox,oy;int viewW=0,viewH=0; // the window in pixels, for the lava beyond the layout's edges
float unit(){return BW/n;}
int boardAt(float x,float y){
 if(x<BX||x>=BX+BW||y<BY||y>=BY+BW)return -1;
 int i=int((x-BX)/unit())+n*int((y-BY)/unit());return rot?n*n-1-i:i;
}
float X(int i){return BX+unit()*((rot?n*n-1-i:i)%n);}
float Y(int i){return BY+unit()*((rot?n*n-1-i:i)/n);}
void arrow(int a,int b,C c){
 float d=unit(),x=X(a)+d/2,y=Y(a)+d/2,u=X(b)+d/2,v=Y(b)+d/2;
 if(a==b){dot(x,y,d*.39,c,c,3,40);return;}
 float h=atan2(v-y,u-x),dx=cos(h),dy=sin(h);
 ln(x,y,u-dx*17,v-dy*17,c,7,210);
 poly({{u,v},{u-22*dx-11*dy,v-22*dy+11*dx},{u-22*dx+11*dy,v-22*dy-11*dx}},c);
}
W sideName(int i){return ux(game==SHOGI?35+i:1+(game==TAL?1-i:i));}
extern W netNames[2];
W player(int i){return netMid>=0||localMid>=0?netNames[i]:mode?sideName(i):i==seatAI?L"Kralle":ux(0);}
W resultText(){
 if(game==SHOGI&&st.end==3&&!st.cause)return L"千日手 · Sennichite ↔";
 if(st.cause>=100){static const int map_[]={X_REP3,X_RULE50,X_REP5,X_RULE75,X_DECLWIN,X_PERPETUAL};int c=st.cause-100;
  if(c<6)return wx(map_[c]);if(c==6)return ux(8);if(c==7)return ux(9);if(c==8)return tr(37);if(c==9)return ux(5);return wx(X_LOST);}
 if(flag)return tr(37);if(game==TAL&&st.cause==7)return ux(7)+L" · 40 + 40";if(st.cause)return ux(st.cause);if(reason)return ux(reason);
 if(st.legal.empty())return ux(game==TAL?30:st.check?3:game==CHESS?4:30);
 if(st.dead[0]&&st.dead[1])return ux(5);
 auto p=split(st.fen);
 if(game==CHESS&&p.size()>=6&&atoi(p[4].c_str())>=100)return ux(7);
 return ux(6);
}
#include "input.h"
#include "venom.h"
#include "tourney.h"
// Venom indicators. The geometry carries the meaning, so everything still reads with effects off:
// best move = thick emerald venom trail with a fanged head; alternatives = thin thorned strands;
// captures add chainsaw teeth; a forced mate is red with an obsidian cut; knight moves bend at a
// bat-wing joint; premoves are electric-blue lightning. Player-drawn arrows keep the plain classic shape.
void fangHead(float u,float v,float dx,float dy,float s,C c){
 float nx=-dy,ny=dx;
 poly({{u,v},{u-dx*s*1.6f+nx*s,v-dy*s*1.6f+ny*s},{u-dx*s*.95f,v-dy*s*.95f},{u-dx*s*1.6f-nx*s,v-dy*s*1.6f-ny*s}},c,obsidian,1.5f);
}
void strand(G::PointF a,G::PointF b,float w,C c,bool thorns,bool saw,int alpha){
 float L=hypotf(b.X-a.X,b.Y-a.Y);if(L<1)return;float dx=(b.X-a.X)/L,dy=(b.Y-a.Y)/L,nx=-dy,ny=dx;
 ln(a.X,a.Y,b.X,b.Y,obsidian,w+3,alpha);ln(a.X,a.Y,b.X,b.Y,c,w,alpha);
 if(thorns)for(float s=16;s<L-10;s+=18){float sd=int(s/18)%2?1.f:-1.f,px=a.X+dx*s,py=a.Y+dy*s,h=w*.5f;
  poly({{px+nx*sd*h,py+ny*sd*h},{px-dx*5+nx*sd*(h+6),py-dy*5+ny*sd*(h+6)},{px-dx*8+nx*sd*h,py-dy*8+ny*sd*h}},c);}
 if(saw)for(float s=10;s<L-8;s+=9)for(float sd:{-1.f,1.f}){float px=a.X+dx*s,py=a.Y+dy*s,h=w*.5f;
  poly({{px+nx*sd*h,py+ny*sd*h},{px+dx*6+nx*sd*(h+5),py+dy*6+ny*sd*(h+5)},{px+dx*7+nx*sd*h,py+dy*7+ny*sd*h}},sd>0?ember:red);}
}
void batJoint(float x,float y,float s,C c){
 poly({{x,y-s*.2f},{x-s,y-s*.9f},{x-s*.7f,y-s*.25f},{x-s*.95f,y+s*.15f},{x-s*.45f,y},{x,y+s*.35f},{x+s*.45f,y},{x+s*.95f,y+s*.15f},{x+s*.7f,y-s*.25f},{x+s,y-s*.9f}},c,obsidian,1.2f);
}
void venomTrail(int a,int b,int rank,bool capture,bool mate,bool knight,bool hot){
 float d=unit()/2;G::PointF A{X(a)+d,Y(a)+d},B{X(b)+d,Y(b)+d};
 bool best=rank==0;C c=mate?red:best?0x2fe07a:rank==1?0x9ad46e:0x74927c;if(hot)c=0xde4b06;
 float w=best?7.f:2.6f;int alpha=best?235:205;
 float L=max(1.f,hypotf(B.X-A.X,B.Y-A.Y)),dx=(B.X-A.X)/L,dy=(B.Y-A.Y)/L;G::PointF end{B.X-dx*12,B.Y-dy*12};
 if(knight){ // long leg, then short leg, joined by a bat wing
  G::PointF K=fabsf(B.X-A.X)>fabsf(B.Y-A.Y)?G::PointF{B.X,A.Y}:G::PointF{A.X,B.Y};
  float l2=max(1.f,hypotf(B.X-K.X,B.Y-K.Y));dx=(B.X-K.X)/l2;dy=(B.Y-K.Y)/l2;end={B.X-dx*12,B.Y-dy*12};
  if(best&&!mate){ln(A.X,A.Y,K.X,K.Y,venom,w+9,50);ln(K.X,K.Y,end.X,end.Y,venom,w+9,50);}
  strand(A,K,w,c,!best,capture,alpha);strand(K,end,w,c,!best,capture,alpha);batJoint(K.X,K.Y,best?12:8,c);
 }else{if(best&&!mate)ln(A.X,A.Y,end.X,end.Y,venom,w+9,50);strand(A,end,w,c,!best,capture,alpha);}
 if(mate)ln(A.X,A.Y,end.X,end.Y,obsidian,2,255);
 fangHead(B.X,B.Y,dx,dy,best?11:7,c);
 dot(B.X+17,B.Y-16,10,best?0x0d2416:obsidian,c,1.5f);txt(to_wstring(rank+1),B.X+7,B.Y-27,20,21,13,ink,1,true);
}
// Shogi promotion: two cards with the piece before and after, its Japanese name and how each one moves.
struct ShogiName{const wchar_t* jp;int name,moves;};
ShogiName shogiName(char raw,bool promoted){
 switch(toupper(raw)){
  case 'P':return promoted?ShogiName{L"と金  tokin",Y_TOKIN,Y_M_GOLD}:ShogiName{L"歩兵  fuhyō",Y_PAWN,Y_M_PAWN};
  case 'L':return promoted?ShogiName{L"成香  narikyō",Y_PLANCE,Y_M_GOLD}:ShogiName{L"香車  kyōsha",Y_LANCE,Y_M_LANCE};
  case 'N':return promoted?ShogiName{L"成桂  narikei",Y_PKNIGHT,Y_M_GOLD}:ShogiName{L"桂馬  keima",Y_KNIGHT,Y_M_KNIGHT};
  case 'S':return promoted?ShogiName{L"成銀  narigin",Y_PSILVER,Y_M_GOLD}:ShogiName{L"銀将  ginshō",Y_SILVER,Y_M_SILVER};
  case 'B':return promoted?ShogiName{L"竜馬  ryūma",Y_HORSE,Y_M_HORSE}:ShogiName{L"角行  kakugyō",Y_BISHOP,Y_M_BISHOP};
  default:return promoted?ShogiName{L"竜王  ryūō",Y_DRAGON,Y_M_DRAGON}:ShogiName{L"飛車  hisha",Y_ROOK,Y_M_ROOK};}
}
void promotionCards(){
 char raw=st.board[st.legal[choice[0]].a];float cw=(BW-54)/2,ch=262,y=BY+BW/2-ch/2-26;
 box(BX,y-82,BW,ch+136,bg,238);txt(wy(Y_MAYPROMOTE),BX+12,y-76,BW-24,66,17,gold,1,true,true); // two lines for the zone rule
 for(int j=0;j<2;j++){
  bool up=st.legal[choice[j]].id.back()=='+';ShogiName k=shogiName(raw,up);float x=BX+18+j*(cw+18);
  button(100+j,L"",x,y,cw,ch,false);if(up)slabEdge(x-1,y-1,cw+2,ch+2,mint,2.5f,8);
  piece(game,raw,up,x+cw/2-34,y+12,68);
  txt((up?L"▲  "+wy(Y_PROMOTE):L"●  "+wy(Y_NOPROMOTE))+L"   "+to_wstring(j+1),x+8,y+84,cw-16,30,17,up?mint:ink,1,true);
  txt(k.jp,x+8,y+116,cw-16,28,17,gold,1,false);
  if(lang!=3)txt(wy(k.name),x+8,y+144,cw-16,26,16,ink,1,true);
  txt(wy(k.moves),x+12,y+172,cw-24,82,14,gray,1,false,true);
 }
 button(98,tr(29),BX+BW/2-70,y+ch+12,140,34);
}
void electric(int a,int b){ // a queued premove
 float d=unit()/2,x=X(a)+d,y=Y(a)+d,u=X(b)+d,v=Y(b)+d,L=hypotf(u-x,v-y);if(L<1)return;
 float dx=(u-x)/L,dy=(v-y)/L,nx=-dy,ny=dx;vector<G::PointF> p;int seg=max(3,int(L/22));
 for(int k=0;k<=seg;k++){float s=L*k/seg-(k==seg?12:0),o=(k==0||k==seg)?0:(k%2?6.f:-6.f);p.push_back({x+dx*s+nx*o,y+dy*s+ny*o});}
 G::Pen glow(color(0x3aa0ff,70),9);g->DrawLines(&glow,p.data(),(int)p.size());
 G::Pen under(color(obsidian,235),6);under.SetLineJoin(G::LineJoinMiter);g->DrawLines(&under,p.data(),(int)p.size()); // dark edge: visible on light squares too
 G::Pen core(color(0x7fd0ff,245),2.6f);core.SetLineJoin(G::LineJoinMiter);g->DrawLines(&core,p.data(),(int)p.size());
 fangHead(u,v,dx,dy,7,0x7fd0ff);
}
void analysisArrows(){
 if(mode!=2||pending||failed||st.end||!arrows||editing||linesAt!=cur||linesFen!=st.fen)return; // never draw suggestions for another position
 if((quiz&&hintLevel<3)||practiceKind==3||(practiceKind==5&&pictureStage==1))return; // practice keeps the answer hidden until the last hint
 vector<int> ends(81+16,0); // how many shown suggestions start or finish on each square: shared squares are drawn fainter
 for(int i=0;i<(int)frameMoves.size();i++){if(arrows<4&&i>=arrows)break;int idx=st.find(frameMoves[i]);if(idx<0)continue;auto&t=st.legal[idx];int b=game==TAL?t.via.front():t.b;if(t.a>=0&&t.a<97)ends[t.a]++;if(b>=0&&b<97)ends[b]++;}
 for(int i=(int)frameMoves.size()-1;i>=0;--i){
  bool hot=anaTab==0&&hover>=310&&hover<=312&&i==rowPage*3+hover-310;
  if(arrows<4&&i>=arrows&&!hot)continue;
  int idx=st.find(frameMoves[i]);if(idx<0)continue;
  auto&t=st.legal[idx];int a=t.a,b=game==TAL?t.via.front():t.b;
  bool capture=game==TAL?t.id.find('x')!=S::npos:(b<81&&st.board[b]!='.')||t.label.find('x')!=S::npos;
  bool mate=false;if(i<(int)lines.size()){size_t h=lines[i].rfind('#');if(h!=S::npos&&h+1<lines[i].size()&&h>t.label.size())mate=(lines[i][h+1]=='+')==(st.stm==0);}
  bool knight=a<81&&((game==CHESS&&toupper(st.board[a])=='N')||(game==SHOGI&&toupper(st.board[a])=='N'&&!st.promoted[a]));
  {int over=max(a<97?ends[a]:1,b<97?ends[b]:1);alphaScale=hot?1.f:(i==0?arrowPct[2]:arrowPct[1])/100.f/sqrtf(float(max(1,over)));}
  if(a>=81){float d=unit();dot(X(b)+d/2,Y(b)+d/2,d*.42f,i?0x74927c:0x2fe07a,obsidian,2,90);dot(X(b)+d/2+17,Y(b)+d/2-16,10,obsidian,ink,1.5f);txt(to_wstring(i+1),X(b)+d/2+7,Y(b)+d/2-27,20,21,13,ink,1,true);continue;}
  venomTrail(a,b,i,capture,mate,knight,hot);alphaScale=1;
 }alphaScale=1;
}
void board(){
 float d=unit();auto &m=tree[cur].m;
 box(BX-4,BY-4,BW+8,BW+8,obsidian);
 g->SetSmoothingMode(G::SmoothingModeNone);
 tileField();
 for(int i=0;i<n*n;i++){
  bool dark=(i/n+i%n)&1;float x=X(i),y=Y(i);
  if(game==SHOGI)border(x,y,d,d,0x55412e);
  if(cur&&(m.a==i||m.b==i)){box(x,y,d,d,magma,62);float k=d*.24f;ln(x+3,y+k,x+k,y+3,magma,3.5f);ln(x+3,y+k*1.6f,x+k*1.6f,y+3,magma,1.5f);ln(x+d-k,y+d-3,x+d-3,y+d-k,magma,3.5f);ln(x+d-k*1.6f,y+d-3,x+d-3,y+d-k*1.6f,magma,1.5f);} // last move: corner slashes
  if(sel==i||find(route.begin(),route.end(),i)!=route.end()){box(x,y,d,d,hair,120);float k=d*.28f;for(int a:{0,1})for(int b:{0,1}){float u=x+3+a*(d-6),v=y+3+b*(d-6);ln(u,v,u+(1-2*a)*k,v,skin,3);ln(u,v,u,v+(1-2*b)*k,skin,3);}} // brackets
  if(st.check&&toupper(st.board[i])=='K'&&owner(st.board[i])==st.stm){box(x,y,d,d,red,190);float k=d*.17f,h=d/2; // spikes close in on the king
   poly({{x+h-k,y},{x+h+k,y},{x+h,y+k}},obsidian);poly({{x+h-k,y+d},{x+h+k,y+d},{x+h,y+d-k}},obsidian);poly({{x,y+h-k},{x,y+h+k},{x+k,y+h}},obsidian);poly({{x+d,y+h-k},{x+d,y+h+k},{x+d-k,y+h}},obsidian);}
  if(focusSq==i)focusFrame(x,y,d,0xfff3d6); // keyboard
  for(int p=0;p<4;p++)if(padSq[p]==i&&pads.on[p])focusFrame(x,y,d,p%2?0xe8463a:0x3d8cff); // each controller has its own cursor colour
  for(auto&q:queueMoves)if(q.second==i){box(x,y,d,d,0x3aa0ff,70);border(x+2,y+2,d-4,d-4,0x7fd0ff,2);} // premove destination
 }
 g->SetSmoothingMode(G::SmoothingModeAntiAlias);
 if(coords)for(int i=0;i<n;i++){
  int k=rot?n-1-i:i;
  txt(game==SHOGI?W(1,L'a'+k):to_wstring(n-k),BX-28,BY+d*i,16,d,13,ink,1);
  txt(game==SHOGI?to_wstring(n-k):W(1,L'a'+k),BX+i*d,BY+BW+12,d,17,13,ink,1);
 }
 bool animate=animAt&&animMs&&now()-animAt<animMs&&cur&&m.a>=0&&m.a<81&&game!=TAL&&drag<0&&sel<0;
 bool tools=mode==2&&!editing,show=!(tools&&blind);Threats th;if(tools&&threats){th=findThreats(st.board);venomUnder(th);}
  if(show)for(int i=0;i<n*n;i++)if(i!=drag&&!(animate&&m.b==i)&&!(route.size()&&i==sel))piece(game,st.board[i],st.promoted[i],X(i),Y(i),d);
  if(show&&route.size())piece(game,st.board[sel],false,X(route.back()),Y(route.back()),d);
  if(show&&animate){float z=clamp((now()-animAt)/float(animMs),0.f,1.f);z=1-(1-z)*(1-z);piece(game,st.board[m.b],st.promoted[m.b],X(m.a)*(1-z)+X(m.b)*z,Y(m.a)*(1-z)+Y(m.b)*z,d);}
 if(view<0&&fxSq>=0)shards(X(fxSq)+d/2,Y(fxSq)+d/2,d);
 analysisArrows();
 if(tools&&threats)venomMarks(th);
 if(tools&&quiz&&hintLevel&&hintLevel<3&&!suggested.empty()){int ix=st.find(suggested[0]);if(ix>=0){auto&t=st.legal[ix]; // hint 1: which piece, hint 2: where to
  auto ring=[&](int s,C c){if(s>=81)return;float d=unit(),x=X(s)+d/2,y=Y(s)+d/2;dot(x,y,d*.44f,c,0,1,60);for(int i=0;i<10;i++){float a=i*.628f,cs=cosf(a),sn=sinf(a);poly({{x+cs*d*.5f,y+sn*d*.5f},{x+cs*d*.36f-sn*6,y+sn*d*.36f+cs*6},{x+cs*d*.36f+sn*6,y+sn*d*.36f-cs*6}},c,obsidian,1);}};
  ring(t.a<81?t.a:t.b,venom);if(hintLevel>=2&&t.a<81)ring(game==TAL?t.via.front():t.b,mint);}}
 if(hints&&game==TAL&&!bot()&&sel<0&&!st.end)for(auto&t:st.legal)if(t.id.find('x')!=S::npos)border(X(t.a)+2,Y(t.a)+2,d-4,d-4,gold,4);
 if((hints||learning())&&!st.end&&!bot()&&sel>=0&&!pending)for(auto&t:st.legal)if(matching(t)){
  int i=landing(t);float x=X(i)+d/2,y=Y(i)+d/2;
  if(game==SHOGI&&sel>=81){dot(x,y,d*.065f,mint,deep,1.5f,200);}
  else if(st.board[i]=='.')kralleX(x,y,d,contrast);else fangFrame(x,y,d,contrast); // Kralle X for a move, fangs for a capture
 }
 { // player arrows belong to the position they were drawn on; arrows sharing a square are drawn fainter
  auto shared=[&](int s){int k=0;for(auto&m:marks)if(m.fen==st.fen&&(m.a==s||m.b==s))k++;return k;};
  for(auto&a:marks)if(a.fen==st.fen){alphaScale=arrowPct[0]/100.f/sqrtf(float(max(shared(a.a),shared(a.b))));handArrow(a.a,a.b,a.c);}alphaScale=1;}
 alphaScale=arrowPct[3]/100.f;for(auto&a:queueMoves)if(a.first<81)electric(a.first,a.second);alphaScale=1;
 if(rightFrom>=0&&boardAt(mx,my)>=0)handArrow(rightFrom,boardAt(mx,my),annot[annotColor]);
 
 for(int k=0;k<8;k++){G::Pen p(color(obsidian,52-6*k),1);g->DrawRectangle(&p,BX+k+.5f,BY+k+.5f,BW-2*k-1,BW-2*k-1);} // the slab shades the outer squares
 {float h=heatLevel();G::Pen seam(color(accent(),int(90+110*h)),1.f+1.4f*h);g->DrawRectangle(&seam,BX-3.5f,BY-3.5f,BW+7,BW+7);
  for(int a:{0,1})for(int b:{0,1}){float u=BX-7+a*(BW+14),v=BY-7+b*(BW+14),s1=1-2*a,s2=1-2*b;poly({{u,v},{u+s1*34,v+s2*4},{u+s1*4,v+s2*4},{u+s2*0+s1*4,v+s2*34}},accent());}}
 if(!choice.empty()&&game==SHOGI&&choice.size()==2&&st.legal[choice[0]].a<81)promotionCards();
 else if(!choice.empty()){
  box(BX,BY+220,BW,152,bg,235);txt(tr(28),BX,BY+228,BW,38,20,gold,1,true);
  float w=min(126.f,540.f/choice.size());
  for(int j=0;j<(int)choice.size();j++){auto&m=st.legal[choice[j]];float x=BX+BW/2+(j-choice.size()/2.f)*w;
   button(100+j,wide(m.label),x,BY+275,w-5,48,true);
   if(game==CHESS&&m.id.size()==5){char p=m.id[4];piece(game,char(st.stm?p:toupper(p)),false,x+4,BY+283,32);}} // the piece it becomes, not only its letter
  button(98,tr(29),BX+BW/2-60,BY+330,120,30);
 }
 if(mode==2&&bar){
  int score=tree[cur].hasEv?tree[cur].ev:eval;
  float b=BW*(.5-.475*tanh(score/480.));
  bool flipped=rot^(game==TAL);
  box(939,BY,8,BW,flipped?0x384054:ink);
  box(939,BY,8,flipped?BW-b:b,flipped?ink:0x384054);
  ln(938,BY+BW/2,948,BY+BW/2,gold,1);
 }
}
C clockTone(int side);
int clockState(int side){ // 0 comfortable, 1 warning, 2 low, 3 critical; scaled to the starting time
 if(!activeTime||mode==2||view>=0)return 0;long long b=max(1LL,tree[0].clk[side]+period),m=leftMs[side]+(leftMs[side]<=0?period:0);
 if(m<=min(10000LL,b/10))return 3;if(m<=min(30000LL,b/4))return 2;if(m<=min(60000LL,b/2))return 1;return 0;
}
C clockTone(int side){int cs=clockState(side);bool on=!st.end&&st.stm==side;return cs==3?red:cs==2?0xff8a2a:cs==1?0xffd84a:on?mint:gray;}
void seat(int side,float y){
 bool on=!st.end&&st.stm==side;
 { // the whole clock panel follows the remaining time: background, border, text and waveform share one tone
  int cs=clockState(side);C tone=clockTone(side);
  if(on||cs){box(BX+475,y-1,135,34,cs?mix(0x111418,tone,cs==3?.30f:cs==2?.22f:.15f):deep);
   float breathe=cs==3&&on&&!reduced?.5f+.5f*sinf(float(now()%1000)*tau/1000):1; // critical: a slow 1 Hz glow, never a flash
   border(BX+475,y-1,135,34,tone,cs?1.5f+breathe:1);ln(BX+475,y,BX+475,y+32,tone,3);}}
 fang(BX+6,y+16,8,on?mint:gray);
 txt(player(side),BX+21,y,98,32,18,on?mint:gray,0,true);
 if(game==SHOGI){
  int j=0;for(char p:S("PLNSGBR")){
   char c=side?tolower(p):p;int k=count(st.hand.begin(),st.hand.end(),c);
   if(k){float x=BX+125+49*j++;bool wait=view<0&&!on&&!st.end&&(premoveSide()==side||(sharedPre()&&premoveSide()<0&&side!=st.stm)); // the waiting side can queue a drop
    if(view<0&&on&&!bot())button(200+handId(c),L"",x,y,46,34,sel==handId(c));else if(wait)button(210+handId(c),L"",x,y,46,34,sel==handId(c)&&premoveSide()==side);piece(game,p,false,x,y,33);txt(to_wstring(k),x+29,y,16,34,14,sel==handId(c)?bg:ink);}
  }
 }else{int i=0;for(char p:tree[cur].captured)if(owner(p)!=side)piece(game,p,false,BX+120+(i++)*20,y,30);}
 int cs=clockState(side);C cc=clockTone(side);
 for(int k=0;k<cs;k++)ln(BX+484+k*8,y+26,BX+490+k*8,y+6,cc,3); // one to three blade marks: not colour alone
 txt(clockText(side),BX+480,y-1,130,34,24,cc,2,true);
}
// Evaluation trace: only scores the engine actually produced; unanalysed moves leave a gap.
// A drop of 1.5 pawns or more for the side that moved marks that move with an oxblood dot (3 pawns: larger).
void evalGraph(float x,float y,float w,float h){
 auto path=pathTo(cur);int j=cur;while(nextOf(j)>=0){j=nextOf(j);path.push_back(j);}
 path.insert(path.begin(),0);int N=path.size();
 box(x,y,w,h,0x0f0f17);border(x,y,w,h,lineC);ln(x+1,y+h/2,x+w-1,y+h/2,lineC,1);
 float dx=N>1?(w-8)/(N-1):0;auto gy=[&](int ev){return y+h/2-(h/2-5)*float(tanh(ev/480.));};
 float px=0,py=0;bool prev=false;
 for(int k=0;k<N;k++){
  auto&nd=tree[path[k]];float xx=x+4+k*dx;
  float l=k==0?x:xx-dx*.5f,r=k+1==N?x+w:xx+dx*.5f;
  hits.push_back({l,y,r-l,h,1000+path[k]});
  if(path[k]==cur)ln(xx,y+2,xx,y+h-2,gold,1.5f,200);
  if(!nd.hasEv){prev=false;continue;}
  float yy=gy(nd.ev);if(prev)ln(px,py,xx,yy,mint,2);
  if(k&&tree[path[k-1]].hasEv&&tree[path[k-1]].has){
   int mover=tree[path[k-1]].snap.stm,drop=(tree[path[k-1]].ev-nd.ev)*(mover?-1:1);
   if(drop>=150)dot(xx,yy,drop>=300?4.5f:3,red,ink,1);
  }
  prev=true;px=xx;py=yy;
 }
}
void resultPanel(){
 C tone=outcome()==1?mint:outcome()==2?red:0x9edfff;
 float x=970,w=250;
 mountLens(1095,268,261,outcome());
 ln(x,400,x+w,400,tone,1.5f);
 txt(resultText(),x,406,w,45,27,tone,1,true);
 const wchar_t* victory[]={L"You win",L"你赢了",L"你贏了",L"あなたの勝ち",L"당신의 승리",L"Panalo ka",L"Вы выиграли",L"Du gewinnst",L"आप जीते",L"Has ganado",L"Vous gagnez",L"Você venceu",L"Kamu menang"};
 W who=st.end==3?tr(13):mode==0&&st.end-1!=seatAI?W(victory[lang]):player(st.end-1)+L" "+tr(14);
 txt(who,x,451,w,36,21,ink,1,true);
 txt(st.end==3?L"½  —  ½":st.end==1?L"1  —  0":L"0  —  1",x,499,w,48,30,tone,1,true);
 button(46,tr(32),x,570,w/2-4,51,false,16);button(40,lab(48),x+w/2+4,570,w/2-4,51,false,16); // save the finished game
 button(47,tr(7),x,631,w,51,false,18);
 button(7,localMid>=0?wy(Y_BACKTOUR):mode==2?tr(7):ux(32),x,696,w,64,true,18);
 button(48,L"×",1183,92,37,30,false,20);
}
// Board set-up: pick a piece (or ✕ to erase), then click or drag onto the board. Right-click removes a piece.
void editorPanel(){
 float x=970;txt(lab(38),x,87,250,42,19,ink,0,true);ln(x,132,x+250,132,lineC);
 auto p=palette();int per=game==SHOGI?7:6;float s=game==SHOGI?34:40,y=142;
 for(int k=0;k<(int)p.size();k++){float cx=x+(k%per)*(s+2),cy=y+(k/per)*(s+2);
  hits.push_back({cx,cy,s,s,T+k});slab(cx,cy,s,s,k==edBrush?mint:hover==T+k?0x2a2220:tile,255,6);
  if(p[k].c=='.')txt(L"✕",cx,cy,s,s,s*.5f,k==edBrush?bg:red,1,true);else piece(game,p[k].c,p[k].prom,cx+1,cy+1,s-2);
 }
 y+=((p.size()+per-1)/per)*(s+2)+8;
 if(game==SHOGI)for(int sd:{0,1}){ // pieces in hand: click adds one; with ✕ selected, click removes one
  txt(sideName(sd),x,y,58,30,12,gray);
  for(int j=0;j<7;j++){float cx=x+60+j*27;char c=sd?char(tolower(handOrder[j])):handOrder[j];int k=count(edHand.begin(),edHand.end(),c);
   hits.push_back({cx,y,26,30,T+200+sd*7+j});slab(cx,y,26,30,hover==T+200+sd*7+j?0x2a2220:tile,255,4);
   piece(game,handOrder[j],false,cx+1,y,22);txt(to_wstring(k),cx+12,y+16,14,14,10,k?ink:gray,1,true);}
  y+=34;
 }
 txt(lab(40),x,y,250,26,15,gray);y+=28;
 button(T+102,sideName(0),x,y,121,34,edSide==0,15);button(T+103,sideName(1),x+129,y,121,34,edSide==1,15);y+=44;
 button(T+100,lab(39),x,y,121,36,false,14);button(T+101,lab(52),x+129,y,121,36,false,14);y+=44;
 button(16,tr(16),x,y,121,36,false,14);button(T+107,tr(35),x+129,y,121,36,false,14);y+=46;
 if(edErr)txt(L"✕  "+lab(52+edErr),x,y,250,80,15,red,1,true,true); // a reason, not just "try again"
 button(T+104,lab(42),x,640,121,52,true,16);button(T+105,lab(41),x+129,640,121,52,true,14);
 button(T+106,tr(19),x,705,250,48,false,16);
}
// The number beside "Move history" is the move number of the position on the board, written the way the
// list writes it: "12." after the first player's 12th move, "12…" after the second player's; shogi counts every move.
W moveCounter(int node){
 int ply=(int)pathTo(node).size();if(!ply)return L"0";
 if(game==SHOGI)return to_wstring(ply);
 int first=tree[0].has?tree[0].snap.stm:0,j=ply-1+first;return to_wstring(j/2+1)+(j%2?L"…":L".");
}
// A move given as engine coordinates, written for people: the piece letter, then from and to ("N g8–f6", "P*e5").
W readable(const S& id){
 if(id.size()<4)return wide(id);
 if(id[1]=='@')return W(1,wchar_t(toupper(id[0])))+L"*"+wide(id.substr(2,2));
 if(game==TAL)return wide(id);
 int a=sq(id,n);char p=a>=0&&a<n*n?st.board[a]:'.';if(judgeMove.size()>=4&&judgeMove[1]!='@'&&sq(judgeMove,n,2)==a)p=st.board[sq(judgeMove,n)];
 W letter=p=='.'||toupper(p)=='P'?W():W(1,wchar_t(toupper(p)))+L" ";
 return letter+wide(id.substr(0,2))+L"–"+wide(id.substr(2,2))+(id.size()>4&&id[4]!='+'?L"="+W(1,wchar_t(toupper(id[4]))):id.size()>4?L"+":L"");
}
W activityName(){ // what the analysis board is doing right now, for the status card and the coach card
 if(!sweep.empty()||afterSweep)return tr(32)+L" …";
 if(lessonAt>=0&&practiceKind>=6)return fillWords(wy(Y_LESSON_N),{{L"{n}",to_wstring(lessonOrdinal(lessonAt)+1)},{L"{k}",to_wstring(lessonTotal())}});
 switch(practiceKind){case 1:return lab(44);case 2:return lab(51);case 3:return vx(2);case 4:return vx(3);case 5:return vx(4);case 6:return vx(5);case 7:return vx(6);}
 return quiz?lab(44):wy(Y_FREESHORT);
}
W fillWords(W s,const vector<pair<W,W>>&v){for(auto&[k,t]:v){size_t at;while((at=s.find(k))!=W::npos)s.replace(at,k.size(),t);}return s;}
int gapLevel(int loss){ // a gap said in words, not in material. Engine scores are each engine's own scale, not counted pieces.
 int t1=game==SHOGI?150:game==TAL?60:75,t2=game==SHOGI?500:game==TAL?200:250;return loss<t1?0:loss<t2?1:2;}
W gapWords(int loss){ // a judged gap in plain words, or nothing when it is too small to matter
 if(loss<5||loss>=90000)return W();return wy(Y_GAP_S1+gapLevel(loss));}
W practiceText(){
 if(exDone&&practiceKind>=6)return wy(Y_FINISHED)+L"  ·  "+resultText();
 if(quizMsg==10)return wy(Y_ALSOGOOD)+L"  "+wy(Y_GAMEPLAYED)+L" "+wide(tree[cur].m.label)+L".";
 if(quizMsg==2){W size=judgeLoss>=5&&judgeLoss<90000?L"\n"+gapWords(judgeLoss):W(); // how far off, in words, never the answer
  return wy(Y_TRYHINT)+size+(judgeReply.empty()?W():L"\n"+wy(Y_REPLY)+L": "+readable(judgeReply));}
 if((quizMsg==1||quizMsg==6)&&!replyLabel.empty()&&practiceKind>=6&&cur&&tree[cur].m.label==replyLabel){W gap=quizMsg==6?gapWords(judgeLoss):W();return (quizMsg==6?vx(7)+(gap.empty()?W():L"  ·  "+gap):lab(46))+L"\n"+wy(Y_REPLY)+L": "+wide(replyLabel);}
 switch(quizMsg){
  case 1:return lab(46)+L"  ·  "+vx(68);
  case 2:return wy(Y_TRYHINT);
  case 3:return tr(10);
  case 4:return practiceKind==3?vx(58)+L"  "+to_wstring(guessOk)+L" / "+to_wstring(guessTried):W(L"✓  0");
  case 5:return vx(8);
  case 6:{W gap=gapWords(judgeLoss);return vx(7)+(gap.empty()?W():L"  ·  "+gap);}
  case 7:return lab(46)+L"  ·  "+vx(58)+L" "+to_wstring(guessOk)+L"/"+to_wstring(guessTried);
  case 8:{W why;if(guessLoss>=0&&guessLoss<90000&&!guessBestLabel.empty())why=fillWords(wy(Y_GAP_M1+gapLevel(guessLoss)),{{L"{m}",wide(guessBestLabel)}}); // the quality of the guess, said apart from the game move
   else if(guessLoss<0)why=wy(Y_NOTSEEN); // only what Kralle measured is said
   return (why.empty()?W():why+L"\n")+wy(Y_GAMEPLAYED)+L" "+wide(tree[cur].m.label)+L".    "+vx(58)+L" "+to_wstring(guessOk)+L"/"+to_wstring(guessTried);}
  case 9:return vx(3)+L": "+lab(44);
 }
 if(practiceKind==3)return vx(2)+L"  ·  "+sideName(st.stm);
 if(practiceKind==5&&pictureStage==1){W t;auto p=pathTo(pictureTo),a=pathTo(pictureFrom);for(size_t i=a.size();i<p.size();i++)t+=wide(tree[p[i]].m.label)+L"  ";return t;}
 if(suggested.empty()||pending)return tr(10);
 return lab(44)+L"  ·  "+sideName(st.stm);
}
void analysisPanel(float x,const vector<int>&path){
 const W tabs[]={tr(32),vx(0),vx(1)};
 for(int i=0;i<3;i++)button(T+320+i,tabs[i],x+84*i,300,82,30,anaTab==i,14);
 if(anaTab==0){ // Review: what the engine sees
  evalGraph(x,336,250,46);
  button(46,tr(32)+(sweep.empty()?L"":L" …"),x,388,121,30,!sweep.empty(),14);
  bool busy=pending||refining||(linesAt!=cur&&!st.end);
  txt(busy?vx(10):ux(29)+L" "+to_wstring(depth),x+129,386,121,18,11,busy?gold:gray,2,false); // while busy the bar below shows progress
  box(x+129,408,121,6,0x0f0f17);float prog=busy?(pending?.15f:.35f+.15f*passes):1.f; // progress through the refinement passes
  box(x+129,408,121*min(1.f,prog),6,busy?gold:mint);
  bool many=frameLines.size()>3;
  if(many){button(313,L"▲",x+219,424,31,45);button(314,L"▼",x+219,471,31,45);}
  for(int i=0;i<3;i++){
   int index=rowPage*3+i;if(index>=(int)frameLines.size())break;
   button(310+i,to_wstring(index+1)+L"    "+wide(frameLines[index]),x,424+i*31,many?214:250,29,!index,16);
   rowMove[i]=index<(int)frameMoves.size()?frameMoves[index]:S();rowAt=linesAt;rowFen=linesFen; // exactly what this row shows
  }
  auto&kids=tree[cur].kids;
  if(kids.size()>1){
   bool more=kids.size()>4;int count=more?3:4;
   branchPage=clamp(branchPage,0,((int)kids.size()-1)/count);
   for(int i=0;i<count;i++){int ix=branchPage*count+i;if(ix>=(int)kids.size())break;int k=kids[ix];button(1000+k,wide(tree[k].m.label),x+63*i,520,60,28,false,13);}
   if(more)button(315,L"›",x+189,520,60,28);
  }
 }else if(anaTab==1){ // Practice: every tool reuses the same answer checking
  const W names[]={lab(44),lab(51),vx(2),vx(3),vx(4),vx(5),vx(6),L"▸  "+wy(Y_LESSONS)};
  const int ids[]={T+302,T+304,T+305,T+306,T+307,T+308,T+309,T+318};
  const int kinds[]={1,2,3,4,5,6,7,8};bool inLesson=lessonAt>=0&&practiceKind>=6; // Lessons take the grid's last place; Hint moves beside Next
  for(int i=0;i<8;i++)button(ids[i],names[i],x+129*(i%2),336+34*(i/2),121,30,kinds[i]==8?inLesson:practiceKind==kinds[i]&&(quiz||practiceKind>=3)&&!(kinds[i]>=6&&inLesson),12);
  W hintName=lab(45)+L"  "+to_wstring(hintLevel)+L"/3";
  C tone=quizMsg==1||quizMsg==6||quizMsg==7||(exDone&&practiceKind>=6)?mint:quizMsg==2?red:quizMsg==8||quizMsg==10?gold:venom;
  slab(x,476,250,56,0x0f0f17,255,8);slabEdge(x,476,250,56,tone,1.5f,8);
  txt(learning()?studyText():practiceKind||quiz?practiceText():lab(44),x+6,476,238,56,15,tone==venom?ink:tone,1,true,true);
  if(learning()){button(T+316,L"歩 ↔ P   ·   "+tr(25),x,538,121,28,symbols,12);button(T+317,L"二歩  ·  "+tr(38),x+129,538,121,28,false,12);}
  else if(practiceKind==5&&pictureStage==1)button(T+311,lab(50)+L"  ›",x,538,250,28,true,13);
  else{button(T+303,hintName,x,538,121,28,hintLevel>0,12);
   if(practiceKind>=6)button(T+310,L"›  "+vx(54),x+129,538,121,28,false,13);
   else{int a=0;for(int i=0;i<lessonTotal();i++)a+=lessonDone[lessonIndex(i)];if(a)txt(fillWords(wy(Y_LDONE),{{L"{a}",to_wstring(a)},{L"{k}",to_wstring(lessonTotal())}}),x+129,538,121,28,12,gray,0,false,true);}} // progress lives only in this session
 }else{ // Board: positions and files
  button(42,lab(38),x,336,121,32,false,13);button(T+312,tr(35),x+129,336,121,32,false,13);
  button(40,lab(48),x,374,121,32,false,13);button(41,lab(49),x+129,374,121,32,false,13);
  button(T+313,tr(33),x,412,121,32,false,13);button(T+314,vx(56),x+129,412,121,32,fullscreen,13);
  txt(vx(61),x,452,250,60,12,gray,0,false,true);
  for(int i=0;i<5;i++){hits.push_back({x+i*50,514,46,26,T+330+i});slab(x+i*50,514,46,26,annot[i],255,5);if(i==annotColor)slabEdge(x+i*50-2,512,50,30,ink,2,6);}
 }
}
// The coach card: the activity, its goal, the move being studied and whose turn it is.
void coachCard(float x){
 slab(x,138,250,154,0x0f0f17,255,8);slabEdge(x,138,250,154,gold,1.2f,8);
 txt(activityName(),x+10,142,230,26,15,gold,0,true);
 W goal;
 switch(practiceKind){
  case 1:goal=wy(Y_BEST_GOAL);break;case 3:goal=wy(Y_GUESS_GOAL);break;case 5:goal=wy(Y_PICTUREGOAL);break;
  case 6:case 7:goal=lessonAt>=0?wy(lessons[lessonAt].text):wy(practiceKind==6?(game==TAL?Y_GOAL_END_K:game==SHOGI?Y_GOAL_END_S:Y_GOAL_END_C):(game==TAL?Y_GOAL_TAC_K:game==SHOGI?Y_GOAL_TAC_S:Y_GOAL_TAC_C));goal+=L" "+wy(Y_ANSWERS);break; // each game's own objective; checkers has no checkmate
  case 2:case 4:{goal=practiceKind==4?wy(Y_OPENGOAL):W();
   if(studyNode>0&&studyNode<(int)tree.size()){int p=tree[studyNode].parent;W gap=gapWords(max(0,(tree[p].ev-tree[studyNode].ev)*(tree[p].snap.stm?-1:1))); // the cost in plain units
    goal+=(goal.empty()?W():L" ")+wy(Y_MISTAKE)+L" "+moveCounter(studyNode)+L" "+wide(tree[studyNode].m.label)+L". "+(gap.empty()?W():gap+L" ")+wy(Y_FINDBETTER);}break;}
  default:goal=wy(Y_BEST_GOAL);}
 txt(goal,x+10,168,230,90,13,ink,0,false,true);
 bool mine=quiz&&!st.end&&!(practiceKind>=6&&exSide>=0&&st.stm!=exSide);
 txt(sideName(st.stm)+(mine?L"  ·  "+wy(Y_YOURTURN):W()),x+10,260,230,28,14,mine?mint:gray,0,true);
}
void history(){
 rail(954,80,282,702,accent());float x=970;
 if(editing){editorPanel();return;}
 if(st.end&&!resultShut&&mode!=2&&view<0&&!menu){
  txt(ux(31),x,87,200,42,18,gray,0,true);resultPanel();return;
 }
 bool hideFuture=mode==2&&practiceKind==3; // guessing: the rest of the game stays hidden
 auto path=pathTo(cur);int j=cur;
 if(!hideFuture)while(nextOf(j)>=0){j=nextOf(j);path.push_back(j);}
 if(view>=0){
  button(33,L"⟲   "+(view?moveCounter(view)+L"  "+wide(tree[view].m.label):tr(38))+L"     ›|",x,90,250,34,true,17);
 }else{
  txt(st.end?resultText():tr(8),x,87,180,42,19,ink,0,true);
  txt(st.end?(st.end==3?L"½–½":st.end==1?L"1–0":L"0–1"):moveCounter(cur),x+180,87,70,42,16,mint,2);
 }
 ln(x,132,x+250,132,lineC);
 int cap=mode==2?5:11;
 float top=142;
 if(mode!=2){
  bool empty=path.empty();int sz=path.size()<=4?266:path.size()<=8?211:path.size()<=12?166:102;
  if(path.size()>12)cap=8;
  mountLens(1095,empty?321:139+sz/2,sz,st.check?2:0);
  top=146+sz;
  if(empty){
   for(int k:{-1,1}){float y=321+151*k;ln(1000,y,1190,y,lineC,1);slash(1054,y-3,14,6,0x914228,6);}
   txt(L"G  R  A  C  E  V  E  L",x,485,250,26,12,gray,1,true);
  }
 }
 bool coach=mode==2&&anaTab==1&&(practiceKind||quiz);if(coach)coachCard(x); // the coach card replaces the move list while a practice tool is open
 int at=liveAt(),pos=at?int(find(path.begin(),path.end(),at)-path.begin())+1:0;
 int first=tree[0].has&&game!=SHOGI?tree[0].snap.stm:0; // a position with the second player to move starts the list with "1…"
 int total=(int)path.size()+first;
 int start=max(0,min((pos+first+1)/2-cap/2,(total+1)/2-cap));
 for(int k=0;k<cap&&!coach;k++){
  int r=start+k;float y=top+31*k;
  if(2*r>=total)break;
  txt(to_wstring(r+1)+L".",x,y,40,28,14,gray);
  for(int z=0;z<2;z++){int ix=2*r+z-first;if(ix>=0&&ix<(int)path.size()){
   int t=path[ix];button(1000+t,wide(tree[t].m.label),x+38+106*z,y,102,28,t==at,15);}}
 }
 if(mode==2)analysisPanel(x,path);
 else if((cur||claimable()||game==SHOGI&&declarable(st,st.stm))&&!st.end&&!(netMid>=0&&netSide<0)){
  extern int netOffer;bool claim=claimable(),declare=game==SHOGI&&(netMid<0||st.stm==netSide)&&!bot()&&declarable(st,st.stm);
  bool accept_=netMid>=0&&netOffer>=0&&netOffer!=netSide;
  int second=claim?324:declare?325:accept_?321:mode==1?321:-1;W label=claim?wx(X_CLAIM)+(st.proof.empty()?W():L" · "+wide(st.proof)):declare?wx(X_DECLARE):accept_?wx(X_ACCEPTDRAW):netMid>=0?wx(X_OFFERDRAW):ux(9);
  button(320,ux(8),x,510,second>=0?121:250,34);if(second>=0)button(second,label,x+129,510,121,34,claim||declare||accept_,second==321?14:12);
 }
 float navY=mode==2?574:558;
 for(int i=0;i<4;i++)button(30+i,vector<W>{L"|‹",L"‹",L"›",L"›|"}[i],x+i*64,navY,58,33,false,22);
 bool tourRow=mode==1||tourActive(); // a tournament in progress is always one press away
 W tourLabel=tourActive()?L"▶  "+wy(Y_RESUMETOUR):L"★  "+vx(21);
 if(mode!=2){
  float ty=tourRow?590:600,th=tourRow?30:42; // the Tournament row takes some of the time row's height
  slash(x+1,ty+(tourRow?11:17),6,8,0x814326);
  txt(tr(20)+L"    "+(activeTime?matchTime:tr(21)),x+45,ty,204,th,15,gray,2);
 }
 if(mode==2){button(16,tr(16),x,616,80,38,false,14);button(T+300,lab(43),x+85,616,80,38,threats,12);button(T+301,lab(50),x+170,616,80,38,blind,12);
  if(tourActive()){button(17,tr(17)+(mute?L" ×":L" ♪"),x,660,121,36,false,13);button(430,tourLabel,x+129,660,121,36,true,11);}else button(17,tr(17)+(mute?L" ×":L" ♪"),x,660,250,36,false,13);}
 else if(tourRow){button(430,tourLabel,x,622,250,36,tourActive(),16);button(16,tr(16),x,663,121,38);button(17,tr(17)+(mute?L" ×":L" ♪"),x+129,663,121,38);}
 else{button(16,tr(16),x,653,121,40);button(17,tr(17)+(mute?L" ×":L" ♪"),x+129,653,121,40);}
 button(7,localMid>=0&&st.end?wy(Y_BACKTOUR):st.end&&mode!=2?ux(32):tr(7),x,709,250,53,true,18);
}
int keyFocus=-1,setupMode=0,ctrlTab=0;
W keyActionName(int a){
 switch(a){case K_FLIP:return tr(16);case K_SOUND:return tr(17);case K_NEW:return tr(7);case K_ANALYSIS:return tr(6);case K_TWO:return tr(5);case K_KRALLE:return tr(4);
  case K_SETTINGS:return tr(18);case K_BACK:return L"‹";case K_FORWARD:return L"›";case K_FIRST:return L"|‹";case K_LAST:return L"›|";case K_THREATS:return lab(43);
  case K_HINT:return lab(45);case K_FULL:return vx(56);case K_CANCEL:return tr(29);case K_CLEAR:return wy(Y_CLEARARROWS);}return L"■  ⏎";
}
W padActionName(int a){
 switch(a){case P_SELECT:return L"■  ⏎";case P_CANCEL:return tr(29);case P_HAND:return L"⇄";case P_FLIP:return tr(16);case P_BACK:return L"‹";case P_FORWARD:return L"›";
  case P_ANALYSIS:return tr(6);case P_HINT:return lab(45);case P_SETTINGS:return tr(18);}return L"▤  "+vx(11);
}
void settings(){
 if(menu==7){organizer();return;}
 if(menu==8){spectatorScreen();return;}
 hits.clear();box(0,0,1260,810,obsidian,212);slab(269,62,722,708,panel,250,22);slabEdge(269,62,722,708,magma,1.5f,22,190);ln(291,62,968,62,hair,3);
 txt(menu==3?tr(7):menu==6?vx(11):tr(18),295,75,470,49,26,mint,0,true);button(18,tr(19),813,79,148,39);
 auto row=[](float y,W name,int first,vector<W> a,int val,float h=38){
  txt(name,292,y,194,h,15,gray);float w=475.f/a.size();
  for(int k=0;k<(int)a.size();k++)button(first+k,a[k],487+w*k,y,w-4,h,k==val,a.size()>6?13:15);
 };
 auto slider=[](float y,W name,int id,int val,int lo,int hi,W unit=L""){
  txt(name,292,y,194,38,15,gray);hits.push_back({487,y,380,38,id});
  ln(487,y+19,867,y+19,lineC,6);float x=487+380.f*(val-lo)/(hi-lo);
  ln(487,y+19,x,y+19,mint,6);dot(x,y+19,9,ink,deep,2);
  txt(to_wstring(val)+unit,876,y,84,38,17,ink,2,true);
 };
 if(menu==2){
  for(int i=0;i<13;i++)button(60+i,wide(words[i][0]),296+337*(i%2),145+80*(i/2),325,64,i==lang,19);
 }else if(menu==4||menu==5){
  button(323,ux(menu==4?8:9)+L"  ?",305,330,300,65,true);
  button(18,tr(29),650,330,300,65);
 }else if(menu==3){
  row(136,tr(7),330,{tr(4),tr(5)},setupMode);
  float y=184;
  if(setupMode==1){txt(ux(37),292,y,664,62,15,ink,0,false,true);button(430,tourActive()?L"▶  "+wy(Y_RESUMETOUR):L"★  "+vx(21),487,y+66,475,38,true,15);y+=114;}
  else{row(y,ux(11),332,{sideName(0),sideName(1),ux(12)},nextSide);y+=46;
   row(y,vx(57),335,{L"1",L"2",L"3",L"4",L"5 • MAX"},strength);y+=54;}
  vector<W> cats={tr(21),vx(40),vx(41),vx(42),vx(43)};if(game==SHOGI)cats.push_back(vx(44));cats.push_back(vx(39));
  int cat=timeCat(timeMode),shown=cat==6&&game!=SHOGI?5:cat;
  row(y,tr(20),340,cats,shown);y+=46;
  if(cat==6){ // custom entry only when Custom is chosen
   TC c=tcOf(TM_CUSTOM);slider(y,vx(45),350,customSec/60,0,180);y+=42;slider(y,vx(46),351,customSec%60,0,59,L"″");y+=42;
   slider(y,vx(47),356,customInc,0,60,L"″");y+=42;if(game==SHOGI){slider(y,vx(44),357,customByo,0,60,L"″");y+=42;}(void)c;
  }else if(cat>=1&&cat<=5){
   vector<int> list;for(int m=1;m<TM_CUSTOM;m++)if(timeCat(m)==cat)list.push_back(m);
   float w=475.f/max<size_t>(list.size(),4);
   for(int i=0;i<(int)list.size();i++){TC c=presets[list[i]];W t=secs(c.base);if(c.inc||!c.byo)t+=L"+"+to_wstring(c.inc);if(c.byo)t+=L"+"+to_wstring(c.byo)+L"″";button(400+list[i],t,487+w*i,y,w-4,36,timeMode==list[i],14);}
   y+=46;
  }
  if(game==SHOGI&&setupMode==0||game==SHOGI&&setupMode==1){
   const wchar_t* h[]={L"",L"香",L"角",L"飛",L"2",L"4",L"6"};vector<W> hs={vx(38)};for(int i=1;i<7;i++)hs.push_back(h[i]);
   row(y,vx(37),420,hs,handicap,36);y+=46;}
  if(game==CHESS&&setupMode==0)button(53,tr(26),487,y,475,38,meme,15);
  button(352,tr(38)+L"    ·    "+timing(),298,672,658,58,true,20);
 }else if(menu==6){
  button(450,vx(60),487,124,234,36,ctrlTab==0,15);button(451,vx(17)+L"  ("+to_wstring(pads.count())+L")",728,124,234,36,ctrlTab==1,15);
  float y=170;
  if(ctrlTab==0)for(int a=0;a<K_COUNT;a++,y+=30){
   txt(keyActionName(a),292,y,220,29,14,ink);
   for(int s:{0,1}){int id=460+a*2+s;button(id,capturing==id?vx(12):keyName(keys[a][s]),520+s*150,y,144,28,capturing==id,13);}
   button(500+a,L"↺",826,y,40,28,false,15);
  }else{
   for(int a=0;a<P_COUNT;a++,y+=31){txt(padActionName(a),292,y,220,29,14,ink);int id=520+a;
    button(id,capturing==id?vx(12):padName(padMap[a]),520,y,200,28,capturing==id,13);button(540+a,L"↺",726,y,40,28,false,15);}
   y+=6;slider(y,vx(20),396,padDead,8,60,L"%");y+=42;slider(y,vx(59),397,padDelay,80,600,L" ms");y+=42;slider(y,vx(19),398,padRate,25,250,L" ms");y+=44;
   button(442,(rumbleOn?L"✓  ":L"○  ")+vx(18),292,y,320,36,rumbleOn,15);
  }
  if(conflictWith>=0)txt(vx(13)+L"  "+(capturing>=520?padActionName(conflictWith):keyActionName(conflictWith)),292,688,400,30,14,red,0,true);
  button(444,vx(15),292,722,320,38,false,14);button(445,vx(16),630,722,330,38,false,14);
 }else{
  row(130,tr(27),15,{tr(0)},-1);
  row(176,tr(23),360,{ux(24),guideText(0),guideText(1),wx(X_CINEMATIC)},animMs==0?0:animMs==50?1:animMs==100?2:3);
  W labels[]={tr(41),ux(26),ux(34),ux(25),ux(33),ux(28)};
  bool on[]={hints,premoves,contrast,coords,symbols,bar};
  for(int j=0;j<6;j++)button(370+j,(on[j]?L"✓  ":L"○  ")+labels[j],295+223*(j%3),224+44*(j/3),215,38,on[j]);
  slider(318,tr(22),354,volume,0,100);
  button(17,tr(17)+(mute?L" ×":L" ♪"),295,362,323,38,!mute);
  const wchar_t* effectsLabel[]={L"Environmental animation",L"环境动画",L"環境動畫",L"背景のアニメーション",L"배경 애니메이션",L"Galaw ng kapaligiran",L"Анимация окружения",L"Umgebungsanimation",L"पृष्ठभूमि एनिमेशन",L"Animación ambiental",L"Animation du décor",L"Animação do ambiente",L"Animasi latar"};
  button(395,W(effectsLabel[lang])+L"  "+(effects()?W(L"✓"):ux(20)),630,362,330,38,effects(),13);
  txt(ux(14),295,408,654,26,14,gray);
  for(int i=0;i<5;i++)button(380+i,ux(16+i),295+(i?204+(i-1)*115:0),436,i?110:199,38,i==frequency);
  slider(482,ux(15),355,dialogPx,18,32);
  row(528,tr(6)+L" · "+ux(27),390,{ux(20),L"1",L"2",L"3",L"∞"},arrows);
  txt(vx(48),292,574,194,38,15,gray);for(int i=0;i<5;i++){hits.push_back({487.f+i*58,574,52,38,T+330+i});slab(487+i*58,574,52,38,annot[i],255,6);if(i==annotColor)slabEdge(485+i*58,572,56,42,ink,2,7);}
  button(442,(rumbleOn?L"✓  ":L"○  ")+vx(18),780,574,180,38,rumbleOn,13);
  button(440,vx(11)+L"  ›",295,628,323,44,false,15);button(441,vx(56)+(fullscreen?L"  ✓":L""),630,628,330,44,fullscreen,15);
  { // arrow opacity, each on its own: drag the bar, or select it to add 10 %
   W names[4]={L"✎  "+vx(48),vx(7),vx(68),L"⚡  "+ux(26)};
   for(int k=0;k<4;k++){float x0=295+(k%2)*335,y=684+(k/2)*32;opX[k]=x0+162;
    txt(names[k],x0,y,158,28,13,gray,0,false,true);hits.push_back({x0+156,y,174,28,600+k});
    box(x0+162,y+12,opacityW,5,0x2a2a36,255);box(x0+162,y+12,opacityW*(arrowPct[k]-10)/90,5,k==3?0x3aa0ff:k==2?0x2fe07a:0xc8c0a8,255);
    dot(x0+162+opacityW*(arrowPct[k]-10)/90,y+14.5f,7,ink,obsidian,1.5f);txt(to_wstring(arrowPct[k])+L"%",x0+282,y,48,28,13,ink,2);}}
 }
 for(auto&b:hits)if(b.id==keyFocus)border(b.x-1,b.y-1,b.w+2,b.h+2,gold,2);
}
void shownBoard(bool seats=true){
 int bottom=rot^(game==TAL);
 auto content=[&]{
  if(seats){seat(1-bottom,66);seat(bottom,752);}
  board();
 };
 if(editing){ // the set-up board stands in for the live position while editing
  State e;e.board=edBoard;for(int i=0;i<81;i++)e.promoted[i]=edProm[i];if(edDragging&&edDown>=0&&edDown<81)e.board[edDown]='.'; // the lifted piece is under the pointer, not on its square
e.hand=edHand;e.stm=edSide;
  State live=std::move(st);int c=cur,s0=sel;cur=0;sel=-1;st=std::move(e);content();st=std::move(live);cur=c;sel=s0;
  if(edDragging&&(edDown>=0||palDrag)){ // the piece follows the pointer, half transparent; the square it would land on is outlined
   char raw='.';bool up=false;if(edDown>=0){raw=edBoard[edDown];up=edProm[edDown];}else{auto p=palette();if(edBrush>=0&&edBrush<(int)p.size()){raw=p[edBrush].c;up=p[edBrush].prom;}}
   int t=boardAt(edMx,edMy);float d=unit();
   if(t>=0){int vs=rot?n*n-1-t:t;float tx=BX+(vs%n)*d,ty=BY+(vs/n)*d;bool ok=playable(t);border(tx+2,ty+2,d-4,d-4,ok?mint:red,3);}
   else if(edDown>=0&&raw!='.')border(BX-3,BY-3,BW+6,BW+6,red,2); // released here, the piece leaves the board
   if(raw!='.'){float keep=alphaScale;alphaScale=.62f;piece(game,raw,up,edMx-d*.5f,edMy-d*.55f,d);alphaScale=keep;}}
  return;
 }
 if(view>=0&&view<(int)tree.size()&&tree[view].has){
  State live=std::move(st);int c=cur;auto before=animAt;animAt=0;
  st=tree[view].snap;cur=view;content();cur=c;st=std::move(live);animAt=before;
 }else content();
}
void liveLayer(){
 if(effects()){corona();eyeSaw();drawFx();bassMeter(true);}
 if(drag>=0&&drag<n*n){float d=unit();piece(game,st.board[drag],st.promoted[drag],mx-d/2,my-d/2,d);}
}
ImagePtr chassis;
void draw(bool dynamic=true){
 bindRows();hits.clear();lens={};g->SetSmoothingMode(G::SmoothingModeAntiAlias);g->SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit);
 if(!chassis){
  chassis=make_unique<G::Bitmap>(1260,810,PixelFormat32bppPARGB);
  auto live=g;G::Graphics plate(chassis.get());g=&plate;
  g->SetSmoothingMode(G::SmoothingModeAntiAlias);g->SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit);
  backdrop();
  box(302,62,626,39,obsidian,248);box(302,748,626,44,obsidian,250);
  box(278,109,18,610,obsidian,215);box(310,731,610,17,obsidian,215);
  fixedTop();portraitPanel();boardTrim();
  g=live;
 }
 if(viewW>0&&(ox>1||oy>1)&&scale>0){
  float L=-ox/scale,T=-oy/scale,WW=viewW/scale,HH=viewH/scale;
  static G::Bitmap* outer=nullptr;static int ow=0,oh=0,oL=0,oT=0; // kept until exit on purpose: freeing it after GDI+ shuts down would crash
  if(!outer||ow!=int(WW)+1||oh!=int(HH)+1||oL!=int(floorf(L))||oT!=int(floorf(T))){ // rebuilt only when the window size changes
   ow=int(WW)+1;oh=int(HH)+1;oL=int(floorf(L));oT=int(floorf(T));int l0=oL,t0=oT;
   delete outer;outer=raster(ow/2+1,oh/2+1,[l0,t0](int x,int y)->C{int u=2*x+l0,v=2*y+t0; /* half resolution: a resize stays quick */return u>=0&&u<1260&&v>=0&&v<810?bg:lavaPixel(u,v,false);}).release();}
  auto im=g->GetInterpolationMode();g->SetInterpolationMode(G::InterpolationModeNearestNeighbor);
  fitted(outer,float(oL),float(oT),float(ow/2+1)*2,float(oh/2+1)*2);g->SetInterpolationMode(im);
  box(L,T,-L,HH,obsidian,150);box(1260,T,WW+L-1260,HH,obsidian,150);box(0,T,1260,-T,obsidian,150);box(0,810,1260,HH+T-810,obsidian,150);
  ln(-.5f,0,-.5f,810,accent(),1.5f,120);ln(1260.5f,0,1260.5f,810,accent(),1.5f,120);}
 fitted(chassis.get(),0,0,1260,810);
 identity();consoleLeft();shownBoard();history();
 if(menu)settings();else{if(panelFocus||!choice.empty())for(auto&b:hits)if(b.id==keyFocus){border(b.x-2,b.y-2,b.w+4,b.h+4,obsidian,5);border(b.x-2,b.y-2,b.w+4,b.h+4,gold,2.5f);}if(dynamic)liveLayer();}
 linkBadge();
 if(!menu&&now()-openErrorAt<4000){slab(BX+20,BY+14,BW-40,52,0x1a0a0e,245,8);slabEdge(BX+20,BY+14,BW-40,52,red,2,8);txt(L"⚠  "+vx(72),BX+30,BY+14,BW-60,52,16,ink,1,true,true);} // a refused file, game unchanged
 if(confirmFor)confirmOverlay(); // drawn over every screen, and only its buttons can be pressed
 if(!menu&&game==SHOGI&&forcedAt&&now()-forcedAt<3200){slab(BX+20,BY+BW-70,BW-40,52,0x0e1a12,245,8);slabEdge(BX+20,BY+BW-70,BW-40,52,mint,2,8);txt(L"▲  "+wy(Y_MUSTPROMOTE),BX+30,BY+BW-70,BW-60,52,15,ink,1,true,true);} // a promotion that was not a choice
}
