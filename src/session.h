#pragma once
#include "sound.h"
int nextSide=0,strength=4,animMs=100,frequency=0,dialogPx=24,arrows=4,depth=0;
bool coords=true,bar=true,premoves=true,tactics=true;
bool warned[2]={};int reason=0;
long long nextSpeech=0,readUntil=0;
int delayed=-1,lastMenuLine=0;
vector<vector<W>> speech;
VS suggested;
deque<int> held;
long long soundAt=0;int soundKind=-1;
void sound(int k){if(!mute&&volume){audioBus.play(k,volume);soundKind=k;soundAt=now();}}
void initSpeech(){
 for(auto&list:translations){speech.emplace_back();for(auto&l:list)speech.back().push_back(wide(l));}
}
int drawLine(int first,int count){
 static mt19937 rng((unsigned)now());static map<int,vector<int>> pools;
 auto&v=pools[first*100+count];if(v.empty()){for(int i=0;i<count;i++)v.push_back(i+first);shuffle(v.begin(),v.end(),rng);}
 if(v.back()==voice&&count>1){if(v.size()>1)swap(v.back(),v.front());else{v.clear();return drawLine(first,count);}}
 int k=v.back();v.pop_back();return k;
}
void say(int k,bool urgent=false){
 if(frequency==4)return;
 long long t=now();
 if(!urgent&&t<readUntil){delayed=k;return;}
 if(k<19)lastMenuLine=k;voice=k;delayed=-1;lastTalk=t;
 int length=(int)speech[lang][k].size();
 readUntil=t+max(2500,length*(lang>=1&&lang<=4?160:65));
 nextSpeech=max(readUntil,t+int(4400+(t%1800))+frequency*3500);paint();
}
void chatter(){
 if(frequency==4)return;
 auto t=now();
 if(delayed>=0&&t>=readUntil){int k=delayed;delayed=-1;if(k<19)say(k);else if(k>=29&&!st.end&&mode==0)say(k);return;}
 if(t>=nextSpeech&&(menu||!cur||mode==2)&&!st.end)say(drawLine(0,19));
}
struct Session {
 State pos;vector<Node> nodes;int at=0,side=1,time=0,bonus=0,outcome=0;
 S fen;bool flip=false,timeout=false,valid=false,needs=false;long long ms[2]{},byo=0;W label;
} parked[3][3];
void park(){
 auto&x=parked[game][mode];x.pos=st;x.nodes=tree;x.at=cur;x.side=seatAI;x.fen=root;x.flip=rot;x.valid=true;x.needs=pending;
 x.time=activeTime;x.ms[0]=leftMs[0];x.ms[1]=leftMs[1];x.byo=period;x.bonus=inc;x.label=matchTime;x.timeout=flag;x.outcome=reason;
}
void preview(Turn m){
 char c=m.a>=81?(st.stm?tolower(m.id[0]):toupper(m.id[0])):st.board[m.a];
 bool plus=m.a<81&&st.promoted[m.a];
 if(m.a<81){st.board[m.a]='.';st.promoted[m.a]=false;}
 if(game==CHESS){
  if(toupper(c)=='K'&&abs(m.a-m.b)==2){int side=m.b>m.a?1:-1;int rook=m.a+(side==1?3:-4);st.board[m.a+side]=st.board[rook];st.board[rook]='.';}
  if(toupper(c)=='P'&&st.board[m.b]=='.'&&m.a%8!=m.b%8)st.board[m.a/8*8+m.b%8]='.';
  if(m.id.size()==5)c=st.stm?m.id[4]:toupper(m.id[4]);
 }else if(game==TAL){
  int from=m.a;for(int dest:m.via){if(abs(dest/8-from/8)==2)st.board[(from+dest)/2]='.';from=dest;}
  if(m.b/8==(st.stm?0:7))c=st.stm?'k':'K';
 }else{
  if(m.id.back()=='+')plus=true;
  if(m.a>=81){auto i=st.hand.find(c);if(i!=S::npos)st.hand.erase(i,1);}
  if(st.board[m.b]!='.')st.hand+=char(st.stm?tolower(st.board[m.b]):toupper(st.board[m.b]));
 }
 st.board[m.b]=c;st.promoted[m.b]=plus;st.stm^=1;st.check=false;st.legal.clear();
}
