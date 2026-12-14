#pragma once
#include <chrono>
double clockMs(){using namespace std::chrono;return duration<double,milli>(steady_clock::now().time_since_epoch()).count();}
void stats(ostream&l,const char*name,vector<double>v){sort(v.begin(),v.end());l<<name<<" ms n="<<v.size()<<" median="<<v[v.size()/2]<<" p95="<<v[v.size()*95/100]<<" p99="<<v[v.size()*99/100]<<" max="<<v.back()<<endl;}
template<class Wait,class Show,class Click>
void probe(ostream&log,Wait wait,Show display,Click click){
 lang=0;timeMode=TM_3_2;nextSide=0;reset(0,1);display(-1);wait(0);
 auto sample=[&](int i,int offset,int dy=0){
  G::Bitmap b(1260,810,PixelFormat32bppPARGB);{G::Graphics canvas(&b);g=&canvas;draw();g=nullptr;}
  G::Color c;b.GetPixel(int(X(i)+unit()/2)+offset,int(Y(i)+unit()/2)+dy,&c);return c.GetValue();
 };
 auto frozen=leftMs[0];auto before=sample(36,0);click(52,WM_LBUTTONDOWN);require(sel==52&&sample(36,0)!=before);display(3);click(52,WM_LBUTTONUP);
 Sleep(75);tick();require(!stamp&&leftMs[0]==frozen&&leftMs[1]==frozen);
 pick(52);pick(36);tick();require(!stamp);log<<"pre-move freeze and rendered chess dots pass"<<endl;
 vector<double> input,frames,tabs;
 for(int i=0;i<64;i++){
  sel=-1;auto t=clockMs();click(52,WM_LBUTTONDOWN);display(-1);input.push_back(clockMs()-t);click(52,WM_LBUTTONUP);
  require(sel==52);
 }
 stats(log,"mouse down to offscreen draw",input);
 pick(36);require(st.board[36]=='P'&&leftMs[0]==frozen+2000&&stamp);wait(1);
 auto start=now();change(0,0);reset(0,0);playMove(st.find("e2e4"));wait(1);Sleep(80);
 for(int i=0;i<144;i++){
  auto t=clockMs();int group=(i/8)%3;
  switch(i%8){
   case 0:change(group,2);break;
   case 1:act(18);break;
   case 2:act(18);break;
   case 3:change((group+1)%3,2);break;
   case 4:change(group,1);break;
   case 5:change(group,0);break;
   case 6:act(16);break;
   case 7:reset(group,2);break;
  }
  if(i%9==0)SetWindowPos(win,nullptr,0,0,950+i*2,650+i,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
  drain();require(!failed);
  int pieces=count_if(st.board.begin(),st.board.end(),[](char c){return c!='.';});
  require(pieces==(game==CHESS?32:game==TAL?24:40));
  for(auto&u:suggested)require(mode==2&&st.find(u)>=0);
  auto f=clockMs();display(-1);frames.push_back(clockMs()-f);tabs.push_back(clockMs()-t);
 }
 stats(log,"transition incl draw",tabs);stats(log,"offscreen frame",frames);log<<"144 transitions pass"<<endl;
 timeMode=0;reset(0,1);wait(0);int j=0;
 for(S u:VS{"f2f3","e7e5","g2g4","d8h4"}){playMove(st.find(u));wait(++j);}
 require(st.end==2&&stamp==0&&resultText()==ux(3));display(4);
 change(1,1);change(0,1);require(st.end==2&&cur==4);log<<"mate preserved pass"<<endl;
 visit(2);wait(2);auto limit=now()+6000;while(suggested.empty()&&now()<limit){drain();Sleep(10);}
 require(!suggested.empty()&&depth>0);display(5);act(16);display(6);act(310);require(suggested.empty());wait(cur);log<<"arrow review pass"<<endl;
 for(int kind:{1,2}){
  reset(kind,1);wait(0);
  if(kind==2){root="4k4/P8/9/9/9/9/3P5/9/4K4[P] w - - 0 1";request();wait(0);}
  int target=kind==1?st.legal.front().b:sq("b6",9);
  auto a=sample(target,0);pick(kind==1?st.legal.front().a:81);require(a!=sample(target,0));display(6+kind);
 }
 log<<"rendered checkers and shogi drop dots pass"<<endl;
 reset(0,1);root="4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1";request();wait(0);
 auto ring=sample(27,33,33);pick(36);require(sample(27,33,33)!=ring);log<<"capture fang frame pass"<<endl;
 for(int i=0;i<13;i++){lang=i;dialogPx=32;say(17,true);display(i==8?9:-1);require(speech[i].size()==40);for(int k=0;k<40;k++){say(k,true);require(voice==k);}}
 lang=0;dialogPx=24;say(0,true);menu=1;display(10);menu=3;display(11);menu=0;
 for(int freq:{0,4}){
  frequency=freq;double t=clockMs();for(int j=0;j<10000;j++)say(j%19,true);
  log<<"speech dispatch mean ms frequency "<<freq<<" "<<(clockMs()-t)/10000<<endl;
  vector<double>d;for(int j=0;j<40;j++){auto t0=clockMs();say(j,true);display(-1);d.push_back(clockMs()-t0);}stats(log,freq?"off draw":"talkative draw",d);
 }
 double t=clockMs();for(int i=0;i<1000;i++)sound(i%10);log<<"audio queue mean ms "<<(clockMs()-t)/1000<<endl;
 frequency=0;lang=0;
 reset(0,0);wait(0);mode=1;int ply=0;
 for(S u:VS{"e2e4","e7e5","d1h5","b8c6","f1c4","g8f6"}){playMove(st.find(u));wait(++ply);}
 mode=0;react();require(voice==27);playMove(st.find("h5f7"));wait(7);require(st.end==1&&voice==28);
 log<<"verified mate threat and Kralle defeat triggers pass"<<endl;
 reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);
 mode=0;tree[0].m.b=tree[1].m.b;expected="e2e4";
 for(int i=22;i<=26;i++){offerVoice=i;react();require(voice==i);}
 offerVoice=-1;st.check=true;for(int i=0;i<10;i++){react();require(voice>=19&&voice<=21);}
 log<<"synthetic sacrifice routing and check pool pass"<<endl;
 reset(0,1);wait(0);lang=0;timeMode=0;
}
