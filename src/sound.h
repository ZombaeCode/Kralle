#pragma once
// A small single-slot audio queue. The UI never waits for PlaySound. Only one sound plays at a time (a new one replaces the
// last), so effects never add up: the loudest possible output is the loudest single sound, normalized below -3 dBFS.
// 0-12 are the interface sounds. 13-29 are the piece families, chosen by playEvent() from the same effect the board shows.
enum{SND_GLASS=13,SND_WINGS,SND_SWEEP,SND_THUD,SND_CLASH,SND_ROYAL,SND_INK,SND_SPEAR,SND_METAL,SND_GOLD,SND_FLAME,SND_SPIRIT,
 SND_CHAIN,SND_CLACK,SND_CROWN,SND_FLIP,SND_VICTORY,SND_COUNT};
struct Percussion{
 static constexpr int N=SND_COUNT;
 vector<short> pcm[N][11];mutex gate;condition_variable wake;thread task;
 float env[N][48]={};int ms[N]={};float peakDb[N]={};atomic<bool> ready{false}; // 10 ms peak envelope of each sound, for the bass meter
 int slot=-1;bool quit=false;
 static double synth(int k,double t,double noise,double soft,double&lp){
  auto tap=[&](double t,double pitch){ // a rounded tap: a 1.5 ms attack, filtered noise, few partials
   if(t<0)return 0.;double a=6.283185*t*pitch;
   return min(1.,t*650)*(soft*.42*exp(-380*t)+.42*sin(a)*exp(-60*t)+.22*sin(a*2.63)*exp(-120*t)+.08*sin(a*4.15)*exp(-190*t));};
  auto tone=[&](double t,double f,double decay){return t<0?0.:min(1.,t*300)*sin(6.283185*f*t)*exp(-decay*t);};
  auto bell=[&](double t,double f,double decay){return t<0?0.:min(1.,t*400)*(sin(6.283185*f*t)+.35*sin(6.283185*f*2.01*t)+.12*sin(6.283185*f*3.98*t))*exp(-decay*t);};
  static const double pitches[]={370,212,452,540,310,340,507,277,408,598};double f=k<10?pitches[k]:0.,s=0;
  if(k<10){s=tap(t,f);
   if(k==1||k==6)s+=.6*tap(t-.008,f*1.43);
   if(k==1)for(int j=0;j<3;j++){double u=t-.024*j-.018;if(u>0)s+=.12*sin(6.283185*u*(590+j*170+1800*u))*exp(-95*u);}
   if(k==3)s+=.38*tap(t-.127,1080*.8);
   if(k==5)s+=.8*tap(t-.077,f*.81);
   if(k>=2&&k<=4){s+=.65*tap(t-.066,f*(k==2?1.25:k==3?1.5:.82));if(k==4)s+=.9*tap(t-.157,f*.62);}}
  else if(k==10){ // chainsaw rev, softened: a filtered two-stroke sawtooth that climbs and falls, with little hiss
   double fr=88+105*min(1.,t*5)-30*max(0.,t-.3),ph=fmod(t*fr,1.),raw=.55*(2*ph-1)*(.6+.4*(sin(6.283185*t*fr*.5)>0))+.12*noise;
   lp+=.22*(raw-lp);s=lp*1.6*min(1.,t*30)*min(1.,(.42-t)*10);}
  else if(k==11)s=tap(t,392)+.9*tap(t-.12,523)+.9*tap(t-.24,659)+.7*tap(t-.36,784); // a rising sting for a win
  else if(k==12)s=tap(t,330)+.9*tap(t-.16,262)+.95*tap(t-.34,196); // a falling one for a loss
  else if(k==SND_GLASS){ // pawn alchemy: a small glass vessel breaks, a rounded liquid drop, three bubbles
   for(int j=0;j<4;j++)s+=.22*bell(t-.004*j,2100+j*530,70+j*12);
   s+=.5*tone(t-.05,180+260*exp(-30*max(0.,t-.05)),24);
   for(int j=0;j<3;j++){double u=t-.12-.05*j;if(u>0&&u<.04)s+=.18*sin(6.283185*u*(420+j*90+3000*u))*sin(3.14159*u/.04);}}
  else if(k==SND_WINGS){ // knight shadows: soft wing beats, filtered air, a low swell
   lp+=.06*(noise-lp);double beat=.5+.5*sin(6.283185*t*15-1.5);s=lp*2.4*beat*min(1.,t*20)*exp(-5*t)+.25*tone(t,95,8);}
  else if(k==SND_SWEEP){ // bishop seal and diagonal fracture: a tonal sweep with a short resonance
   double fr=300+500*min(1.,t*6);s=.45*sin(6.283185*fr*t)*min(1.,t*80)*exp(-9*t)+.3*bell(t-.09,880,18);}
  else if(k==SND_THUD){ // rook ram: a rounded low impact, restrained debris
   s=.9*tone(t,62+40*exp(-25*t),14)+.4*tone(t,124,30);lp+=.08*(noise-lp);s+=lp*1.3*(t>.03?exp(-18*(t-.03)):0)*(t>.03);}
  else if(k==SND_CLASH){ // queen: layered collision, a low body, a mid tone and a brief electric crackle
   s=.6*tone(t,74,12)+.35*bell(t-.01,523,16)+.25*bell(t-.03,784,20);double c=fmod(t*37,1.)<.18&&t<.18?1:0;lp+=.3*(noise-lp);s+=.18*lp*c;}
  else if(k==SND_ROYAL)s=.5*bell(t,262,6)+.35*bell(t-.06,392,7)+.25*tone(t,65,9); // king: a clear, restrained royal tone
  else if(k==SND_INK){ // shogi pawn and drops: a wooden click with a soft body, like a piece set on a board
   lp+=.35*(noise-lp);s=lp*1.2*exp(-260*t)*min(1.,t*900)+.5*tone(t,240,45)+.2*tone(t,480,70);}
  else if(k==SND_SPEAR){ // lance: a short rising air cut and a small tick
   lp+=.12*(noise-lp);s=lp*2*min(1.,t*25)*(t<.12?1:exp(-40*(t-.12)))*(.4+.6*t/.12)+.35*tap(t-.12,900);}
  else if(k==SND_METAL){ // silver general: soft inharmonic metal, kept below the bright range
   s=.3*tone(t,1160,22)+.22*tone(t,1610,30)+.18*tone(t,2210,40)+.25*tone(t-.07,1240,26);}
  else if(k==SND_GOLD)s=.4*bell(t,349,9)+.3*bell(t,440,9)+.25*bell(t,523,10); // gold general: a warm chord
  else if(k==SND_FLAME){ // dragon king: a low rumble and crackling embers
   lp+=.04*(noise-lp);s=lp*3*min(1.,t*12)*exp(-4*t)+.45*tone(t,55,5);if(fmod(t*23,1.)<.07)s+=.2*noise*exp(-3*t);}
  else if(k==SND_SPIRIT)s=.3*bell(t,660,8)+.25*bell(t-.05,990,9)+.2*sin(6.283185*t*(330+60*sin(t*30)))*exp(-7*t); // dragon horse: an airy shimmer
  else if(k==SND_CHAIN)for(int j=0;j<4;j++)s+=.55*tap(t-.07*j,300+70*j); // checkers multi-jump: connected taps that climb
  else if(k==SND_CLACK)s=.8*tap(t,260)+.45*tap(t-.012,410); // checkers capture: a rounded wooden clack
  else if(k==SND_CROWN)s=.45*bell(t,523,8)+.45*bell(t-.11,784,7); // crowning and chess promotion: two rising chimes
  else if(k==SND_FLIP){lp+=.35*(noise-lp);s=lp*1.1*exp(-200*t)+.4*tone(t,300,40)+.4*bell(t-.07,587,9);} // shogi promotion: the piece turns over
  else if(k==SND_VICTORY)s=.4*bell(t,392,5)+.35*bell(t-.1,523,5)+.3*bell(t-.2,659,4)+.2*tone(t,98,6); // a finished game when no saw is shown
  return s;
 }
 void prepare(){
  static const double length_s[N]={.083,.121,.184,.208,.366,.163,.087,.074,.043,.096,.42,.52,.6,
   .3,.36,.34,.34,.38,.48,.16,.2,.3,.42,.46,.42,.34,.16,.32,.3,.6};
  for(int k=0;k<N;k++){
   int length=int(44100*length_s[k]);vector<double> raw(length);mt19937 rng(410+k);double noise=0,lp=0;
   for(int i=0;i<length;i++){double t=i/44100.;noise=.60*noise+.40*(double(rng())/2147483648.-1);raw[i]=synth(k,t,noise,noise,lp)*min(1.,(length-i)/240.);}
   double peak=1e-9;for(double x:raw)peak=max(peak,fabs(x));
   double level=(k==8||k==9?.43:1.)*19000/32767.; // -4.7 dBFS at most; interface sounds keep their balance, families are normalized
   double gain=k>=13||peak>1?level/peak:level; // scaled, never clipped
   auto&v=pcm[k][10];v.assign(length+22,0);
   auto put=[&](int i,int a){memcpy((char*)v.data()+i,&a,4);};
   memcpy(v.data(),"RIFF",4);put(4,length*2+36);memcpy(v.data()+4,"WAVEfmt ",8);put(16,16);put(20,65537);put(24,44100);put(28,88200);put(32,1048578);memcpy(v.data()+18,"data",4);put(40,length*2);
   int top=0;for(int i=0;i<length;i++){int q=int(lround(32767*clamp(raw[i]*gain,-1.0,1.0)));v[i+22]=short(q);top=max(top,abs(q));}
   peakDb[k]=float(20*log10(max(1,top)/32767.));
   for(int j=1;j<10;j++){auto&b=pcm[k][j];b=v;for(int i=22;i<(int)b.size();i++)b[i]=short(b[i]*j/10);}
   ms[k]=length*1000/44100;for(int f=0;f<48;f++){int p=0;for(int i=f*441;i<min(length,(f+1)*441);i++)p=max(p,abs((int)v[i+22]));env[k][f]=p/19000.f;}
  }ready=true;
 }
 void start(){task=thread([this]{
  prepare();
  for(;;){int id;{unique_lock<mutex>lock(gate);wake.wait(lock,[&]{return slot!=-1||quit;});if(quit)break;id=slot;slot=-1;}
   if(!id)PlaySoundW(nullptr,nullptr,0);
   else PlaySoundW((LPCWSTR)pcm[id/11][id%11].data(),nullptr,SND_ASYNC|SND_MEMORY|SND_NODEFAULT);
  }PlaySoundW(nullptr,nullptr,0);
 });}
 void play(int k,int volume){if(k<0||k>=N)return;{lock_guard<mutex>lock(gate);slot=volume?k*11+clamp((volume+5)/10,1,10):0;}wake.notify_one();}
 void close(){{lock_guard<mutex>lock(gate);quit=true;}wake.notify_one();if(task.joinable())task.join();}
} audioBus;
