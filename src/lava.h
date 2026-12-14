#pragma once
// Glass, slag and a split coronal iris. Static light is baked in RAM, dynamic light uses the same contours.
#include <chrono>
using ImagePtr=unique_ptr<G::Bitmap>;
ImagePtr lavaArt,aperture[4],housing[4],stone[6];
long long lastFx=0;
bool reduced=false;
bool effects(){return !reduced&&animMs!=0;}
float hsh(unsigned i){i*=2654435761u;i^=i>>15;i*=2246822519u;i^=i>>13;return (i&0xffff)/65535.f;}
float sat(float x){return clamp(x,0.f,1.f);}
float ease(float t){t=sat(t);return t*t*(3-2*t);}
float sqf(float q){return q*q;}
float lerpf(float a,float b,float t){return a+(b-a)*t;}
float field(float x,float y){
 int a=int(floorf(x)),b=int(floorf(y));unsigned k=unsigned(a)+unsigned(b)*7877u;
 float u=ease(x-a),v=ease(y-b);
 return lerpf(lerpf(hsh(k),hsh(k+1),u),lerpf(hsh(k+7877),hsh(k+7878),u),v);
}
float stoneNoise(float x,float y){
 return field(x,y)*.55f+field(y*2.14f+21,x*2.14f)*.26f+field(x*5.1f,y*5.1f)*.13f+field(y*13,x*13)*.06f;
}
C rgbf(float r,float v,float b){return (C(clamp(r,0.f,255.f))<<16)|(C(clamp(v,0.f,255.f))<<8)|C(clamp(b,0.f,255.f));}
C mix(C a,C b,float t){t=sat(t);return rgbf(lerpf(a>>16,b>>16,t),lerpf((a>>8)&255,(b>>8)&255,t),lerpf(a&255,b&255,t));}
C thermal(float v,int kind=0){
 float r=303*v,vv=191*sqf(v)+20*v,b=28*v+220*max(0.f,v-.86f);
 if(kind==1)return rgbf(vv*.64f,275*v,vv*.74f+60*v);
 if(kind==2)return rgbf(r,vv*.42f,b+16*v);
 if(kind==3)return rgbf(vv+24*v,210*v,275*v);
 return rgbf(r,vv,b);
}
C addGlow(C a,C b){return rgbf((a>>16)+(b>>16),((a>>8)&255)+((b>>8)&255),(a&255)+(b&255));}
constexpr float tau=6.28318531f;
template<typename Pixel> ImagePtr raster(int w,int h,Pixel pixel){
 auto out=make_unique<G::Bitmap>(w,h,PixelFormat32bppPARGB);G::BitmapData d{};
 G::Rect rect(0,0,w,h);require(out->LockBits(&rect,G::ImageLockModeWrite,PixelFormat32bppPARGB,&d)==G::Ok);
 for(int y=0;y<h;y++){
  auto line=(C*)((BYTE*)d.Scan0+y*d.Stride);
  for(int x=0;x<w;x++)line[x]=0xff000000|pixel(x,y);
 }
 out->UnlockBits(&d);return out;
}
void fade(float x,float y,float w,float h,C top,C bottom,int a=255,int b=255){
 if(w<=0||h<=0)return;
 G::LinearGradientBrush brush(G::PointF(x,y-1),G::PointF(x,y+h+1),color(top,a),color(bottom,b));g->FillRectangle(&brush,x,y,w,h);
}
void slab(float x,float y,float w,float h,C c,int a=255,float k=9){
 G::PointF p[]={{x+k,y},{x+w,y},{x+w,y+h-k},{x+w-k,y+h},{x,y+h},{x,y+k}};
 G::SolidBrush b(color(c,a));g->FillPolygon(&b,p,6);
}
void slabEdge(float x,float y,float w,float h,C c,float wt=1.5f,float k=9,int a=255){
 G::PointF p[]={{x+k,y},{x+w,y},{x+w,y+h-k},{x+w-k,y+h},{x,y+h},{x,y+k}};
 G::Pen pen(color(c,a),wt);g->DrawPolygon(&pen,p,6);
}
void fang(float x,float y,float r,C c){poly({{x-r*.55f,y-r},{x+r*.55f,y-r*.44f},{x,y+r}},c);}
void slash(float x,float y,int count,float h,C c,float step=6){
 for(int i=0;i<count;i++){float l=x+i*step;poly({{l,y+h},{l+step*.48f,y+h},{l+h*.55f+step*.48f,y},{l+h*.55f,y}},c);}
}
void arc(float x,float y,float r,float a,float len,C col,float w=1,int alpha=255){
 G::Pen p(color(col,alpha),w);g->DrawArc(&p,x-r,y-r,2*r,2*r,a,len);
}
void halo(float x,float y,float r,C c,int power){
 G::GraphicsPath path;path.AddEllipse(x-r,y-r,r*2,r*2);G::PathGradientBrush p(&path);
 p.SetCenterColor(color(c,power));G::Color rim=color(c,0);int count=1;p.SetSurroundColors(&rim,&count);g->FillPath(&p,&path);
}
// Cache native-pixel resamples to avoid a GDI+ scaling pass on every interaction.
map<tuple<G::Bitmap*,int,int>,ImagePtr> scaled;
void fitted(G::Bitmap* image,float x,float y,float w,float h){
 G::PointF p[2]={{x,y},{x+w,y+h}};
 g->TransformPoints(G::CoordinateSpaceDevice,G::CoordinateSpaceWorld,p,2);
 int l=lroundf(p[0].X),t=lroundf(p[0].Y),a=lroundf(p[1].X)-l,b=lroundf(p[1].Y)-t;
 if(a<1||b<1)return;
 if(image->GetWidth()!=a||image->GetHeight()!=b){
  if(scaled.size()>24)scaled.clear();
  auto&im=scaled[{image,a,b}];
  if(!im){im=make_unique<G::Bitmap>(a,b,PixelFormat32bppPARGB);G::Graphics cg(im.get());cg.SetInterpolationMode(G::InterpolationModeBilinear);
   cg.SetPixelOffsetMode(G::PixelOffsetModeHalf);cg.DrawImage(image,0,0,a,b);}
  image=im.get();
 }
 auto z=g->Save();g->ResetTransform();g->DrawImage(image,l,t,a,b);g->Restore(z);
}
C lavaPixel(int x,int y,bool holes){ // one formula for the layout and for any window space beyond it, so the cracks continue
  if(holes&&(y<61||(x>306&&x<924&&y>108&&y<722)||(x>966&&x<1224&&y>83&&y<778)||
     (x>26&&x<268&&y>83&&y<332)||(x>32&&x<264&&y>351&&y<520)))return bg;
  float u=x+.25f*y,v=y-.11f*x;
  float w=stoneNoise(u*.014f,v*.014f),t=stoneNoise(v*.027f,u*.022f);
  float s=u*.012f+w*.48f+t*.08f,q=v*.012f+t*.34f+w*.14f;
  int k=int(floorf(s)),l=int(floorf(q));
  float d1=20,d2=20,plate=0,dark=0;
  for(int i=k-1;i<=k+1;i++)for(int j=l-1;j<=l+1;j++){
   unsigned id=i*2137u+j*65773u;
   float a=s-i-.08f-hsh(id)*.84f,b=q-j-.08f-hsh(id+1)*.84f,d=a*a+b*b;
   if(d<d1){d2=d1;d1=d;plate=hsh(id+2);dark=.5f+.5f*(a-b);}else d2=min(d2,d);
  }
  float gap=fabsf(sqrtf(d1)-sqrtf(d2)),grain=hsh(x*91u+9377u*y);
  float h=1-sat(abs(x-610.f)/665.f);
  float hot=.73f+.27f*cosf(y*.018f+x*.011f)+.33f*(1-h)+.42f*ease((y-580.f)/230);
  float heat=hot*(.41f+t)*(.58f+.46f*ease(y/790.f));
  float cut=gap/(.006f+.014f*t+.017f*sqf(w));
  float intensity=heat*(.87f/(1+cut*cut)+.5f/(1+cut*.54f)+.22f/(1+cut*.085f));
  float face=3+15*plate+9*dark+17*(t-.5f)+grain*5+6*(w-.5f);
  if(gap<.052f)face*=.5f;
  if(gap>.052f&&gap<.062f)face+=20*dark;
  auto base=rgbf(face*.79f,face*.9f,face+1);
  return addGlow(base,thermal(max(0.f,intensity*(.86f+.28f*grain))));
}
void buildLava(){
 lavaArt=raster(1260,810,[](int x,int y)->C{return lavaPixel(x,y,true);});
}
void backdrop(){
 if(!lavaArt)buildLava();
 auto im=g->GetInterpolationMode();g->SetInterpolationMode(G::InterpolationModeNearestNeighbor);
 fitted(lavaArt.get(),0,0,1260,810);g->SetInterpolationMode(im);
}
int outcome(){return !st.end?0:st.end==3?3:mode==0&&st.end-1==seatAI?2:1;}
C accent(){return st.end?(outcome()==3?0x91d1ff:outcome()==2?red:mint):st.check?red:magma;}
float heatLevel(){
 if(st.end)return .98f;if(st.check)return .82f;
 if(activeTime&&mode!=2&&cur&&leftMs[st.stm]+period<10000)return .67f;
 return .14f;
}
// Radial filaments, a liquid horizon and broken diffraction spikes.
// All coordinates in the lens shader are in radii from the centre of the aperture.
void bakeEye(){
 vector<array<C,3>> tones(540*540,{panel,panel,panel});
 aperture[0]=raster(540,540,[&](int x,int y)->C{
  float u=(x-270.f)/155.f,v=(y-270.f)/155.f;
  float r=max(.0001f,sqrtf(u*u+v*v)),a=atan2f(v,u),px=u/r,py=v/r;
  float grain=hsh(13999u*y+x);
  if(r>1.72f)return panel;
  float f=stoneNoise(u*6+11,v*6),f2=stoneNoise(u*14+f*3,v*14+f*3);
  float cloud=stoneNoise(px*7+f,py*7+f);
  float tendril=field(px*64+6*f2,py*64+6*f2);
  float turbulence=.6f*f+.4f*f2;
  float strand=powf(tendril,3.f)*(.3f+cloud);
  float delta=r-(.94f+.055f*turbulence+.013f*sinf(7*a));
  float corona=.44f/(1+sqf(delta*15))+.89f/(1+sqf(delta*88));
  corona+=(.15f+strand*1.22f)*expf(-abs(delta)*5)*(.25f+cloud+f);
  corona+=.3f*expf(-abs(delta)*3)*f2;
  float flame=delta-(f-.48f)*.81f;
  corona+=.24f/(1+sqf(62*flame))*ease((r-.75f)*6);
  float blade=abs(v)+.02f;
  corona+=.17f*expf(-blade*21)*ease((abs(u)-.62f)*2);
  auto rock=rgbf(6+grain*4,9+grain*4,11+grain*6);
  
  float inner=expf(-sqf((r-.48f)*3.7f));
  float fil=.36f+.36f*field(px*21+f2,py*21+f2)+.63f*strand;
  float iris=inner*fil*(.3f+f2)+.09f*field(u*14,v*14);
  iris+=.45f/(1+sqf((r-.53f)*60));
  iris+=.4f/(1+sqf((r-.33f)*70));
  float fiss=abs(u)*4.65f+powf(abs(v)*1.68f,1.45f);
  iris=iris*ease((fiss-.9f)*6)+1.15f/(1+sqf((fiss-1)*16));
  if(fiss<.93f)iris*=.12f;
  float fadeOut=ease((1.72f-r)*3);
  auto tintFor=[&](int kind){
  C c=addGlow(rock,thermal(corona*(.83f+grain*.24f)*fadeOut,kind));
  if(r<.84f){
   int tint=kind?kind:(u<0?3:2);
   auto splitColor=thermal(iris*(.98f+.22f*grain),tint);
   if(!kind&&u<0)splitColor=rgbf((splitColor>>16)*.48f,((splitColor>>8)&255)*.74f,(splitColor&255));
   auto rim=thermal(.63f/(1+sqf((r-.73f)*65)),kind);
   c=addGlow(c,addGlow(splitColor,rim));
  }
  return mix(panel,c,fadeOut);};
  for(int k=1;k<=3;k++)tones[y*540+x][k-1]=tintFor(k);
  return tintFor(0);
 });
 for(int k=1;k<=3;k++)aperture[k]=raster(540,540,[&](int x,int y){return tones[y*540+x][k-1];});
}
void engrave(int kind){
 housing[kind]=std::move(aperture[kind]);
 auto prev=g;G::Graphics lathe(housing[kind].get());g=&lathe;
 g->SetSmoothingMode(G::SmoothingModeAntiAlias);g->TranslateTransform(270,270);g->ScaleTransform(2,2);
 C fire=kind==1?mint:kind==3?0x96d7ff:kind==2?red:ember;
 for(int i=0;i<3;i++){
  float a=i*120.f;
  arc(0,0,107,a-51,102,0x323539,1);arc(0,0,103,a+15,41,0x616267,1.1f);
  arc(0,0,93,a-24,38,fire,1,130);
 }
 for(int i=0;i<96;i++){
  float a=i*tau/96;float r=i%8?105:99;
  ln(r*cosf(a),r*sinf(a),109*cosf(a),109*sinf(a),i%8?0x56585b:fire,i%8?.7f:2.f);
 }
 for(int i=0;i<6;i++){
  auto z=g->Save();g->RotateTransform(i*60.f+30);
  // black containment vanes, split along their machined bevel
  poly({{-9,-119},{14,-113},{9,-104},{3,-92},{-6,-87},{-3,-103}},0x080b0d,0x2d3437,1);
  poly({{-9,-119},{12,-113},{5,-110},{-2,-102}},0x42484d);
  ln(-3,-104,-6,-88,fire,1.2f);g->Restore(z);
 }
 for(int i:{-1,1}){
  float u=135*i;ln(u,0,112*i,0,fire,1.3f);dot(112*i,0,2,fire);
 }
 g=prev;
}
void reactor(float x,float y,float size,int kind){
 if(!housing[kind])engrave(kind);
 fitted(housing[kind].get(),x-size*.5f,y-size*.5f,size,size);
}
void sigil(float x,float y,float s){
 auto z=g->Save();g->TranslateTransform(x,y);g->ScaleTransform(s/24,s/24);
 for(float n:{1.f,-1.f}){
  poly({{n*2,-9},{n*23,-21},{n*15,-3},{n*20,1},{n*7,22},{n*8,7},{n*2,3}},n>0?0xff6731:mint);
  poly({{n*3,-5},{n*19,-15},{n*12,-3},{n*15,1},{n*9,7},{n*3,4}},obsidian);
  poly({{n*3,-2},{n*13,-7},{n*9,0},{n*3,2}},n>0?0xff5234:0x76c7ff);
 }
 poly({{0,-11},{2,2},{0,16},{-2,2}},ink);
 for(float n:{-1.f,1.f}){ln(n*6,-9,n*18,-16,ink,.9f,200);ln(n*9,12,n*14,3,obsidian,1.5f);}
 dot(0,1,1.9f,obsidian);dot(0,1,.9f,mint);g->Restore(z);
}
void wordmark(float x,float y){
 auto z=g->Save();g->TranslateTransform(x,y);G::Matrix shear(1,0,-.14f,1,0,0);g->MultiplyTransform(&shear);
 // Cut-metal letterforms, designed on a 24 by 30 grid.
 poly({{0,0},{7,0},{7,12},{16,0},{25,0},{13,15},{25,33},{15,30},{7,18},{7,30},{0,34}},ink);
 g->TranslateTransform(28,0);
 poly({{0,0},{18,0},{23,5},{23,14},{17,18},{24,30},{15,30},{9,19},{7,19},{7,30},{0,30},{0,13},{15,13},{15,6},{0,6}},ink);
 box(0,4,7,12,ink);ln(16,1,21,6,skin,1.2f);g->TranslateTransform(26,0);
 poly({{0,30},{11,-1},{19,-1},{30,30},{22,30},{15,7},{8,30}},ink);
 poly({{10,25},{14,18},{22,18},{25,25}},magma);poly({{13,21},{17,18},{15,25}},gold);g->TranslateTransform(33,0);
 for(int i=0;i<2;i++){poly({{0,0},{7,0},{7,23},{22,23},{18,30},{0,30}},ink);poly({{0,30},{7,24},{7,30}},i?0xffad81:mint);g->TranslateTransform(23,0);}
 poly({{0,0},{25,0},{21,6},{7,6},{7,12},{20,12},{16,18},{7,18},{7,24},{23,24},{21,30},{0,30}},ink);
 g->Restore(z);
}
void shards(float cx,float cy,float d){
 if(!effects()||fxSq<0||view>=0)return;
 float z=(now()-fxAt)/520.f;if(z<0||z>=1)return;
 C c=surgeType==2?mint:surgeType==3?red:ember;
 for(int i=0;i<19;i++){
  float a=tau*hsh(i+fxSq*99),r0=d*(.12f+.66f*(1-sqf(1-z)))*(.68f+.58f*hsh(i+11)),r1=r0+d*.2f*(1-z);
  ln(cx+cosf(a)*r0,cy+sinf(a)*r0, cx+cosf(a)*r1,cy+sinf(a)*r1,i%3?c:ink,1.4f*(1-z)+.6f,int(236*(1-z)));
 }
 arc(cx,cy,d*(.29f+.38f*z),0,360,c,2.8f-2*z,int(180*(1-z)));
}
