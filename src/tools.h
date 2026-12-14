#pragma once
// Free tools: threat overlay, board set-up, best-move practice, mistake practice, hidden pieces,
// and saving or opening games as ordinary files. Nothing here talks to anything outside this computer.
#include <commdlg.h>
#include <filesystem>
bool rootOK(S s);
constexpr C venom=0xa6ff3d;
constexpr int T=1000000; // ids for tool buttons, far above move-history ids
bool threats=false,blind=false;
W lab(int k){return ux(k);} // 38 Set up board … 52 Start position

// ---------- chess threat geometry (index 0 = a8) ----------
int worth(char p){switch(toupper(p)){case 'P':return 1;case 'N':case 'B':return 3;case 'R':return 5;case 'Q':return 9;}return 100;}
int sideOf(char p){return isupper(p)?0:1;}
bool reaches(const S&b,int f,int t){
 char p=b[f];if(p=='.'||f==t)return false;char u=toupper(p);
 int dr=t/8-f/8,dc=t%8-f%8;
 switch(u){
  case 'P':return dr==(isupper(p)?-1:1)&&abs(dc)==1;
  case 'N':return (abs(dr)==1&&abs(dc)==2)||(abs(dr)==2&&abs(dc)==1);
  case 'K':return max(abs(dr),abs(dc))==1;
 }
 bool line=!dr||!dc,diag=abs(dr)==abs(dc);
 if(!((u!='B'&&line)||(u!='R'&&diag)))return false;
 int sr=(dr>0)-(dr<0),sc=(dc>0)-(dc<0);
 for(int r=f/8+sr,c=f%8+sc;r*8+c!=t;r+=sr,c+=sc)if(b[r*8+c]!='.')return false;
 return true;
}
struct Threats{vector<int> loose;vector<array<int,3>> pins;}; // pin: attacker, pinned piece, king
// "Loose" = can be taken for free, or by a cheaper piece. Pins are absolute (the piece shields its king).
Threats findThreats(const S&b){
 Threats r;if(game!=CHESS||b.size()<64)return r;
 for(int t=0;t<64;t++){char p=b[t];if(p=='.'||toupper(p)=='K')continue;
  int low=1000,att=0,def=0;
  for(int f=0;f<64;f++)if(b[f]!='.'&&reaches(b,f,t)){if(sideOf(b[f])==sideOf(p))def++;else{att++;low=min(low,worth(b[f]));}}
  if(att&&(!def||low<worth(p)))r.loose.push_back(t);
 }
 for(int k=0;k<64;k++){if(toupper(b[k])!='K')continue;int s=sideOf(b[k]);
  for(int f=0;f<64;f++){char q=toupper(b[f]);if(b[f]=='.'||sideOf(b[f])==s||(q!='R'&&q!='B'&&q!='Q'))continue;
   int dr=k/8-f/8,dc=k%8-f%8;bool line=!dr||!dc,diag=abs(dr)==abs(dc);
   if(!((q!='B'&&line)||(q!='R'&&diag)))continue;
   int sr=(dr>0)-(dr<0),sc=(dc>0)-(dc<0),cnt=0,mid=-1;
   for(int r=f/8+sr,c=f%8+sc;r*8+c!=k;r+=sr,c+=sc)if(b[r*8+c]!='.'){cnt++;mid=r*8+c;}
   if(cnt==1&&sideOf(b[mid])==s)r.pins.push_back({f,mid,k});
  }
 }
 return r;
}
float X(int);float Y(int);float unit();
// Razor wire: a taut strand with crossed barbs. Used for pins.
void razorWire(float x,float y,float u,float v,C c,int a=235){
 ln(x,y,u,v,obsidian,4.5f,a);ln(x,y,u,v,c,1.8f,a);
 float L=hypotf(u-x,v-y);if(L<1)return;float dx=(u-x)/L,dy=(v-y)/L;
 for(float s=12;s<L-8;s+=17){float px=x+dx*s,py=y+dy*s;
  ln(px-5*(dx+dy),py-5*(dy-dx),px+5*(dx+dy),py+5*(dy-dx),c,1.5f,a);ln(px-5*(dx-dy),py-5*(dy+dx),px+5*(dx-dy),py+5*(dy+dx),c,1.5f,a);}
}
void venomUnder(const Threats&t){ // drawn beneath the pieces so they stay readable
 float d=unit();for(int s:t.loose){float x=X(s)+d/2,y=Y(s)+d/2;dot(x,y,d*.47f,venom,0,1,46);dot(x,y,d*.36f,venom,0,1,58);}
}
void venomMarks(const Threats&t){
 float d=unit();
 for(int s:t.loose){float x=X(s)+d-4,y=Y(s)+4; // a venom fang in the corner: shape, not just colour
  poly({{x,y},{x-d*.24f,y},{x-d*.05f,y+d*.3f}},venom,obsidian,1.5f);}
 for(auto&p:t.pins){
  razorWire(X(p[0])+d/2,Y(p[0])+d/2,X(p[2])+d/2,Y(p[2])+d/2,red);
  float x=X(p[1])+d/2,y=Y(p[1])+d/2;
  for(int i=0;i<8;i++){float a=i*.785f,c=cosf(a),s=sinf(a);poly({{x+c*d*.5f,y+s*d*.5f},{x+c*d*.38f-s*5,y+s*d*.38f+c*5},{x+c*d*.38f+s*5,y+s*d*.38f-c*5}},red,obsidian,1);}
 }
}

// ---------- board set-up ----------
struct Brush{char c;bool prom;};
S edBoard;vector<char> edProm;S edHand;int edSide=0,edBrush=-1,edDown=-1;bool palDrag=false;
float edMx=0,edMy=0,edFromX=0,edFromY=0;bool edDragging=false; // a visible drag in the editor: where the pointer is, whether it has really moved
void edCancelDrag(){edDown=-1;palDrag=false;edDragging=false;ReleaseCapture();paint();}
vector<Brush> palette(){
 vector<Brush> v;
 if(game==CHESS)for(char c:S("KQRBNPkqrbnp"))v.push_back({c,false});
 else if(game==TAL)for(char c:S("PKpk"))v.push_back({c,false});
 else for(int s:{0,1}){for(char c:S("KRBGSNLP"))v.push_back({char(s?tolower(c):c),false});for(char c:S("RBSNLP"))v.push_back({char(s?tolower(c):c),true});}
 v.push_back({'.',false});return v;
}
bool playable(int i){ // checkers pieces only stand on the 32 playing squares
 if(game!=TAL)return i>=0&&i<n*n;for(int k=0;k<32;k++)if(cell(k)==i)return true;return false;
}
void startEditor(){
 cancel();editing=true;edErr=0;edBrush=-1;edDown=-1;quiz=false;
 edBoard=st.board;edProm.assign(81,0);for(int i=0;i<81;i++)edProm[i]=st.promoted[i];edHand=st.hand;edSide=st.stm;paint();
}
void edClear(){for(int i=0;i<n*n;i++){edBoard[i]='.';edProm[i]=0;}edHand.clear();edErr=0;}
void edStart(){auto s=Engines::initial(game);edBoard=s.board;for(int i=0;i<81;i++)edProm[i]=s.promoted[i];edHand=s.hand;edSide=0;edErr=0;}
void edPlace(int i,bool force){
 auto p=palette();if(edBrush<0||edBrush>=(int)p.size()||!playable(i))return;auto b=p[edBrush];
 if(!force&&edBoard[i]==b.c&&bool(edProm[i])==b.prom){edBoard[i]='.';edProm[i]=0;}else{edBoard[i]=b.c;edProm[i]=b.c!='.'&&b.prom;}
 edErr=0;
}
void edMove(int a,int b){if(edBoard[a]=='.'||!playable(b))return;edBoard[b]=edBoard[a];edProm[b]=edProm[a];edBoard[a]='.';edProm[a]=0;edErr=0;}
const S handOrder="PLNSGBR";int handMax(char c){return S("PLNSGBR").find(toupper(c))==0?18:toupper(c)=='B'||toupper(c)=='R'?2:4;}
void edHandAdd(int side,int j,int delta){
 char c=side?char(tolower(handOrder[j])):handOrder[j];int k=count(edHand.begin(),edHand.end(),c);
 if(delta>0&&k<handMax(c))edHand+=c;
 if(delta<0&&k){edHand.erase(edHand.find(c),1);}
 edErr=0;
}
S edFen(){
 S f;
 if(game==TAL){
  S w,b;for(int k=0;k<32;k++){char p=edBoard[cell(k)];if(p=='.')continue;S t=(toupper(p)=='K'?"K":"")+to_string(k+1);S&l=isupper(p)?b:w;if(!l.empty())l+=",";l+=t;}
  return S(edSide?"W":"B")+":W"+w+":B"+b;
 }
 for(int r=0;r<n;r++){int gap=0;for(int c=0;c<n;c++){int i=r*n+c;char p=edBoard[i];
   if(p=='.'){gap++;continue;}if(gap){f+=to_string(gap);gap=0;}if(edProm[i])f+='+';f+=p;}
  if(gap)f+=to_string(gap);if(r+1<n)f+='/';}
 if(game==SHOGI){S h;for(int s:{0,1})for(char c:S("RBGSNLP")){char x=s?char(tolower(c)):c;h+=S(count(edHand.begin(),edHand.end(),x),x);}
  return f+"["+h+"] "+(edSide?"b":"w")+" - - 0 1";}
 S cs;auto&b=edBoard;if(b[60]=='K'&&b[63]=='R')cs+='K';if(b[60]=='K'&&b[56]=='R')cs+='Q';if(b[4]=='k'&&b[7]=='r')cs+='k';if(b[4]=='k'&&b[0]=='r')cs+='q';
 return f+" "+(edSide?"b":"w")+" "+(cs.empty()?"-":cs)+" - 0 1";
}
// Plain checks before the engine sees the position. Anything subtler is caught when the engine refuses it.
int edProblem(){ // 0: fine. Otherwise the explanation shown is ux(52+code)
 auto&b=edBoard;
 if(game==CHESS){
  if(count(b.begin(),b.begin()+64,'K')!=1||count(b.begin(),b.begin()+64,'k')!=1)return 1;
  for(int c=0;c<8;c++)if(toupper(b[c])=='P'||toupper(b[56+c])=='P')return 2;
  int k=int(S(b.begin(),b.begin()+64).find(edSide?'K':'k'));
  for(int f=0;f<64;f++)if(b[f]!='.'&&sideOf(b[f])==edSide&&reaches(b,f,k))return 4; // the side not moving is in check
 }
 if(game==SHOGI){
  if(count(b.begin(),b.begin()+81,'K')!=1||count(b.begin(),b.begin()+81,'k')!=1)return 1;
  for(int i=0;i<81;i++){char p=b[i];if(p=='.'||edProm[i])continue;int r=i/9,ahead=isupper(p)?r:8-r;char u=toupper(p);
   if((u=='P'||u=='L')&&ahead<1)return 2;if(u=='N'&&ahead<2)return 2;}
  for(int c=0;c<9;c++)for(char p:{'P','p'}){int k=0;for(int r=0;r<9;r++)if(b[r*9+c]==p&&!edProm[r*9+c])k++;if(k>1)return 3;}
 }
 return rootOK(edFen())?0:5;
}
void keepForUndo(bool fromEditor){undoSetup={true,fromEditor,tree,cur,mode,root,st};}
// Reads the board part of a typed chess or shogi position into the set-up board, so it gets the same checks.
bool loadFen(const S&s){
 auto v=split(s);if(v.size()<2)return false;S b=v[0],hand;size_t k=b.find('[');
 if(k!=S::npos){if(b.back()!=']')return false;hand=b.substr(k+1,b.size()-k-2);b=b.substr(0,k);}
 S board(81,'.');vector<char> pr(81,0);int r=0,c=0;bool plus=false;
 for(size_t i=0;i<b.size();i++){char ch=b[i];
  if(ch=='/'){r++;c=0;continue;}if(ch=='+'){plus=true;continue;}
  if(isdigit((unsigned char)ch)){c+=ch-'0';continue;}
  if(r>=n||c>=n||!isalpha((unsigned char)ch))return false;board[r*n+c]=ch;pr[r*n+c]=plus;plus=false;c++;}
 edBoard=board;edProm=pr;edHand=hand;edSide=v[1]=="b";return true;
}
void reloadEditor(){edBoard=st.board;edProm.assign(81,0);for(int i=0;i<81;i++)edProm[i]=st.promoted[i];edHand=st.hand;edSide=st.stm;edBrush=-1;}
void edApply(bool play){
 int bad=edProblem();if(bad){edErr=bad;sound(9);paint();return;}
 S f=edFen();keepForUndo(true);editing=false;
 if(play){park();reset(game,0);}else reset(game,2);
 root=f;edApplied=true;request();paint();
}

// ---------- practice ----------
bool slip(int k){ // the move into node k lost 1.5 pawns or more for the side that played it, by the engine's own scores
 int p=tree[k].parent;if(!k||!tree[p].hasEv||!tree[k].hasEv||!tree[p].has)return false;
 return (tree[p].ev-tree[k].ev)*(tree[p].snap.stm?-1:1)>=150;
}
vector<int> mainline(){auto p=pathTo(cur);int j=cur;while(nextOf(j)>=0){j=nextOf(j);p.push_back(j);}p.insert(p.begin(),0);return p;}
void practiceMistakes(){
 auto p=mainline();
 practiceKind=2;anaTab=1;
 if(any_of(p.begin(),p.end(),[](int i){return !tree[i].hasEv;})){afterSweep=2;act(46);quizMsg=3;return;} // score the game first, then continue
 int here=int(find(p.begin(),p.end(),cur)-p.begin());
 for(int pass=0;pass<2;pass++)for(int i=1;i<(int)p.size();i++){
  if(pass==0&&i<=here+1)continue;
  if(slip(p[i])){studyNode=p[i];visit(tree[p[i]].parent);quiz=true;practiceKind=2;hintLevel=0;quizMsg=0;return;}
 }
 quizMsg=4;sound(8); // nothing to practise
}

#include "shogi.h"
// ---------- saving and opening ----------
S gameText(){
 auto p=mainline();p.erase(p.begin());
 S result=st.end==1?(game==TAL?"2-0":"1-0"):st.end==2?(game==TAL?"0-2":"0-1"):st.end==3?(game==TAL?"1-1":"1/2-1/2"):"*";
 S t;
 if(game==CHESS)t="[Event \"Kralle\"]\n[Site \"Local\"]\n[Result \""+result+"\"]\n";
 if(game==TAL)t="[Event \"Kralle\"]\n[GameType \"21\"]\n[Result \""+result+"\"]\n";
 if(game==SHOGI)t="[Game \"Shogi\"]\n[Event \"Kralle\"]\n";
 if(!root.empty())t+=(game==CHESS?"[SetUp \"1\"]\n":"")+S("[FEN \"")+root+"\"]\n";
 t+="\n";int ply=0;int first=tree[0].has?tree[0].snap.stm:0;
 for(int i:p){int j=ply+first;
  if(game!=SHOGI&&j%2==0)t+=to_string(j/2+1)+". ";else if(game!=SHOGI&&ply==0)t+=to_string(j/2+1)+"... ";
  t+=(game==SHOGI?tree[i].m.id:tree[i].m.label)+" ";if(++ply%12==0)t+="\n";}
 return t+(game==SHOGI?"":result)+"\n";
}
W fileDialog(bool save){
 wchar_t name[1024]=L"";OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=win;o.lpstrFile=name;o.nMaxFile=1024;
 static W filt;filt.clear();auto add=[&](const W&name,const W&pat){filt+=name;filt.push_back(0);filt+=pat;filt.push_back(0);};
 if(game==SHOGI){add(L"KIF (UTF-8)",L"*.kifu");add(L"Kralle session",L"*.ksession");add(L"KIF (Shift_JIS)",L"*.kif");add(L"CSA",L"*.csa");add(L"TXT",L"*.txt");}
 else{add(L"PGN / PDN / TXT",L"*.pgn;*.pdn;*.txt");add(L"Kralle session",L"*.ksession");add(L"KIF / CSA",L"*.kif;*.kifu;*.csa");}
 if(save)add(wy(Y_PRINTREC),L"*.html"); // a printable record of the game, saved like any other file
 add(L"*",L"*.*");filt.push_back(0);o.lpstrFilter=filt.c_str();
 o.lpstrDefExt=game==CHESS?L"pgn":game==TAL?L"pdn":L"kifu";
 o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST); // keep the working folder: engines start from it
 if(!(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o)))return L"";return name;
}
bool saveTo(const W&path);
S gameRecordHtml();
bool printable(const W&p){return p.size()>5&&(_wcsicmp(p.c_str()+p.size()-5,L".html")==0||_wcsicmp(p.c_str()+p.size()-4,L".htm")==0);}
bool saveTo2(const W&path){if(printable(path))return commitFile(path,gameRecordHtml());S t=game==SHOGI?shogiFileText(path):S();if(t.empty())t=gameText();return commitFile(path,t);}
void saveGame(){W p=fileDialog(true);if(!p.empty())sound(saveTo(p)?3:9);}
deque<S>& importQueue();
// Reads a game file defensively: size cap, headers, comments, variations and annotations are stripped.
// Opening a file never costs the current game: it is kept before anything changes and comes back exactly if the
// file is refused, here or while its moves are replayed (main.cpp, import queue).
void sessionCancel(); // a session being replayed is dropped with the file
struct Rescue{bool armed=false;int g=0,m=0;Session s;} rescue;long long openErrorAt=-100000;
void rescueSave(){tick();park();rescue.armed=true;rescue.g=game;rescue.m=mode;rescue.s=parked[game][mode];}
void openRefused(){openErrorAt=now();sound(9);paint();}
void rescueRestore(){
 importQueue().clear();sessionCancel();if(!rescue.armed){openRefused();return;}rescue.armed=false;
 int ns=nextSide;nextSide=0;reset(rescue.g,rescue.m);nextSide=ns;auto&x=rescue.s;
 st=x.pos;tree=x.nodes;cur=x.at;root=x.fen;seatAI=x.side;rot=x.flip;flag=x.timeout;reason=x.outcome;
 activeTime=x.time;leftMs[0]=x.ms[0];leftMs[1]=x.ms[1];period=x.byo;inc=x.bonus;matchTime=x.label;
 if(!st.end){request();pending=x.needs;stamp=cur&&mode!=2?now():0;}else{wanted=++serial;pending=false;}
 failed=false;openRefused();
}
// ---------- sessions (.ksession): the whole tree with every variation, the clocks at each move, evaluations, the live clock ----------
// Opening one replays every move through the rules engine, in the order the tree was built, so a file can only ever
// describe legal positions; anything odd is refused and the game on screen comes back, as with other files.
bool isSession(const W&p){return p.size()>9&&_wcsicmp(p.c_str()+p.size()-9,L".ksession")==0;}
S toUtf8(const W&w){if(w.empty())return S();int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);S s(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);return s;}
S sessionText(){
 tick();auto L=[](long long v){return to_string(v);};
 S t="kralle-session 1\ngame\t"+L(game)+"\t"+L(mode)+"\t"+L(seatAI)+"\t"+L(rot)+"\n";
 t+="clock\t"+L(activeTime)+"\t"+L(leftMs[0])+"\t"+L(leftMs[1])+"\t"+L(inc)+"\t"+L(period)+"\t"+L(flag)+"\t"+L(reason)+"\n";
 S label=toUtf8(matchTime);for(char&c:label)if(c=='\t'||c=='\n'||c=='\r')c=' ';t+="label\t"+label+"\nroot\t"+root+"\nend\t"+L(st.end)+"\t"+L(st.cause)+"\ncur\t"+L(cur)+"\n";
 for(size_t i=0;i<tree.size();i++){auto&x=tree[i];t+="n\t"+L(i?x.parent:-1)+"\t"+(i?x.m.id:S("-"))+"\t"+L(x.clk[0])+"\t"+L(x.clk[1])+"\t"+L(x.hasEv)+"\t"+L(x.ev)+"\t"+L(x.evDepth)+"\t"+L(x.pref)+"\n";}
 return t;
}
struct SessionLoad{bool armed=false;int g=0,m=0,seat=1,rot=0,active=0,flag=0,reason=0,end=0,cause=0,cur=0;long long ms[2]{},inc=0,period=0;W label;S root;
 struct N{int parent=-1;S id;long long clk[2]{};int hasEv=0,ev=0,evDepth=0,pref=-1;};vector<N> nodes;} sessionLoad;
void sessionCancel(){sessionLoad=SessionLoad{};}
bool rootOK(S s);
bool openSession(const S&s){
 if(netMid>=0||sessionLoad.armed||rescue.armed||s.find('\0')!=S::npos)return false;
 set<S> fields;set<pair<int,S>> edges;
 SessionLoad x;istringstream in(s);S line;bool head=false,gameOk=false,clockOk=false,curOk=false;
 auto num=[](const S&v,long long lo,long long hi,long long&out){if(v.empty()||v.size()>20)return false;char*e=nullptr;errno=0;long long r=strtoll(v.c_str(),&e,10);if(errno||*e||r<lo||r>hi)return false;out=r;return true;};
 while(getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;
  if(!head){if(line!="kralle-session 1")return false;head=true;continue;}
  VS f;{size_t a=0;for(;;){size_t b=line.find('\t',a);f.push_back(line.substr(a,b==S::npos?S::npos:b-a));if(b==S::npos)break;a=b+1;}}
  if(f[0]!="n"&&!fields.insert(f[0]).second)return false;
  long long v[9];
  if(f[0]=="game"&&f.size()==5){for(int i=0;i<4;i++)if(!num(f[i+1],0,2,v[i]))return false;x.g=(int)v[0];x.m=(int)v[1];x.seat=(int)v[2];x.rot=(int)v[3];if(x.seat>1||x.rot>1)return false;gameOk=true;}
  else if(f[0]=="clock"&&f.size()==8){if(!num(f[1],0,1,v[0])||!num(f[2],-(1LL<<40),1LL<<40,v[1])||!num(f[3],-(1LL<<40),1LL<<40,v[2])||!num(f[4],0,1LL<<30,v[3])||!num(f[5],0,1LL<<40,v[4])||!num(f[6],0,1,v[5])||!num(f[7],0,1000,v[6]))return false;
   x.active=(int)v[0];x.ms[0]=v[1];x.ms[1]=v[2];x.inc=v[3];x.period=v[4];x.flag=(int)v[5];x.reason=(int)v[6];clockOk=true;}
  else if(f[0]=="label"&&f.size()==2){x.label=wide(f[1].substr(0,120));W c;for(wchar_t ch:x.label)if(ch>=32&&ch!=127&&!(ch>=0x202a&&ch<=0x202e)&&!(ch>=0x2066&&ch<=0x2069))c+=ch;x.label=c;}
  else if(f[0]=="root"&&f.size()==2){x.root=f[1];}
  else if(f[0]=="end"&&f.size()==3){if(!num(f[1],0,3,v[0])||!num(f[2],0,200,v[1]))return false;x.end=(int)v[0];x.cause=(int)v[1];}
  else if(f[0]=="cur"&&f.size()==2){if(!num(f[1],0,19999,v[0]))return false;x.cur=(int)v[0];curOk=true;}
  else if(f[0]=="n"&&f.size()==9){if(x.nodes.size()>=20000)return false;SessionLoad::N n;int i=(int)x.nodes.size();
   if(!num(f[1],-1,19999,v[0])||(i==0)!=(v[0]==-1)||v[0]>=i)return false;n.parent=(int)v[0]; // parents come first: a tree, never a cycle
   n.id=f[2];if(i==0?n.id!="-":(n.id.empty()||n.id.size()>24||n.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@+*=x-:")!=S::npos))return false;
   if(!num(f[3],-(1LL<<40),1LL<<40,v[1])||!num(f[4],-(1LL<<40),1LL<<40,v[2])||!num(f[5],0,1,v[3])||!num(f[6],-100000,100000,v[4])||!num(f[7],0,1000,v[5])||!num(f[8],-1,19999,v[6]))return false;
   n.clk[0]=v[1];n.clk[1]=v[2];n.hasEv=(int)v[3];n.ev=(int)v[4];n.evDepth=(int)v[5];n.pref=(int)v[6];
   if(!edges.emplace(n.parent,n.id).second)return false; // the same move twice from one position
   x.nodes.push_back(n);}
  else return false;}
 if(!head||!gameOk||!clockOk||!curOk||x.nodes.empty()||x.cur>=(int)x.nodes.size())return false;
 if(fields.size()!=6||!fields.count("end")||!fields.count("label")||!fields.count("root"))return false;
 if(!x.end&&(x.flag||x.reason||x.cause))return false;
 if(x.reason&&x.reason!=8&&x.reason!=9)return false;
 if(x.cause&&x.cause!=6&&x.cause!=7&&(x.cause<100||x.cause>C_DEADTIME))return false;
 if(x.active&&x.period&&x.g!=SHOGI)return false;
 if(x.flag&&(!x.active||x.m==2))return false;
 for(int i=0;i<(int)x.nodes.size();i++){auto&n=x.nodes[i];if(n.pref>=0&&(n.pref>=(int)x.nodes.size()||x.nodes[n.pref].parent!=i))return false;}
 if(!x.root.empty()){int keep=game;game=x.g;bool ok=rootOK(x.root);game=keep;if(!ok)return false;}
 rescueSave();change(x.g,2);reset(x.g,2);if(!x.root.empty()){root=x.root;request();}
 for(int i=1;i<(int)x.nodes.size();i++){if(x.nodes[i].parent!=i-1)importQueue().push_back("@"+to_string(x.nodes[i].parent));importQueue().push_back(x.nodes[i].id);}
 x.armed=true;sessionLoad=std::move(x);return true;
}
bool sessionApply(){ // the replay finished: the tree must be exactly the one in the file
 auto x=std::move(sessionLoad);sessionLoad=SessionLoad{};if(!x.armed)return false;
 if(tree.size()!=x.nodes.size())return false;for(size_t i=1;i<tree.size();i++)if(tree[i].parent!=x.nodes[i].parent||tree[i].m.id!=x.nodes[i].id||!tree[i].has)return false;
 auto&last=tree[x.cur].snap;
 if(last.end&&last.end!=x.end)return false;
 if(x.m!=2&&!tree[x.cur].kids.empty())return false;
 if(x.end&&!last.end){
  if(x.m==2)return false;
  int why=x.cause?x.cause:x.flag?C_TIME:x.reason==8?C_RESIGN:x.reason==9?C_AGREED:0;
  if(why==C_RESIGN){// Either player can resign between moves. A match against Kralle has a fixed human seat.
   if(x.end==3){if(x.g!=CHESS||!(last.dead[0]||last.dead[1]))return false;}
   else if((x.m==0&&x.end!=x.seat+1)||(x.g==CHESS&&last.dead[x.end-1]))return false;}
  else if(why==C_TIME||why==C_DEADTIME){if(!x.active||x.end!=(last.dead[1-last.stm]?3:2-last.stm)||x.ms[last.stm]>0)return false;}
  else if(why==C_DECLARE){if(x.g!=SHOGI||!declarable(last,last.stm)||x.end!=last.stm+1)return false;}
  else if(x.end!=3)return false;
  else if(why==6||why==7){if(x.g!=TAL||last.drawCause!=why)return false;}
  else if(why>=C_REP3&&why<=C_RULE75){
   if(x.g!=CHESS)return false;int count=0;for(int i=x.cur;;i=tree[i].parent){if(posKey(tree[i].snap.fen)==posKey(last.fen))count++;if(!i)break;}
   if(why==C_REP3&&count<3&&last.drawCause!=why||why==C_REP5&&count<5||
      why==C_RULE50&&halfMoves(last.fen)<100&&last.drawCause!=why||why==C_RULE75&&halfMoves(last.fen)<150)return false;
  }else if(why!=C_AGREED)return false;
 }
 for(size_t i=0;i<tree.size();i++){auto&n=x.nodes[i];auto&t=tree[i];t.clk[0]=n.clk[0];t.clk[1]=n.clk[1];t.hasEv=n.hasEv;t.ev=n.ev;t.evDepth=n.evDepth;t.pref=n.pref;}
 cancel();mode=x.m;seatAI=x.seat;rot=x.rot;activeTime=x.active;leftMs[0]=x.ms[0];leftMs[1]=x.ms[1];inc=(int)x.inc;period=x.period;flag=x.flag;reason=x.reason;matchTime=x.label;
 cur=x.cur;view=-1;histTop=-1;st=tree[cur].snap;
 if(x.end&&!st.end&&mode!=2&&!tree[cur].kids.size()){st.end=x.end;st.cause=x.cause;tree[cur].snap=st;} // a resignation, flag, claim or agreement is not in the position itself
 if(st.end){stamp=0;wanted=++serial;pending=false;}else if(mode==2){stamp=0;request();}else{request();stamp=cur?now():0;} // an ended game is not asked again: the engine would only see the position
 paint();return true;
}
bool saveTo(const W&path){if(isSession(path))return netMid<0&&!pending&&!sessionLoad.armed&&!rescue.armed&&commitFile(path,sessionText());return saveTo2(path);}
bool openFrom(const W&path){if(netMid>=0||rescue.armed||sessionLoad.armed)return false;
 {std::error_code e;auto bytes=std::filesystem::file_size(std::filesystem::path(path),e);if(e||bytes>1000000||bytes==0)return false;} // checked before reading
 ifstream f(std::filesystem::path(path),ios::binary);if(!f)return false;S s;s.resize(1000001);f.read(s.data(),1000001);s.resize(f.gcount());if(s.size()>1000000||s.find_first_not_of(" \t\r\n")==S::npos)return false;
 if(s.rfind("\xef\xbb\xbf",0)==0)s.erase(0,3);
 if(s.rfind("kralle-session ",0)==0)return netMid<0&&openSession(s);
 { // shogi KIF / CSA: decoded to a position and engine moves
  auto ends=[&](const wchar_t*e){size_t k=wcslen(e);return path.size()>=k&&_wcsicmp(path.c_str()+path.size()-k,e)==0;};
  bool kif=ends(L".kif")||ends(L".kifu")||s.find("手数----")!=S::npos,csa=ends(L".csa")||s.rfind("V2",0)==0;
  if(kif||csa){
   if(kif&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0)==0){ // Shift_JIS
    int k=MultiByteToWideChar(932,0,s.data(),(int)s.size(),nullptr,0);W w(k,0);MultiByteToWideChar(932,0,s.data(),(int)s.size(),w.data(),k);
    k=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);S u(k,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),u.data(),k,nullptr,nullptr);s=u;}
   S fen;VS mv;if(!(kif?readKif(s,fen,mv):readCsa(s,fen,mv)))return false;
   if(mv.empty()&&fen.empty()&&(kif?s.find("手合割")==S::npos&&s.find("手数")==S::npos:s.find("PI")==S::npos))return false; // nothing recognisable
   rescueSave();
   change(SHOGI,2);reset(SHOGI,2);if(!fen.empty()){if(!rootOK(fen)){rescueRestore();return true;}root=fen;request();}
   for(auto&m:mv)importQueue().push_back(m);return true;}
 }
 int g=CHESS;S fen;
 if(s.find("[GameType \"21\"]")!=S::npos||path.size()>4&&_wcsicmp(path.c_str()+path.size()-4,L".pdn")==0)g=TAL;
 if(s.find("[Game \"Shogi\"]")!=S::npos)g=SHOGI;
 S body;int depth=0;bool brace=false,semi=false;
 for(size_t i=0;i<s.size();i++){char c=s[i];
  if(semi){if(c=='\n')semi=false;continue;}
  if(brace){if(c=='}')brace=false;continue;}
  if(c=='{'){brace=true;continue;}if(c==';'){semi=true;continue;}
  if(c=='['&&depth==0){size_t e=s.find(']',i);if(e==S::npos)break;S h=s.substr(i,e-i+1);
   if(h.rfind("[FEN \"",0)==0&&h.size()>8)fen=h.substr(6,h.size()-8);i=e;continue;}
  if(c=='('){depth++;continue;}if(c==')'){depth=max(0,depth-1);continue;}
  if(!depth)body+=c;
 }
 for(char&c:body)if(isspace((unsigned char)c))c=' '; // newlines and tabs separate moves too
 if(fen.empty()&&split(body).empty())return false; // no position and no moves: not a game file
 rescueSave();change(g,2);reset(g,2);
 if(!fen.empty()){if(!rootOK(fen)){rescueRestore();return true;}root=fen;request();}
 int count=0;
 for(auto w:split(body)){
  if(w=="*"||w=="1-0"||w=="0-1"||w=="1/2-1/2"||w=="2-0"||w=="0-2"||w=="1-1")break;
  if(w[0]=='$')continue;
  if(w.find('.')!=S::npos)w=w.substr(w.rfind('.')+1);
  while(!w.empty()&&(w.back()=='!'||w.back()=='?'))w.pop_back();
  if(w.empty()||w.size()>24)continue;
  if(++count>2000)break;importQueue().push_back(w);
 }
 return true;
}
void openGame(){W p=fileDialog(false);if(!p.empty()&&!openFrom(p))openRefused();}
bool sameMove(const Turn&m,S s){
 auto bare=[](S x){while(!x.empty()&&(x.back()=='+'||x.back()=='#'))x.pop_back();return x;};
 return m.id==s||m.label==s||bare(m.label)==bare(s);
}

// ---------- more practice ----------
// Exercise positions. Chess ones are short original studies, each checked with Stockfish 11 as a win for the side to move (replaced two drawn
// pawn endings and a quiet opening position that had been listed as a tactic); checkers and shogi ones were found by the engines
// themselves (a winning multi-capture, a mating attack that starts with a drop) and are re-checked by the tests.
const vector<const char*> exChess[2]={
 {"8/8/8/4k3/8/8/8/4K2R w - - 0 1","1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1","4k3/8/4K3/4P3/8/8/8/8 w - - 0 1","4k3/8/4K3/4P3/8/8/8/7R w - - 0 1","8/8/8/3k4/8/8/8/3QK3 w - - 0 1"},
 {"r2qkbnr/ppp2ppp/2np4/4N3/2B1P3/2N5/PPPP1PPP/R1BbK2R w KQkq - 0 1","8/5k2/2q5/8/8/5N2/6P1/6K1 w - - 0 1","2r3k1/5ppp/8/8/8/8/1Q3PPP/2R3K1 w - - 0 1","r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 0 1"}};
const vector<const char*> exTal[2]={{
"W:WK2,K3,7,20,24:BK26","W:WK1,6,23,29:B12,K32","W:WK1,6,25:B23,K28","W:WK1,K6,22:BK24,K31","W:WK1,K6,17:BK24,K26","W:WK5,K6,17:BK25,K27"},{
"W:W20,21,23,26,27,29,30,32:B3,5,7,8,9,14,16,18","W:WK2,10,22,23,24,32:B5,7,8","B:W5,18,26,27,29,32:B1,2,4,7,13,15,16,28,K30","W:W18,21,23,24,26,27,29,30,32:B2,4,7,10,11,12,13,14,19","B:W17,25,26:B3,4,6,7,9,11,27,K31","W:W19,24,26,27,30,31,32:B2,3,4,5,6,15,16,21"}},exShogi[2]={{
"6k2/5l3/9/5S3/9/9/9/9/4K4[BGN] w - - 0 1","5bkp1/9/R8/9/9/9/9/9/4K4[GR] w - - 0 1","5kl2/6s2/9/1B2P4/9/9/9/9/4K4[BGG] w - - 0 1","4k4/3p1b3/R8/9/9/9/9/9/4K4[BGG] w - - 0 1"},{
"4sk3/5l3/9/3G5/7G1/9/9/9/4K4[GRS] w - - 0 1","2k6/2pp5/1P7/N8/9/9/9/9/4K4[NS] w - - 0 1","5k3/6p2/9/5N3/9/9/9/9/4K4[BRS] w - - 0 1","3gk4/3b5/4S4/9/N8/9/9/9/4K4[GGR] w - - 0 1","2k6/9/9/9/N5P2/9/9/9/4K4[RSS] w - - 0 1","6kg1/7l1/1G7/9/9/9/9/9/4K4[BR] w - - 0 1"}};
int exIndex[3][2]={};
// learning paths: short, original positions, each a win for the player checked by the tests with Kralle's own search;
// the two shogi tsume are mate in one. Kralle defends, and any move that keeps the win is accepted. Progress is kept for this session only.
struct Lesson{int game;const char* fen;int text;int kind;};
const Lesson lessons[]={
 {CHESS,"4k3/8/4K3/8/8/8/8/7R w - - 0 1",Y_L_C1,7},{CHESS,"6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1",Y_L_C2,7},
 {CHESS,"r2qkbnr/ppp2ppp/2np4/4N3/2B1P3/2N5/PPPP1PPP/R1BbK2R w KQkq - 0 1",Y_L_C3,7},{CHESS,"8/8/8/3k4/8/8/8/3QK3 w - - 0 1",Y_L_C4,6},
 {CHESS,"4k3/8/4K3/4P3/8/8/8/8 w - - 0 1",Y_L_C5,6},{CHESS,"8/8/8/4k3/8/8/8/4K2R w - - 0 1",Y_L_C6,6},
 {TAL,"B:W17,25,26:B3,4,6,7,9,11,27,K31",Y_L_K1,7},{TAL,"W:WK2,10,22,23,24,32:B5,7,8",Y_L_K2,7},
 {TAL,"B:W5,18,26,27,29,32:B1,2,4,7,13,15,16,28,K30",Y_L_K3,7},{TAL,"W:WK2,K3,7,20,24:BK26",Y_L_K4,6},
 {SHOGI,"4k4/9/p3P4/9/9/9/9/9/4K4[G] w - - 0 1",Y_L_S1,7},{SHOGI,"8k/9/p7P/9/9/9/9/9/4K4[G] w - - 0 1",Y_L_S2,7},
 {SHOGI,"4sk3/5l3/9/3G5/7G1/9/9/9/4K4[GRS] w - - 0 1",Y_L_S3,7},{SHOGI,"5kl2/6s2/9/1B2P4/9/9/9/9/4K4[BGG] w - - 0 1",Y_L_S4,6}};
const int LESSONS=int(sizeof(lessons)/sizeof(lessons[0]));
int lessonAt=-1;bool lessonDone[LESSONS]={};
int lessonTotal(){int k=0;for(auto&l:lessons)k+=l.game==game;return k;}
int lessonIndex(int ord){for(int i=0;i<LESSONS;i++)if(lessons[i].game==game&&!ord--)return i;return 0;}
int lessonOrdinal(int at){int k=0;for(int i=0;i<at;i++)k+=lessons[i].game==lessons[at].game;return k;}
void lessonStart(int at){
 keepForUndo(false);reset(game,2);root=lessons[at].fen;edApplied=true;request();
 quiz=true;practiceKind=lessons[at].kind;anaTab=1;quizMsg=0;hintLevel=0;exSide=-1;exDone=false;replyLabel.clear();lessonAt=at;
}
void lessonNext(){ // the next lesson of this game, the first unfinished one when starting
 int n=lessonTotal();if(!n)return;int ord=0;
 if(lessonAt>=0&&lessons[lessonAt].game==game)ord=(lessonOrdinal(lessonAt)+1)%n;
 else for(int i=0;i<n;i++)if(!lessonDone[lessonIndex(i)]){ord=i;break;}
 lessonStart(lessonIndex(ord));
}
void exerciseNext(int kind){ // 6 endgames, 7 tactics (checkers combinations, shogi drops and mates)
 auto&list=(game==CHESS?exChess:game==TAL?exTal:exShogi)[kind==7];if(list.empty()){quizMsg=4;return;}
 int&k=exIndex[game][kind==7];S f=list[k%list.size()];k++;
 keepForUndo(false);reset(game,2);root=f;edApplied=true;request();lessonAt=-1;
 quiz=true;practiceKind=kind;anaTab=1;quizMsg=0;hintLevel=0;exSide=-1;exDone=false;replyLabel.clear();
}
void guessStart(){ // replay the loaded game from its start and guess each move
 auto p=mainline();if(p.size()<3){quizMsg=4;practiceKind=3;return;}
 guessLine=p;guessOk=guessTried=guessGood=0;quiz=false;practiceKind=3;visit(p.front(),false);practiceKind=3;anaTab=1;
}
void openingCheck(){ // the first slip in the first twelve moves of each side
 auto p=mainline();int span=min((int)p.size(),25);
 for(int i=1;i<span;i++)if(slip(p[i])){studyNode=p[i];visit(tree[p[i]].parent);quiz=true;practiceKind=4;quizMsg=9;anaTab=1;return;}
 practiceKind=4;quizMsg=4;
}
void openingStart(){
 auto p=mainline();int span=min((int)p.size(),25);sweep.clear();
 for(int i=0;i<span;i++)if(!tree[p[i]].hasEv)sweep.push_back(p[i]);
 practiceKind=4;anaTab=1;
 if(sweep.empty()){openingCheck();return;}
 afterSweep=4;int f=sweep.front();sweep.pop_front();visit(f,true);quizMsg=3;
}
void pictureStart(){ // show a position, list the next four moves, then hide the pieces and ask for the best move
 auto p=pathTo(cur);int from,to;
 if(p.size()>=4){to=cur;from=p.size()==4?0:p[p.size()-5];}
 else{auto m=mainline();auto it=find(m.begin(),m.end(),cur);if(m.end()-it<5){practiceKind=5;quizMsg=4;return;}from=cur;to=*(it+4);}
 pictureFrom=from;pictureTo=to;pictureStage=1;blind=false;quiz=false;visit(from);practiceKind=5;anaTab=1;
}
void pictureReveal(){pictureStage=2;visit(pictureTo);blind=true;quiz=true;practiceKind=5;anaTab=1;}
void practiceAfterSweep(){int k=afterSweep;afterSweep=0;if(k==4)openingCheck();else if(k==2)practiceMistakes();}
