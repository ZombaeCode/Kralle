#pragma once
// Index only exposed molten seams at the current resolution. Board, cards and text
// have no entries. Modulate additive light along the seams in the presentation buffer.
struct EmberField{
 struct Site {unsigned index; unsigned short phase,weight;};
 vector<Site> sites;
 bool mapped=false;
 void mapSeams(const C* rgb,int width,int height,float ox,float oy,float scale){
  sites.clear();mapped=true;
  int x0=max(0,int(ox)),x1=min(width,int(ox+1260*scale));
  for(int j=max(0,int(oy+64*scale));j<min(height,int(oy+810*scale));j++){
   float y=(j-oy)/scale;
   for(int i=x0;i<x1;i++){
    unsigned p=j*width+i; C c=rgb[p]; int r=(c>>16)&255;
    if(r<72||r<((c&255)+50))continue;
    float x=(i-ox)/scale;
    if(x>278&&x<951&&y<796)continue;
    if(x>=952&&x<=1238&&y>=78&&y<=784)continue;
    if(x>=17&&x<=278&&((y>=76&&y<=338)||(y>=345&&y<=528)||(y>=539&&y<=582)||
       (y>=586&&y<=629)||(y>=633&&y<=676)||(y>=688&&y<=784)))continue;
    if(sites.size()>350000){sites.clear();return;}
    auto phase=unsigned(y*.86f+abs(x-615.f)*.51f+14*field(x*.018f,y*.018f));
    sites.push_back({p,(unsigned short)(phase&255),(unsigned short)clamp((r-60)/12,0,15)});
   }
  }
 }
 void flow(C* pixels){
  if(sites.empty())return;
  auto t=now();float phase=(t%8000)*tau/8000,heat=heatLevel();
  float z=surgeType?sat((t-surgeAt)/(surgeType==4?2250.f:1260.f)):1;
  float surge=ease(z*6)*(1-z)*(surgeType==4?1.f:.73f);
  unsigned char rise[256][16];
  for(int j=0;j<256;j++){
   float a=tau*j/256;
   float level=.5f+.5f*sinf(phase+a);
   float bias=level*level*(.58f+.40f*heat)+surge*(1.6f+.9f*cosf(a-7*z));
   for(int k=0;k<16;k++)rise[j][k]=(unsigned char)(k*bias*2.3f);
  }
  for(auto s:sites){
   C &c=pixels[s.index];unsigned v=rise[s.phase][s.weight];
   c=0xff000000|(min(255u,((c>>16)&255)+v)<<16)|(min(255u,((c>>8)&255)+v)<<8)|min(255u,(c&255)+v/2);
  }
 }
} seams;
struct Lens{float x=0,y=0,size=0;int kind=0;} lens;
void mountLens(float x,float y,float size,int kind){
 lens={x,y,size,kind};reactor(x,y,size,kind);
}
long long hoverAt=0;
long long frameCounter=0;
// A deforming current travels between three rotating magnets. Opacity changes over seconds.
void filament(float time,int i,float amp,C hue){
 G::PointF wire[39];
 float head=time*.47f+tau*i/3.f;
 for(int j=0;j<39;j++){
  float t=j/38.f,a=head+.94f*t;
  float v=sinf(t*3.14159265f);
  float wiggle=sinf(7*a+time*1.3f)+.5f*sinf(27*a-time*2)+.35f*sinf(62*a+time*1.8f);
  float r=76+v*(3.f+amp*(12+5*wiggle));
  wire[j]={r*cosf(a),r*sinf(a)};
 }
 G::Pen soft(color(hue,42),3.8f);g->DrawLines(&soft,wire,39);
 G::Pen core(color(hue,170),.85f);g->DrawLines(&core,wire,39);
}

void corona(){
 lastFx=now();frameCounter++;if(!effects()||menu)return;
 const float time=float(chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now().time_since_epoch()).count()%600000000LL)/1000000.f;
 float heat=heatLevel(),z=surgeType?sat((lastFx-surgeAt)/(surgeType==4?2400.f:1150.f)):1.f;
 float force=surgeType==4?1:surgeType==3?.82f:surgeType==2?.7f:.38f;
 float shock=ease(z*9)*(1-z)*(1-z)*force;
 float pulse=.5f+.5f*sinf(time*1.7f);
 C fire=surgeType==2&&z<1?mint:accent();
 // Coolant rails carry pressure from both ends toward the corners.
 for(int k:{-1,1}){
  float x=615+k*317;
  for(int i=0;i<3;i++){
   float pos=fmodf(time*.19f+i/3.f,1.f);
   if(k==1)pos=1-pos;
   float y=142+pos*545,a=min(1.f,min(pos,1-pos)*11);
   ln(x,y-17,x,y+17,fire,5,int(70*a));
   ln(x,y-11,x,y+11,ember,2,int(223*a));
   ln(x,y-4,x,y+4,ink,1.2,int(255*a));
  }
  if(heat>.4f||shock>0){
   float h=290*sat(heat*.3f+shock*2+.08f*pulse);
   ln(x,415-h,x,415+h,fire,5,int(120*heat+108*shock));
  }
  for(int b:{-1,1}){
   float y=415+b*314;
   float u=615+k*(270*fmodf(time*.32f,1.f));
   ln(u-23,y,u+23,y,fire,3,int(85+65*pulse));
   ln(u-9,y,u+9,y,ink,1.4,190);
   if(shock>.01f)ln(615,y,615+k*min(270.f,1000.f*z),y,fire,4,int(240*shock));
  }
 }
 if(lens.size>0){
  auto state=g->Save();g->TranslateTransform(lens.x,lens.y);g->ScaleTransform(lens.size/270,lens.size/270);
  C edge=lens.kind==1?mint:lens.kind==3?0x81ccff:lens.kind==2?red:magma;
  float angle=fmodf(time*23+z*120,360);
  for(int i=0;i<3;i++){
   float theta=angle+120*i;
   if(lens.size>145)filament(time,i,.33f+.37f*heat+.34f*shock+.19f*sinf(time*1.8f+i),i==1?ink:edge);
   arc(0,0,97,theta,27,edge,1.7,190);
   arc(0,0,97,theta+28,4,ink,2.1,225);
   arc(0,0,65,-theta*2,15,edge,1.2,165);
   float a=theta*tau/360;dot(97*cosf(a),97*sinf(a),2,ink);
  }
  arc(0,0,76,0,360,edge,2+pulse*3+shock*7,int(25+47*pulse+60*shock));
  float breathe=1.3f+1.1f*pulse+2*shock;
  // The glint follows the last move, then drifts toward the middle.
  float pull=cur&&tree[cur].m.b>=0?((tree[cur].m.b%n)/float(n-1)-.5f)*11:0;
  float gaze=pull*(.35f+shock*.65f)+sinf(time*1.3f)*2;
  float blink=powf(max(0.f,cosf(time*1.25f)),160.f);
  dot(gaze-4,-18+4*sinf(time),3.5f*(1-.8f*blink),ink,0,1,195);
  dot(gaze+1,-12,1.4f,0x80e4ff);
  g->TranslateTransform(gaze,0);g->ScaleTransform(1.f-.48f*blink+.19f*shock,1.f-.14f*blink);
  for(float i:{-1.f,1.f}){
   auto z=g->Save();g->ScaleTransform(i,1);
   G::Pen p(color(i<0?0x81d3ff:0xff7b33,175),1.3f);
   g->DrawBezier(&p,0.f,-44.f,17.f+breathe,-10.f,17.f+breathe,10.f,0.f,44.f);
   g->Restore(z);
  }
  g->ScaleTransform(1/(1.f-.48f*blink+.19f*shock),1/(1.f-.14f*blink));g->TranslateTransform(-gaze,0);
  if(lens.size>120)for(int i=0;i<(animMs==180?38:18);i++){
   float pos=fmodf(time*(.13f+.21f*hsh(112+i))+hsh(i*14+61),1.f);
   float a=10*i+pos*.37f+z*.5f,rad=76+pos*48;
   ln(cosf(a)*rad,sinf(a)*rad,cosf(a)*(rad+3),sinf(a)*(rad+3),i%3?edge:ink,1.3f,int(212*(1-pos)));
  }
  g->Restore(state);
 }
 // These thin seams stay outside the portrait and the playable squares.
 float power=(.45f+pulse*.32f+.22f*heat);
 for(int i:{-1,1}){
  float x=148+121*i;
  ln(x,95,x,184,i<0?0x72caff:0xff714d,2,200*power);
  float y=111+54*(.5f+.5f*sinf(time*1.8f+i));
  ln(x,y-7,x,y+7,ink,1.2f,203);
 }
 if(hover>=0)for(auto&b:hits)if(b.id==hover){
  float phase=ease((lastFx-hoverAt)/160.f);
  float a=b.x+9,y=b.y+b.h-2;
  ln(a,y,a+(b.w-17)*phase,y,hover==7?ink:mint,1.8,210);
  break;
 }
 for(int i=0;i<106;i++){
  float rate=.08f+.17f*hsh(i*2+33);
  float t=fmodf(time*rate+hsh(i*17),1.f),u=hsh(i*11+13);
  float x,y;
  if(i%4==0){x=309+u*612;y=809-t*17;}
  else{x=(i%4==1?10:i%4==2?280:1249)+8*cosf(time*1.4f+i)+u*7;y=810-t*745;}
  float size=1+2*hsh(i*33+9);
  ln(x,y,x+1,y+size*(1+heat+shock),i%4?fire:ember,.8f+size*.18f,int(205*(1-t)*(.8f+.2f*pulse)));
 }
 if(shock>.025f){
  for(float u:{1.f,-1.f})for(float v:{1.f,-1.f}){
   float x=615+u*317,y=415+v*314;
   float r=min(1.f,z*2.4f);
   for(int j=0;j<6;j++){
    float a=13*j;
    float w=10*(1-r)+1;
    ln(x-u*(a+225*r),y,x-u*(a+247*r+6),y,j==0?ink:fire,w,200*shock*(1-j*.12f));
    ln(x,y-v*(a+225*r),x,y-v*(a+247*r+6),j==0?ink:fire,w,200*shock*(1-j*.12f));
   }
  }
  for(int i=0;i<42;i++){
   float x=(i%2?298:932)+(i%2?-1:1)*ease(z*3)*hsh(i+14)*25;
   float y=120+590*hsh(11*i)-z*120;
   ln(x,y,x+2,y+7,fire,1.4,int(220*shock));
  }
 }
}
