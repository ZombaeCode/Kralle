#pragma once
int duelLevel();
// All curves are sampled at presentation time. Moving to a new position cuts the tail of a previous event.
void vignette(const Fx&f,float t,float d){
 auto state=g->Save();g->TranslateTransform(f.x,f.y);g->ScaleTransform(d/72,d/72);
 bool cinema=animMs==180;
 float fade=clamp((1-t)*3.f,0.f,1.f),save=alphaScale;alphaScale=fade;
 auto lightning=[&](float angle,float len,C c,int seed){
  auto z=g->Save();g->RotateTransform(angle);
  float x=14,y=0;
  for(int i=1;i<=6;i++){float u=14+len*i/6,v=(hsh(i*23+seed+int(t*12))-.5f)*18;
   ln(x,y,u,v,c,5,85);ln(x,y,u,v,ink,1.4f,230);
   if(i==3)ln(u,v,u+7,v+10,c,1.5f);x=u;y=v;}
  g->Restore(z);
 };
 if(f.kind==FX_VIAL){
  if(t<.21f){
   float q=t/.21f;auto z=g->Save();g->TranslateTransform(-46*(1-q),22-76*(1-q*q));g->RotateTransform(q*155);
   poly({{-5,-18},{5,-18},{4,-7},{12,5},{7,12},{-7,12},{-12,5},{-4,-7}},0x15552d,ink,2);
   poly({{-8,0},{8,0},{10,6},{5,10},{-5,10},{-10,6}},venom);ln(-6,-15,6,-15,gold,3);dot(-4,3,2,ink);g->Restore(z);
  }else{
   float q=(t-.21f)/.79f,A=easeOut(q*4)*sqrtf(1-q);
   auto z=g->Save();g->TranslateTransform(0,26);g->ScaleTransform(.01f+A,.01f+.32f*A);
   for(int i=0;i<6;i++){float a=i*tau/6,r=19+7*sinf(4*a+q*6);
    dot(cosf(a)*r,sinf(a)*r,17,0x18432a,0x84eb56,1.4f,200);}
   dot(0,0,28,0x338736,0,1,225);arc(0,0,25,12,109,0xc5ff93,3,220);g->Restore(z);
   for(int i=0;i<(cinema?11:6);i++){
    float u=hsh(93+i*17)-.5f,b=fmodf(q*2.5f+hsh(i*23),1.f);
    float x=u*64*A,y=25-b*(14+23*hsh(i*32));
    if(q<.43f){float z=q/.43f;ln(0,23,u*95*z,23-100*z*(1-z),venom,2,150);}
    dot(x,y,1+3.4f*sinf(b*3.14f),0x328450,0xadff72,1.3f,200);dot(x-1,y-1,1,ink);
   }
  }
 }else if(f.kind==FX_WINGS){
  int V=f.variant;for(int i=0;i<(cinema?9:5)+V%3;i++){ // each swarm differs: depth, speed, size, path and wingbeat per bat
   float depth=V?hsh(i*7+V*11):.5f+.5f*hsh(i+35),spd=.8f+.6f*depth; // near bats are bigger, faster and lighter-edged
   float q=clamp((t-i*.022f)*1.25f*spd,0.f,1.f);if(q<=0||q>=1)continue;
   float dir=(V?hsh(i*3+V)>.5f:i%2)?-1.f:1.f,curve=V?(hsh(i*5+V)-.5f)*70:0.f;
   float x=dir*(17+95*hsh(17+i+V))*q+curve*q*(1-q),y=12-(40+85*hsh(i*13+V))*q+11*sinf(q*(6+3*depth)+i);
   float flap=(6+5*depth)*sinf(q*(17+9*depth)+i*1.4f),r=(.35f+.85f*depth)*sinf(q*3.14159f);
   auto z=g->Save();g->TranslateTransform(x,y);g->RotateTransform(dir*(20*q-8));g->ScaleTransform(r,r);
   for(float s:{-1.f,1.f})poly({{0,0},{s*6,-5},{s*16,-6-flap},{s*12,-1},{s*10,5},{s*6,3},{s*4,7},{0,4}},depth>.45f?0x131321:0x0b0b12,depth>.45f?0x7379ae:0x3b3f60,1);
   poly({{-3,-6},{0,-3},{3,-6},{2,5},{0,9},{-2,5}},obsidian);dot(0,-1,1.25f,mint);g->Restore(z);
  }
 }else if(f.kind==FX_RIFT){
  float r=49-19*easeOut(t);for(int j=0;j<3;j++){float a=120*j+t*68;
   arc(0,0,r,a,77,j?red:ink,2.3f,200);lightning(a+20,35*(1-t),eyeBlue,j*37);}
 }else if(f.kind==FX_CROWN){
  // A crown of basalt opens at the foot of the square, followed by a fan of incandescent splits.
  for(int s:{-1,1})for(int i=0;i<3;i++){float p=s*(24+i*19)*easeOut(t*3),h=(28+25*hsh(i*57))*sinf(t*3.14159f);
   poly({{p-14,30},{p+7*s,24-h},{p+14,30}},0x251e27,0x923322,1.6f);
   ln(p,29,p+6*s,30-h*.68f,magma,2.3f);}
  for(int i=0;i<(cinema?16:8);i++){float u=(hsh(201+i*59)-.5f)*196,v=70+95*hsh(62+i*37);
   auto y=[&](float a){return 25-4*a*(1-a)*v;};
   float p=max(0.f,t-.06f);ln(t*u,y(t),p*u,y(p),magma,4,165);ln(t*u,y(t),p*u,y(p),gold,1.5f);dot(t*u,y(t),2,ink);}
 }else if(f.kind==FX_DUEL){
  float bite=easeOut(t*4),recoil=max(0.f,t-.58f)*160;
  for(int s:{-1,1}){float x=s*(184-102*bite+recoil),y=s*24;
   chainsaw(x,y,s>0?197.f:17.f,88,t*10,s>0?eyeBlue:eyeRed);}
  if(t>.2f&&t<.7f)for(int i=0;i<(f.u>1?6:3);i++)lightning(i*60+20,35+45*hsh(i*31),i%2?gold:mint,i+62);
  if(f.u>1)for(int j=0;j<3;j++)arc(0,0,26+105*easeOut(t),j*120+100*t,78,gold,2.5f,180);
 }else if(f.kind==FX_SHIV){ // pawn, shogi pawn, checkers man: a quick thrust from where it came, sparks thrown back
  float L=max(1.f,hypotf(f.ax,f.ay)),dx=-f.ax/L,dy=-f.ay/L,nx=-dy,ny=dx;
  float e=easeOut(min(1.f,t*2.6f)),back=max(0.f,t-.45f)*1.8f;
  float sx=-dx*46,sy=-dy*46,tx=sx+dx*62*e-dx*20*back,ty=sy+dy*62*e-dy*20*back;
  poly({{sx+nx*4,sy+ny*4},{tx,ty},{sx-nx*4,sy-ny*4}},f.tone,obsidian,1.2f);ln(sx,sy,tx,ty,ink,1.2f,200);
  for(int i=0;i<(cinema?9:6);i++){float a=atan2f(dy,dx)+3.14159f+(hsh(i*41+f.variant)-.5f)*1.9f,r=(10+40*hsh(i*7))*easeOut(t);dot(cosf(a)*r,sinf(a)*r,1.6f+1.2f*(1-t),i%2?gold:f.tone);}
 }else if(f.kind==FX_SEAL){ // bishop, gold general and its promoted kin: a turning seal opens, its rays follow the diagonals
  float e=easeOut(min(1.f,t*2)),rot=t*120*(f.variant%2?-1:1),r1=34,r2=24;
  arc(0,0,r1,rot,360*e,f.tone,2.4f,220);arc(0,0,r2,-rot,360*e,ink,1.4f,200);
  {auto z=g->Save();g->RotateTransform(rot*.5f);
   for(int k=0;k<2;k++)for(int i=0;i<3;i++){float a=(i*120+k*60)*.0174533f,b=((i+1)*120+k*60)*.0174533f;ln(cosf(a)*r2*e,sinf(a)*r2*e,cosf(b)*r2*e,sinf(b)*r2*e,f.tone,1.8f,210);}
   g->Restore(z);}
  if(t>.25f)for(int i=0;i<4;i++){float a=(45+90*i)*.0174533f,q=easeOut((t-.25f)*1.6f);ln(cosf(a)*r1,sinf(a)*r1,cosf(a)*(r1+40*q),sinf(a)*(r1+40*q),f.tone,2.2f*(1-q)+.4f,200);}
 }else if(f.kind==FX_RAM){ // rook: a straight charge down its line, a square shock and stone shards
  float e=easeOut(min(1.f,t*3)),s=min(1.f,t*1.6f),hx=f.ax*(1-e),hy=f.ay*(1-e),tx=f.ax*(1-s),ty=f.ay*(1-s);
  ln(tx,ty,hx,hy,obsidian,14,160);ln(tx,ty,hx,hy,f.tone,8,200);ln(tx,ty,hx,hy,ink,2,220);
  if(t>.25f){float q=easeOut((t-.25f)*1.4f),r=30+26*q,w=3*(1-q)+.5f;int al=int(220*(1-q));
   ln(-r,-r,r,-r,f.tone,w,al);ln(r,-r,r,r,f.tone,w,al);ln(r,r,-r,r,f.tone,w,al);ln(-r,r,-r,-r,f.tone,w,al);
   for(int i=0;i<(cinema?10:7);i++){float a=hsh(i*13+f.variant)*tau,rr=(18+50*hsh(i*29))*q,c=cosf(a),sn=sinf(a);
    poly({{c*rr,sn*rr},{c*rr+5,sn*rr-3},{c*rr+1,sn*rr+5}},0x4a4038,f.tone,1);}}
  if(t>.28f){ // volcanic aftermath: molten cracks cool from amber to crimson to dark, debris falls, smoke thins as it rises
   float q=(t-.28f)/.72f;int cracks=cinema?7:5;
   for(int c=0;c<cracks;c++){float a=hsh(c*19+f.variant*3)*tau,px=0,py=0,heat=1-q;
    for(int s=1;s<=4;s++){float r=s*11*min(1.f,q*3+.3f),b=a+(hsh(c*7+s)-.5f)*.7f,qx=cosf(b)*r,qy=sinf(b)*r;
     C hot=heat>.6f?0xffd27a:heat>.3f?magma:0x8a1a12;ln(px,py,qx,qy,0x120806,4.5f-s*.6f,200);ln(px,py,qx,qy,hot,2.2f-s*.3f,int(230*heat+25));px=qx;py=qy;}}
   for(int k=0;k<(cinema?9:6);k++){float a=hsh(k*29+f.variant)*tau,v=40+40*hsh(k*3),tt=q*.9f,bx=cosf(a)*v*tt,by=sinf(a)*v*tt*.6f-30*tt+70*tt*tt; // thrown up, pulled down
    auto z=g->Save();g->TranslateTransform(bx,by);g->RotateTransform(q*300*(k%2?1:-1));poly({{-3,-2},{3,-3},{2,3},{-2,2}},0x2a2220,q<.5f?ember:0x5a4a40,1);g->Restore(z);}
   for(int k=0;k<4;k++){float s=clamp(q*1.3f-k*.12f,0.f,1.f);if(s<=0)continue;dot((hsh(k*41)-.5f)*30,-8-34*s,7+14*s,0x3a3534,0,1,int(110*(1-s)));} // smoke: slower, softer, thinning
  }
 }else if(f.kind==FX_FRACTURE){ // bishop: a narrow spatial fracture along the attacking diagonal: it widens, holds, then collapses inward
  float L=max(1.f,hypotf(f.ax,f.ay)),dx=-f.ax/L,dy=-f.ay/L,nx=-dy,ny=dx;
  float open=t<.3f?easeOut(t/.3f):t<.62f?1.f:1-easeOut((t-.62f)/.38f),len=62*easeOut(min(1.f,t*3.2f));
  const int N=10;vector<G::PointF> up,dn,shape;
  for(int i=0;i<=N;i++){float u=-len+2*len*i/N,j=(hsh(i*31+f.variant*7)-.5f)*9,w=open*(5+6*hsh(i*7+f.variant))*sinf(3.14159f*i/N);
   float cx=dx*u+nx*j,cy=dy*u+ny*j;up.push_back({cx+nx*w,cy+ny*w});dn.push_back({cx-nx*w,cy-ny*w});}
  shape=up;for(int i=N;i>=0;i--)shape.push_back(dn[i]);
  polyV(shape,0x07040c,0,0); // the dark inner gap
  for(int i=0;i<N;i++){ln(up[i].X,up[i].Y,up[i+1].X,up[i+1].Y,f.tone,2.6f,220);ln(dn[i].X+1,dn[i].Y+1,dn[i+1].X+1,dn[i+1].Y+1,0x8a1a2e,2,200);} // displaced violet and crimson edges
  for(int i=0;i<N;i+=3)ln(up[i].X,up[i].Y,up[i].X+nx*4,up[i].Y+ny*4,0xf2ead8,1,int(200*open)); // a few ivory glints, not a full outline
  for(int k=0;k<(cinema?8:5);k++){float u=(hsh(k*13+f.variant)-.5f)*len*1.6f,side=k%2?1.f:-1.f,lift=open*(10+14*hsh(k*5)),rot_=t*90*(k%2?1:-1); // shards hang in the air while it is open
   float sx=dx*u+nx*side*lift,sy=dy*u+ny*side*lift;auto z=g->Save();g->TranslateTransform(sx,sy);g->RotateTransform(rot_);
   poly({{-4,-2},{3,-4},{5,2},{-1,4}},0x1a1226,f.tone,1);g->Restore(z);}
  if(t>.62f){float q=(t-.62f)/.38f;arc(0,0,8+20*(1-q),0,360,f.tone,2*(1-q)+.3f,int(160*(1-q)));} // the snap shut
 }else if(f.kind==FX_SHADOW){ // queen: shadow tendrils close in from every side, then a dark burst with two red glints
  int N=cinema?9:7;float R=80*(1-easeOut(min(1.f,t*1.8f)))+12;
  for(int i=0;i<N;i++){float a=i*tau/N+hsh(i*5)*.6f,px=cosf(a)*110,py=sinf(a)*110;
   for(int k=1;k<=5;k++){float r=110-(110-R)*k/5,w=sinf(k*1.7f+t*9+i)*8,qx=cosf(a)*r-sinf(a)*w,qy=sinf(a)*r+cosf(a)*w;
    ln(px,py,qx,qy,0x1a0f24,6,170);ln(px,py,qx,qy,f.tone,2,190);px=qx;py=qy;}}
  if(t>.5f){float q=(t-.5f)*2;dot(0,0,10+30*q,0x12091c,0,1,int(200*(1-q)));arc(0,0,14+36*q,0,360,f.tone,2.5f*(1-q)+.3f,200);dot(-6,-2,2,eyeRed);dot(6,-2,2,eyeRed);}
  if(t>.18f&&t<.82f)for(int j=0;j<2+f.variant%2;j++)lightning(j*137.f+f.variant*40+t*60,26+22*(1-t),eyeBlue,j*11+f.variant); // cobalt arcs inside the crimson
 }else if(f.kind==FX_ROYAL){ // king: two royal shock rings, gold shards and a brief crown
  for(int j=0;j<2;j++){float q=easeOut(clamp(t*1.6f-j*.25f,0.f,1.f));arc(0,0,20+60*q,0,360,j?ink:gold,4*(1-q)+.5f,int(220*(1-q)));}
  for(int i=0;i<8;i++){float a=i*tau/8+.3f,r=16+54*easeOut(t);poly({{cosf(a)*r,sinf(a)*r},{cosf(a+.12f)*(r-10),sinf(a+.12f)*(r-10)},{cosf(a-.12f)*(r-10),sinf(a-.12f)*(r-10)}},gold,obsidian,1);}
  if(t<.6f)poly({{-14,8},{-14,-6},{-7,2},{0,-10},{7,2},{14,-6},{14,8}},gold,obsidian,1.5f);
 }else if(f.kind==FX_SPEAR){ // lance: a spearhead flies straight in with its after-images and splits on impact
  float L=max(1.f,hypotf(f.ax,f.ay)),dx=-f.ax/L,dy=-f.ay/L,nx=-dy,ny=dx,e=easeOut(min(1.f,t*3)),hx=f.ax*(1-e),hy=f.ay*(1-e);
  for(int k=0;k<4;k++){float b=k*14;ln(hx-dx*(b+30),hy-dy*(b+30),hx-dx*b,hy-dy*b,f.tone,3-k*.6f,200-k*40);}
  poly({{hx+dx*12,hy+dy*12},{hx+nx*6,hy+ny*6},{hx-nx*6,hy-ny*6}},ink,f.tone,1.2f);
  if(t>.3f){float q=(t-.3f)/.7f;for(int s:{-1,1})ln(0,0,nx*s*40*q+dx*10,ny*s*40*q+dy*10,f.tone,2*(1-q)+.3f,180);}
 }else if(f.kind==FX_SLASH){ // silver general: metallic slashes, one after another
  int cuts=f.variant%2?3:2;
  for(int c=0;c<cuts;c++){float t0=c*.18f,q=clamp((t-t0)*3.f,0.f,1.f);if(q<=0)continue;float ang=(-35+c*70+(f.variant%3)*10)*.0174533f,ex=cosf(ang)*44,ey=sinf(ang)*44,e=easeOut(q);
   float x0=-ex,y0=-ey,x1=-ex+2*ex*e,y1=-ey+2*ey*e;ln(x0,y0,x1,y1,obsidian,7,150);ln(x0,y0,x1,y1,0x9aa6b2,4,220);ln(x0,y0,x1,y1,ink,1.4f,240);
   if(q>=1&&t<.8f)for(int i=0;i<4;i++){float a=ang+1.57f*(i%2?1:-1)+(hsh(i+c*9)-.5f),r=10+30*(t-t0);dot(cosf(a)*r,sinf(a)*r,1.5f,i%2?gold:ink);}}
 }else if(f.kind==FX_FLAME){ // dragon king: turning petals of dragon fire and rising embers
  int N=cinema?12:8;float q=easeOut(min(1.f,t*1.8f)),r=14+40*q;
  for(int i=0;i<N;i++){float a=i*tau/N+t*2.4f,w=10+6*sinf(t*10+i);
   poly({{cosf(a)*r,sinf(a)*r},{cosf(a+.25f)*(r+w*1.6f),sinf(a+.25f)*(r+w*1.6f)},{cosf(a+.5f)*r,sinf(a+.5f)*r},{cosf(a+.25f)*(r-w*.6f),sinf(a+.25f)*(r-w*.6f)}},i%2?0xff7a2a:0xe8463a,obsidian,1);}
  for(int i=0;i<8;i++){float b=fmodf(t*1.6f+hsh(i*17),1.f);dot((hsh(i*3)-.5f)*60,20-b*70,1.4f+1.6f*(1-b),i%2?gold:0xff7a2a);}
  dot(0,0,10*(1-t)+2,0xffd84a,0,1,200);
 }else if(f.kind==FX_SPIRIT){ // dragon horse: a spirit ring with four bolts along the diagonals
  arc(0,0,30,t*200,300*easeOut(min(1.f,t*2)),f.tone,2.5f,220);
  for(int j=0;j<4;j++)lightning(j*90+45+t*40,40*(1-t*.5f),f.tone,j*19+f.variant);
 }else if(f.kind==FX_CHAIN){ // checkers multi-capture: lightning runs the jump path, a burst over every jumped square
  float pxs[9],pys[9];int m=0;pxs[m]=f.ax;pys[m++]=f.ay;for(int i=0;i<f.np&&m<9;i++){pxs[m]=f.px[i];pys[m++]=f.py[i];}
  int segs=m-1;float reveal=min(1.f,t*2.2f)*segs;
  for(int s=0;s<segs;s++){if(reveal<=s)break;float part=min(1.f,reveal-s),a0=pxs[s],b0=pys[s],a1=pxs[s+1],b1=pys[s+1],px=a0,py=b0;
   for(int k=1;k<=6;k++){float q=part*k/6,jx=a0+(a1-a0)*q,jy=b0+(b1-b0)*q;if(k<6){jx+=(hsh(k*13+s*7+int(t*14))-.5f)*14;jy+=(hsh(k*17+s*5+int(t*14))-.5f)*14;}
    ln(px,py,jx,jy,f.tone,4,90);ln(px,py,jx,jy,ink,1.4f,230);px=jx;py=jy;}
   if(part>=1){float mx=(a0+a1)/2,my=(b0+b1)/2;arc(mx,my,8+12*t,0,360,f.tone,2*(1-t)+.3f,200);}}
 }else if(f.kind==FX_RIPPLE){ // a shogi drop: ink rings spread from where the piece lands
  for(int j=0;j<3;j++){float q=clamp(t*1.4f-j*.18f,0.f,1.f);if(q<=0)continue;arc(0,0,10+44*easeOut(q),0,360,j%2?gold:0x1a1a22,3*(1-q)+.4f,int(220*(1-q)));}
  dot(0,0,6*(1-t)+1,0x101018,gold,1,200);
 }else if(f.kind==FX_FLIP){ // shogi promotion: the piece turns over to its red side
  float c=cosf(t*3.14159f),w=48*fabsf(c)+2;C face=c>0?0xe8d3a8:0xe8463a;
  poly({{0,-34},{w/2,-24},{w/2+4,30},{-w/2-4,30},{-w/2,-24}},face,obsidian,2);
  if(t>.5f){float q=(t-.5f)*2;for(int i=0;i<10;i++){float a=i*.628f;dot(cosf(a)*(30+30*q),sinf(a)*(30+30*q),2*(1-q)+.5f,i%2?red:gold);}}
 }
 alphaScale=save;g->Restore(state);
}
