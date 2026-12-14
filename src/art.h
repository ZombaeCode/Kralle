#pragma once
namespace G=Gdiplus;
using C=unsigned int;
// Volcanic: colours taken from the Kralle portrait (hair green, blue/red eyes, ivory skin, charcoal clothing)
// over obsidian and basalt, with magma kept for heat, danger and decisive moments.
constexpr C bg=0x080a0b,panel=0x121619,tile=0x23282c,lineC=0x394044,ink=0xfff5df,gray=0xbcb9ae,mint=0x9bea9a,deep=0x15352b,gold=0xffc377,red=0xff5140;
constexpr C hair=0x309e45,eyeBlue=0x1870c0,eyeRed=0xdf3230,skin=0xfdfad9,cloth=0x343a3f,outline=0x212c20,magma=0xff5a1a,ember=0xffb347,obsidian=0x050608;
G::Graphics* g;
// Arrow opacity: manual, alternatives, best suggestion, premoves (percent). alphaScale is set only while an arrow is drawn.
int arrowPct[4]={40,30,85,70};float alphaScale=1,opX[4]={},opacityW=110;
G::Color color(C c,int a=255){return G::Color(BYTE(clamp(int(a*alphaScale),0,255)),(c>>16)&255,(c>>8)&255,c&255);}
void box(float x,float y,float w,float h,C c,int a=255){G::SolidBrush b(color(c,a));g->FillRectangle(&b,x,y,w,h);}
void ln(float x,float y,float u,float v,C c,float width=1,int alpha=255){
 G::Pen p(color(c,alpha),width);p.SetStartCap(G::LineCapRound);p.SetEndCap(G::LineCapRound);g->DrawLine(&p,x,y,u,v);
}
void dot(float x,float y,float r,C c,C border=0,float weight=1,int alpha=255){
 G::SolidBrush b(color(c,alpha));g->FillEllipse(&b,x-r,y-r,r*2,r*2);
 if(border){G::Pen p(color(border),weight);g->DrawEllipse(&p,x-r,y-r,r*2,r*2);}
}
void poly(initializer_list<G::PointF> pts,C c,C border=0,float w=2){
 G::SolidBrush b(color(c));g->FillPolygon(&b,pts.begin(),(int)pts.size());if(border){G::Pen p(color(border),w);p.SetLineJoin(G::LineJoinRound);g->DrawPolygon(&p,pts.begin(),(int)pts.size());}
}
void polyV(const vector<G::PointF>&pts,C c,C border=0,float w=2){ // the same, for shapes built at run time
 G::SolidBrush b(color(c));g->FillPolygon(&b,pts.data(),(int)pts.size());if(border){G::Pen p(color(border),w);p.SetLineJoin(G::LineJoinRound);g->DrawPolygon(&p,pts.data(),(int)pts.size());}
}
map<tuple<int,int,int>,unique_ptr<G::Font>> fontCache;
map<tuple<int,char,int,int,int>,unique_ptr<G::Bitmap>> pieceCache;
unique_ptr<G::Bitmap> cardArt;
#ifdef PROBE_BUILD
set<W> clippedText;vector<W> drawnText;bool recordText=false; // tests: every string a screen draws
struct TextBox{float x,y,w,h;W t;};vector<TextBox> textBoxes;bool recordBoxes=false; // tests: where the letters of each string actually are
#endif
void txt(W t,float x,float y,float w,float h,float size,C c=ink,int align=0,bool bold=false,bool wrap=false,bool serif=false){
 if(t.empty())return;
 #ifdef PROBE_BUILD
 if(recordText)drawnText.push_back(t);
 #endif
 G::SolidBrush b(color(c));G::StringFormat f;
 f.SetAlignment((G::StringAlignment)align);f.SetLineAlignment(G::StringAlignmentCenter);
 if(!wrap)f.SetFormatFlags(G::StringFormatFlagsNoWrap);
 f.SetTrimming(G::StringTrimmingEllipsisCharacter);
 G::RectF rect(x,y,w,h);
 static map<tuple<W,int,int,int,int,int>,float> cache;
 G::PointF ruler[2]={{0,0},{100,0}};
 g->TransformPoints(G::CoordinateSpaceDevice,G::CoordinateSpaceWorld,ruler,2);
 auto key=make_tuple(t,int(w),int(h),int(size),bold+2*wrap+4*serif,int(roundf(ruler[1].X-ruler[0].X)));
 if(cache.size()>2048)cache.clear();
 auto it=cache.find(key);if(it!=cache.end())size=it->second;
 for(;;){
  auto&cached=fontCache[{int(size*10),bold,serif}];
  if(!cached)cached=make_unique<G::Font>(serif?L"Georgia":L"Segoe UI",size,bold?G::FontStyleBold:G::FontStyleRegular,G::UnitPixel);
  auto&font=*cached;
  #ifdef PROBE_BUILD
  auto note=[&]{if(!recordBoxes)return;G::RectF bd;g->MeasureString(t.c_str(),-1,&font,rect,&f,&bd);G::RectF::Intersect(bd,bd,rect);if(bd.Width>1&&bd.Height>1)textBoxes.push_back({bd.X,bd.Y,bd.Width,bd.Height,t});};
  #else
  auto note=[]{};
  #endif
  if(it!=cache.end()){note();g->DrawString(t.c_str(),-1,&font,rect,&f,&b);return;}
  G::RectF bound;
  g->MeasureString(t.c_str(),-1,&font,wrap?G::RectF(x,y,w,1000):G::RectF(x,y,5000,1000),&f,&bound);
  #ifdef PROBE_BUILD
  if(size<=10&&!(wrap?bound.Height<=h+1:bound.Width<=w))clippedText.insert(t); // test builds list every label that still does not fit
  #endif
  if(size<=10||(wrap?bound.Height<=h:bound.Width<=w-4)){cache.emplace(key,size);note();g->DrawString(t.c_str(),-1,&font,rect,&f,&b);return;}size-=1;
 }
}
bool fitsLine(const W&t,float w,float size,bool bold){ // would this label fit on one line at this size?
 auto&cached=fontCache[{int(size*10),bold,false}];if(!cached)cached=make_unique<G::Font>(L"Segoe UI",size,bold?G::FontStyleBold:G::FontStyleRegular,G::UnitPixel);
 G::StringFormat f;f.SetFormatFlags(G::StringFormatFlagsNoWrap);G::RectF bound;g->MeasureString(t.c_str(),-1,cached.get(),G::RectF(0,0,5000,1000),&f,&bound);return bound.Width<=w-4;}
void gem(float x,float y,float r,C c){poly({{x,y-r},{x+r*.7f,y},{x,y+r},{x-r*.7f,y}},c);}
void border(float x,float y,float w,float h,C c,float b=1){G::Pen p(color(c),b);g->DrawRectangle(&p,x,y,w,h);}
void frame(float x,float y,float w,float h,C c){
 border(x,y,w,h,c);for(int a:{0,1})for(int b:{0,1}){
  float u=x+a*w,v=y+b*h;ln(u,v+(1-2*b)*14,u+(1-2*a)*14,v,c,1.5f);gem(u,v,3,c);}
}
bool symbols=false,contrast=false;
void originalPiece(int game,char raw,bool prom,float x,float y,float d){
 constexpr C gold=0xecc881,deep=0x143c30; // approved piece artwork keeps its original colours whatever the interface palette
 if(raw=='.')return;
 auto save=g->Save();g->TranslateTransform(x,y);g->ScaleTransform(d/100,d/100);
 bool first=isupper(raw);char p=toupper(raw);
 bool light=game==TAL?!first:first;
 C body=light?0xfff4d9:0x161626,edge=light?0x252235:0x090d17,shade=light?0xc6b898:0x41415a,detail=light?0x373044:0xd9c69d,jewel=light?0x11644b:0x94f5bd;
 if(game==TAL){
  dot(50,54,41,edge);dot(50,49,40,shade,edge,3);dot(50,46,36,body,edge,2);
  dot(50,46,29,body,detail,1.7);for(int i=0;i<16;i++)gem(50+32*cos(i*.392699),46+32*sin(i*.392699),2,detail);
  if(p=='K'){poly({{27,34},{41,45},{50,24},{59,45},{73,34},{66,59},{34,59}},gold,edge,2);ln(35,64,65,64,detail,3);gem(50,48,7,deep);}
  else{for(float a:{0.f,90.f,180.f,270.f}){auto z=g->Save();g->TranslateTransform(50,46);g->RotateTransform(a);poly({{0,-23},{7,-10},{0,-3},{-7,-10}},detail);g->Restore(z);}gem(50,46,7,jewel);}
 }else if(game==SHOGI){
  if(!first){g->TranslateTransform(100,100);g->RotateTransform(180);}
  poly({{8,93},{16,21},{50,6},{84,21},{92,93}},0x987040,edge,3);
  poly({{10,88},{18,20},{50,7},{82,20},{90,88}},first?0xffe2a9:0xf4c17f,edge,2);
  W s(1,p);if(prom)s=L"+"+s;
  if(!symbols){int i=(int)S("PLNSGBRK").find(p);if(i>=0)s=W(1,(prom?L"と杏圭全金馬龍王":L"歩香桂銀金角飛玉")[i]);}
  txt(s,12,14,76,72,48,prom?0xaa2424:0x21180e,1,true);
 }else{
  auto shape=[&](initializer_list<G::PointF> points){poly(points,body,edge,3);};
  if(p=='N'){
   // Scalloped bat wing, three finger bones and a pricked horse ear.
   G::GraphicsPath wing;
   wing.AddBezier(47,59,28,48,29,18,4,10);
   wing.AddBezier(4,10,14,25,12,32,3,42);
   wing.AddBezier(3,42,16,37,20,46,12,60);
   wing.AddBezier(12,60,23,52,30,59,28,71);
   wing.AddLine(28,71,47,59);
   G::SolidBrush membrane(color(shade));G::Pen bone(color(edge),3.f);
   g->FillPath(&membrane,&wing);g->DrawPath(&bone,&wing);
   ln(7,14,39,57,detail,2);ln(7,40,38,56,detail,2);ln(15,57,39,56,detail,2);
   shape({{23,79},{37,60},{35,46},{25,34},{46,22},{45,7},{59,17},{72,17},{68,29},{88,50},{81,61},{69,61},{55,50},{60,61},{74,79}});
   poly({{27,76},{43,53},{37,34},{48,26},{48,48},{54,65},{45,75}},shade);
   ln(61,33,68,35,detail,3);dot(78,51,2,detail);ln(63,51,77,57,detail,2);
  }else if(p=='R'){
   shape({{18,15},{32,15},{32,27},{43,27},{43,13},{57,13},{57,27},{68,27},{68,15},{82,15},{80,37},{70,46},{74,78},{26,78},{30,46},{20,37}});
   ln(26,39,74,39,detail,3);poly({{40,76},{41,57},{50,48},{59,57},{60,76}},detail);ln(50,56,50,75,body,2);
   for(int i:{32,50,68})dot(i,33,2,detail);
  }else if(p=='P'){
   shape({{27,77},{35,61},{23,52},{36,44},{64,44},{77,52},{65,61},{73,77}});
   shape({{33,44},{31,30},{39,21},{50,15},{61,21},{69,30},{67,44},{50,56}});
   poly({{34,32},{50,36},{66,32},{61,41},{53,42},{50,50},{47,42},{39,41}},detail);
   ln(50,20,50,33,shade,3);gem(50,65,7,jewel);
  }else if(p=='B'){
   shape({{21,77},{30,54},{23,30},{35,39},{39,21},{50,5},{61,21},{65,39},{77,30},{70,54},{79,77}});
   poly({{40,50},{42,33},{50,20},{58,33},{60,50}},detail);gem(50,36,9,body);ln(31,55,69,55,detail,3);
   for(int i:{38,50,62})ln(i,63,i-2,75,shade,4);
  }else{
   shape({{19,78},{32,56},{14,36},{38,43},{62,43},{86,36},{68,56},{81,78}});
   poly({{25,46},{50,63},{75,46},{61,74},{39,74}},shade);
   if(p=='K'){
    shape({{32,24},{50,16},{68,24},{65,44},{50,57},{35,44}});
    ln(50,5,50,22,edge,6);ln(42,11,58,11,edge,5);ln(50,6,50,20,body,2);
    poly({{33,27},{50,34},{67,27},{62,39},{38,39}},detail);
    for(float i:{43,57})poly({{i-3,41},{i+3,41},{i,49}},detail);
   }else{
    shape({{17,17},{36,31},{31,11},{44,24},{50,5},{56,24},{69,11},{64,31},{83,17},{68,44},{50,52},{32,44}});
    for(float i:{17,31,50,69,83})dot(i,i==50?6:abs(i-50)>25?17:11,3,body,edge,2);
    gem(50,34,10,detail);gem(50,34,5,jewel);
   }gem(50,65,9,jewel);
  }
  float a=p=='P'?24:17;
  shape({{a,89},{a+1,82},{a+8,76},{92-a,76},{99-a,82},{100-a,89}});
  ln(a+6,83,94-a,83,shade,3);
 }
 g->Restore(save);
}
// Small contact shadows and a polished bevel, computed once per native sprite.
// Leave every pixel of the director-approved knight silhouette alone.
void relief(G::Bitmap* im,int side,int game,char raw){
 if(game==CHESS&&toupper(raw)=='N')return;
 G::BitmapData lock{};G::Rect rect(0,0,side,side);
 if(im->LockBits(&rect,G::ImageLockModeRead|G::ImageLockModeWrite,PixelFormat32bppPARGB,&lock)!=G::Ok)return;
 vector<C> source(side*side);
 for(int y=0;y<side;y++)memcpy(&source[y*side],(BYTE*)lock.Scan0+y*lock.Stride,side*4);
 int shift=max(1,side/27);
 auto level=[&](int i,int j)->int{if(i<0||j<0||i>=side||j>=side)return 0;C u=source[i+j*side];return ((u>>8)&255)+int(u>>24)/3;};
 for(int y=0;y<side;y++){
  auto row=(C*)((BYTE*)lock.Scan0+y*lock.Stride);
  for(int x=0;x<side;x++){
   C c=source[y*side+x];int a=c>>24;
   if(!a){
    if(y>shift&&level(x,y-shift)>80)row[x]=0x58000000;
    else if(y>shift&&level(x-1,y-shift-1)>80)row[x]=0x23000000;
    continue;
   }
   float u=x/float(side),v=y/float(side);
   float edge=clamp((level(x+1,y+1)-level(x-1,y-1))*.19f,-30.f,31.f);
   float base=game==TAL?19.f*(.7f-v-u*.55f):9.f*(.7f-v-u*.45f);
   float gleam=expf(-powf((u+v*.42f-.46f)*12,2.f));
   float delta=(edge+base+13*gleam)*a/255;
   auto cv=[&](int b,float tint){return C(clamp(int(b+delta*tint),0,a));};
   row[x]=(c&0xff000000)|cv((c>>16)&255,1.1f)<<16|cv((c>>8)&255,1)<<8|cv(c&255,.87f);
  }
 }
 im->UnlockBits(&lock);
}
void piece(int game,char raw,bool prom,float x,float y,float d){
 if(raw=='.')return;
 G::PointF point[2]={{x,y},{x+d,y+d}};
 g->TransformPoints(G::CoordinateSpaceDevice,G::CoordinateSpaceWorld,point,2);
 int side=clamp(int(round(point[1].X-point[0].X)),8,512);
 if(pieceCache.size()>150)pieceCache.clear();
 auto& im=pieceCache[{game,raw,prom,symbols,side}];
 if(!im){
  im=make_unique<G::Bitmap>(side,side,PixelFormat32bppPARGB);
  {G::Graphics canvas(im.get());canvas.SetSmoothingMode(G::SmoothingModeAntiAlias);canvas.SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit);
  auto prev=g;g=&canvas;originalPiece(game,raw,prom,0,0,side);g=prev;}
  relief(im.get(),side,game,raw);
 }
 auto state=g->Save();g->ResetTransform();if(alphaScale<.999f){G::ColorMatrix cm={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,alphaScale,0},{0,0,0,0,1}}};G::ImageAttributes ia;ia.SetColorMatrix(&cm); // a dragged ghost
  g->DrawImage(im.get(),G::Rect(int(round(point[0].X)),int(round(point[0].Y)),side,side),0,0,(INT)im->GetWidth(),(INT)im->GetHeight(),G::UnitPixel,&ia);}
 else g->DrawImage(im.get(),int(round(point[0].X)),int(round(point[0].Y)),side,side);g->Restore(state);
}
