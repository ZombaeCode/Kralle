#pragma once
// Hardware rails follow the corners, leaving coordinates and targets clear.
void rail(float x,float y,float w,float h,C c){
 slab(x,y,w,h,panel,255,12);slabEdge(x,y,w,h,0x404347,1,12);
 ln(x+12,y,x+min(w*.42f,92.f),y,c,2);
 ln(x+1,y+12,x+11,y+1,c,1.6f);
 ln(x+w-12,y+h,x+w-1,y+h-11,c,1.6f);
}
void bolt(float x,float y){
 dot(x,y,4,0x070809,0x49494a,.9f);dot(x,y,2.6f,0x393e40);
 ln(x-1,y+1,x+1,y-1,0x111519,1.4f);
}
void bevelButton(float x,float y,float w,float h,bool on,bool pointing,int id){
 float k=min(8.f,h*.22f);
 bool main=id==7||id==352;
 C metal=on?(main?0xff7938:mint):pointing?0x38413f:tile;
 slab(x,y,w,h,metal,255,k);
 if(h>36){
  poly({{x+k,y+1},{x+w-1,y+1},{x+w-1,y+h*.37f},{x+1,y+h*.67f},{x+1,y+k}},mix(metal,ink,on?.09f:.025f));
  if(on){slash(x+8,y+h-10,3,6,mix(metal,bg,.52f),4);}
 }
 slabEdge(x,y,w,h,on?mix(metal,ink,.30f):pointing?mint:0x3c4144,1,k);
 ln(x+k+1,y+1,x+w-2,y+1,mix(metal,ink,.18f),.75f);
 if(main){
  poly({{x+w-31,y+1},{x+w-1,y+1},{x+w-1,y+h-k},{x+w-k,y+h-1},{x+w-49,y+h-1}},0xfd5e1d);
  float a=x+w-21,b=y+h/2;ln(a-4,b-6,a+2,b,obsidian,2.6);ln(a-4,b+6,a+2,b,obsidian,2.6);
 }
}
void boardTrim(){
 auto c=magma;
 slab(300,100,630,630,0x111418,255,13);
 for(int i=0;i<2;i++){
  float x=298+i*634;box(x-2,121,5,583,0x281913);
  ln(x,132,x,700,c,2,178);
  for(int j=0;j<17;j++){
   float y=144+j*34;box(x-2,y,5,8,0x0c0f10);
  }
 }
 for(int i=0;i<2;i++){
  float base=101+i*628;
  ln(333,base,896,base,0x18191a,6);ln(337,base,892,base,c,1.8f,180);
 }
 for(float a:{1.f,-1.f})for(float b:{1.f,-1.f}){
  auto t=g->Save();g->TranslateTransform(615-305*a,415-305*b);g->ScaleTransform(a,b);
  poly({{-12,35},{-12,0},{1,-13},{69,-13},{58,-5},{-4,-5},{-4,54}},0x2e3233,0x080a0b,1.7);
  poly({{-12,-1},{1,-13},{68,-13},{57,-10},{2,-10}},0x797469);
  ln(-9,2,-9,27,c,2.1);ln(3,-8,24,-8,c,1.9);
  bolt(-5,-5);slash(31,-10,4,4,0x878071,5);g->Restore(t);
 }
}
void tileField(){
 int id=(game==SHOGI?2:0)+contrast;
 if(!stone[id]){
  stone[id]=raster(610,610,[=](int a,int b){
   float x=a*n/610.f,y=b*n/610.f,i=x-int(x),j=y-int(y);bool dark=(int(x)+int(y))%2;
   float grain=(hsh(a*583u+b*79u)-.5f)*4;
   C base=contrast?(dark?0x48545e:0xfff6d6):(dark?0x545659:0xe7d6b4);
   if(game==SHOGI)base=contrast?0xe2c08c:0xb18c60;
   float l=grain+6-8*j-3*i;
   if(game==SHOGI)l+=7*(stoneNoise(a*.32f,b*.027f)-.5f);
   else l+=3*(i+j<.85f)+4*field(i*3,j*4);
   if(i<.013f||j<.013f)l+=dark?12:6;
   if(i>.987f||j>.987f)l-=dark?14:11;
   return rgbf((base>>16)+l,((base>>8)&255)+l,(base&255)+l);
  });
 }
 fitted(stone[id].get(),310,110,610,610);
}
void portraitPanel(){
 rail(19,78,258,259,0x91bd92);
 box(25,84,246,247,0xfaf8f2);
 // The untouched portrait sits against light porcelain. Blades stay outside the hair.
 for(float f:{-1.f,1.f}){
  auto z=g->Save();g->TranslateTransform(148,207);g->ScaleTransform(f,1);
  C c=f<0?0x4ea5f3:0xf4513a;
  poly({{123,-123},{123,124},{61,124},{87,82},{90,39},{112,3},{97,-28},{109,-67},{70,-123}},0x171c1e);
  poly({{123,-116},{122,34},{108,55},{119,-7},{107,-31}},0x373f42);
  poly({{123,44},{123,122},{70,122},{97,108}},0x2b3033);
  ln(121,-114,121,-23,c,3);ln(94,70,87,99,c,1.5f);
  for(int j=0;j<4;j++)ln(114-j*2,7+j*6,120,7+j*6,c,2);
  bolt(114,113);bolt(115,-112);g->Restore(z);
 }
 if(!cardArt){
  cardArt=make_unique<G::Bitmap>(324,464,PixelFormat32bppPARGB);
  G::Graphics cache(cardArt.get());cache.Clear(color(0xfaf8f2,0));cache.SetInterpolationMode(G::InterpolationModeHighQualityBicubic);
  cache.DrawImage(portrait.get(),G::RectF(0,0,324,464),0,0,535,764,G::UnitPixel);
 }
 fitted(cardArt.get(),67,91,162,232);
 poly({{25,318},{58,318},{71,326},{222,326},{238,318},{271,318},{271,331},{25,331}},0x13181a);
 slash(44,320,3,6,eyeBlue,5);slash(239,320,3,6,eyeRed,5);
}
void tabGlyph(int i,float x,float y,C c){
 auto state=g->Save();g->TranslateTransform(x,y);
 if(i==0){
  poly({{-10,-5},{-4,-1},{0,-10},{4,-1},{10,-5},{6,5},{-6,5}},c);
  ln(-6,8,6,8,c,2);
 }else if(i==1){
  dot(0,2,9,obsidian,c,1.5);dot(0,-2,9,c,obsidian,1.5);dot(0,-2,5,obsidian);gem(0,-2,3,c);
 }else{
  poly({{-9,9},{-7,-6},{0,-10},{7,-6},{9,9}},c);gem(0,0,6,obsidian);
 }
 g->Restore(state);
}
void fixedTop(){
 box(0,0,1260,62,obsidian);
 fade(0,0,1260,60,0x191d20,0x090b0d);
 ln(0,61,1260,61,0x373b3c,2);
 sigil(37,30,25);wordmark(78,9);txt(L"G R A C E V E L",78,40,140,19,10,gray,0,true);
 slash(254,19,5,23,0x393a38,6);
}
void identity(){
 for(int i=0;i<3;i++){
  float x=310+204*i;bool on=i==game;
  hits.push_back({x,0,200,62,i});
  if(on){
   fade(x,0,200,60,0x111915,0x213b2d);
   ln(x+2,60,x+198,60,mint,2);poly({{x+92,60},{x+108,60},{x+100,54}},mint);
  }
  C c=on?mint:hover==i?ink:gray;tabGlyph(i,x+31,30,c);
  txt(tr(i+1),x+48,0,145,60,19,c,0,true);ln(x+201,18,x+201,43,lineC);
 }
 button(15,tr(0),954,12,135,38);button(18,tr(18),1097,12,139,38);
}
void bassMeter(bool live);
void consoleLeft(){
 rail(20,347,256,180,eyeBlue);
 txt(L"K R A L L E",34,350,169,29,14,ink,0,true);
 if(!effects())bassMeter(false); // with effects on, the live layer draws the meter every frame
 if(frequency!=4&&voice>=0)txt(speech[lang][voice],34,375,225,145,dialogPx,ink,0,false,true);
 for(int i=0;i<3;i++)button(4+i,tr(4+i),20,541+47*i,256,40,mode==i,17);
 W status=failed?tr(30):st.end==3?tr(13):st.end?mode==0&&st.end-1!=seatAI?ux(0)+(st.end==1?L"  ·  1–0":L"  ·  0–1"):player(st.end-1)+L" "+tr(14):bot()?tr(10):mode==0?tr(9):player(st.stm);
 if(view>=0)status=tr(32);
 C clockTone(int);int clockState(int);
 C tone=view>=0?gold:st.end||st.check?accent():clockState(st.stm)?clockTone(st.stm):mint;
 rail(20,690,256,92,tone);slab(22,692,252,88,mix(0x111418,tone,.09f),255,11);
 for(int i=0;i<5;i++){
  float p=5+4*i;
  ln(33+i*4,736-p,33+i*4,736+p,tone,1,90+i*30);
  ln(263-i*4,736-p,263-i*4,736+p,tone,1,90+i*30);
 }
 txt(st.end&&view<0?resultText():status,53,696,190,43,20,tone,1,true);
 txt(view>=0?(view?wide(tree[view].m.label):tr(38)):st.end?status:st.check?tr(15):mode==2?activityName():activeTime?matchTime:tr(21),52,739,192,29,16,ink,1);
}
