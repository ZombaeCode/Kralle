#pragma once
HWND win;
unique_ptr<G::Bitmap> portrait;
Worker worker;
State st,previous;
int game=0,mode=0,serial=0,n=8,sel=-1,drag=-1,rightFrom=-1,focusSq=-1,mx=0,my=0,hover=-1;
int retries=0;int activeTime=0;W matchTime;
int volume=60,timeMode=0,inc=0,voice=0,menu=0,eval=0,step=0;
// Time controls in seconds: main time, increment per move, byoyomi period (shogi). Custom is the last entry.
struct TC{int base,inc,byo;};
const TC presets[]={{0,0,0},{5,0,0},{10,0,0},{15,0,0},{20,0,0},{30,0,0},{60,0,0},{60,1,0},{120,1,0},{180,0,0},{180,2,0},{300,3,0},{600,0,0},{600,5,0},{900,10,0},{1800,20,0},{3600,30,0},{300,0,30},{0,0,10},{0,0,0}};
enum{TM_UNLIMITED=0,TM_5S=1,TM_1_0=6,TM_1_1=7,TM_3_2=10,TM_BYO=17,TM_BYO10=18,TM_CUSTOM=19,TM_COUNT=20};
int customSec=600,customInc=5,customByo=0,handicap=0;
int timeCat(int m){return m==0?0:m<=8?1:m<=11?2:m<=14?3:m<=16?4:m<=18?5:6;} // unlimited, bullet, blitz, rapid, classical, byoyomi, custom
TC tcOf(int m){return m==TM_CUSTOM?TC{max(customSec,customByo?0:5),customInc,customByo}:presets[clamp(m,0,TM_COUNT-1)];}
bool pending=true,failed=false,rot=false,mute=false,motion=true,meme=false,quiet=false,hints=true,flag=false;
long long stamp=0,leftMs[2]{},animAt=0,lastTalk=0,period=0;
VS lines;
S root,offer,expected;int offerVoice=-1;
struct Node{Turn m;int parent=0;vector<int> kids;S captured;State snap;bool has=false,hasEv=false;long long clk[2]{};int ev=0,evDepth=0,pref=-1;}; // pref: the branch last followed from here // ev: engine score from the first player's side
int linesAt=-1;S linesFen; // the position the current suggestions belong to
void reloadEditor();
long long fxAt=0;int fxSq=-1,fxFrom=-1; // last capture, for the chainsaw trail
bool editing=false,edApplied=false,quiz=false;int edErr=0,quizMsg=0,hintLevel=0; // board setup and best-move practice
// Practice judging: an unexpected move is played and scored by the engine before it is accepted or refused.
int judgeAt=-1,judgeBest=0,judgeMover=0,practiceKind=0,guessOk=0,guessTried=0,pictureStage=0,pictureFrom=-1,pictureTo=-1,anaTab=0;vector<int> guessLine;
bool refining=false;int judgeLoss=0,afterSweep=0,judgeSerial=-1;S judgeMove;void visit(int,bool);void practiceAfterSweep();
void moveEvent(int kind,int square,char taken,int jumps); // effects, sound and vibration for a finished move (venom.h)
struct MoveFxEvent{int game=0,kind=0,from=-1,to=-1,jumps=0,intensity=1,variant=0;char attacker='.',captured='.';bool promoted=false,wasPromoted=false;vector<int> path;}; // one confirmed move: all an effect needs
void playEvent(const MoveFxEvent&);void clearFx();int effectIntensity();
int view=-1,histTop=-1,width=4,passes=0;bool resultShut=false;deque<int> sweep; // view: earlier position shown read-only during live play
vector<Node> tree(1);int cur=0;
struct Mark{int a,b;C c;S fen;};
vector<Mark> marks;
deque<pair<int,int>> queueMoves;
vector<int> choice,route;
int nextOf(int i){auto&n=tree[i];return n.kids.empty()?-1:n.pref>=0&&find(n.kids.begin(),n.kids.end(),n.pref)!=n.kids.end()?n.pref:n.kids[0];}
void follow(int i){for(int k=i;k>0;k=tree[k].parent)tree[tree[k].parent].pref=k;} // remember the branch that leads here
struct Undo{bool on=false,fromEditor=false;vector<Node> nodes;int at=0,mode=2;S fen;State pos;} undoSetup; // the analysis to restore if a new position is refused
void keepForUndo(bool fromEditor);
vector<int> pathTo(int i){vector<int>v;while(i){v.push_back(i);i=tree[i].parent;}reverse(v.begin(),v.end());return v;}
bool sceneDirty=true,boardDirty=true;
void paint(){sceneDirty=boardDirty=true;if(win)InvalidateRect(win,nullptr,FALSE);}
void repaintBoard(){boardDirty=true;if(win)InvalidateRect(win,nullptr,FALSE);}
int linePage=0,branchPage=0;
long long surgeAt=0;int surgeType=0;
void surge(int kind,int square=-1){surgeType=kind;surgeAt=now();fxSq=square;fxAt=surgeAt;}

int seatAI=1;
int localMid=-1,localAI[2]={0,0},localRev=0;long long localEndAt=0;bool aiRun=false;Answer paced;bool pacedOn=false;long long pacedAt=0,lastAIMove=0;int aiPace=450; // a tournament game played on this board; per side 0 a person, 1-5 an AI level
bool bot(){return (mode==0&&st.stm==seatAI&&localMid<0)||(localMid>=0&&localAI[st.stm]>0);}
// Kralle Link (net.h): a digital match shown here. netSide is this computer's side, -1 when only watching.
int netMid=-1,netSide=-1;bool netApplying=false;void netSend(const S&);
extern bool premoves;
// Practice guidance: the move being studied, Kralle's answer to a refused move or to an exercise move, the exercise side.
int guessLoss=-1;S guessBestLabel; // a guess Kralle measured: how much weaker (-1 not measured) than which move
extern int lessonAt;extern bool lessonDone[];int studyNode=-1,exSide=-1,guessGood=0;bool exDone=false;S judgeReply,replyLabel;vector<int> suggestedVals;
long long forcedAt=0; // a shogi move that had to promote: a short notice says why
int pickSeat=-1,queueSide=-1,offSide=-1; // offSide: Two Players on one mouse or keyboard, the side choosing a premove while the other is to move
 // pickSeat: the controller seat giving the current input in Two Players (-1 mouse or keyboard)
int premoveSide(){ // the side that may queue premoves right now, or -1
 if(mode==0&&st.stm==seatAI)return 1-seatAI;
 if(netMid>=0)return netSide>=0&&st.stm!=netSide?netSide:-1;
 if(mode==1&&pickSeat>=0&&pickSeat<2&&st.stm!=pickSeat)return pickSeat;
 if(mode==1&&pickSeat<0&&offSide>=0&&offSide!=st.stm&&netMid<0&&premoves)return offSide;
 return -1;}
int owner(char p){return p=='.'?-1:islower(p)?1:0;}
// Two Players on a shared mouse or keyboard: a press on the waiting side's piece starts that side's premove.
bool sharedPre(){return mode==1&&netMid<0&&pickSeat<0&&premoves&&!st.end&&!failed&&!(localMid>=0&&(localAI[0]||localAI[1]));}
int grabSide(int s){ // the side a press on square s acts for, or -1
 if(s<0||s>=81)return -1;int o=owner(st.board[s]);if(o<0)return -1;int ps=premoveSide();
 if(ps>=0)return o==ps?o:-1;
 return o==st.stm||(sharedPre()&&sel<0)?o:-1;}
#include "session.h"
W secs(int s){return s<60?to_wstring(s)+L"″":s%60?to_wstring(s/60)+L"′"+to_wstring(s%60)+L"″":to_wstring(s/60);}
W timing(){if(!timeMode)return tr(21);TC c=tcOf(timeMode);W t=secs(c.base);if(c.inc||!c.byo)t+=L" + "+to_wstring(c.inc);if(c.byo)t+=L" + "+to_wstring(c.byo)+L"″ BYO";return t;}
void clocks(){
 if(game!=SHOGI&&tcOf(timeMode).byo)timeMode=TM_UNLIMITED; // byoyomi belongs to shogi
 TC c=tcOf(timeMode);activeTime=timeMode?1:0;matchTime=timing();
 leftMs[0]=leftMs[1]=c.base*1000LL;inc=c.inc*1000;period=c.byo*1000LL;stamp=0;flag=false;
 tree[0].clk[0]=leftMs[0];tree[0].clk[1]=leftMs[1];
}
void tick(){
 if(!stamp||st.end||!activeTime||mode==2||pending||failed)return;
 auto t=now();auto&ms=leftMs[st.stm];ms-=t-stamp;stamp=t;
 if(ms+period<=10000&&!warned[st.stm]){warned[st.stm]=true;sound(9);moveEvent(5,-1,'.',0);}
 if(netMid>=0){if(ms<-period)ms=-period;return;} // a digital match: only the host's clock can end it
 if(ms<=-period){st.end=st.dead[1-st.stm]?3:2-st.stm;ms=0;flag=true;stamp=0;wanted=++serial;choice.clear();queueMoves.clear();surge(4);sound(4);paint();}
}
W clockText(int i){
 if(!activeTime||mode==2)return L"∞";
 if(view>=0){long long m=max(0LL,tree[view].clk[i]);wchar_t t[48];swprintf(t,48,L"%02d:%02d.%d",int(m/60000),int(m/1000%60),int(m/100%10));return t;}
 long long m=flag&&i==st.stm?0:max(0LL,leftMs[i]+(leftMs[i]<=0?period:0));
 wchar_t t[48];swprintf(t,48,L"%02d:%02d.%d",int(m/60000),int(m/1000%60),int(m/100%10));return t;
}
int repCount(){ // how often the position on the board has stood there in this game (chess: board, side, castling, en passant)
 if(game!=CHESS)return 0;auto key=[](const S&f){auto v=split(f);S k;for(int i=0;i<4&&i<(int)v.size();i++)k+=v[i]+" ";return k;};S k=key(st.fen);int c=0;
 auto p=pathTo(cur);p.insert(p.begin(),0);for(int i:p)if(tree[i].has&&key(tree[i].snap.fen)==k)c++;return c;}
int halfMoves(const S&f){auto v=split(f);return v.size()>=5?atoi(v[4].c_str()):0;}
int drawProof(){
 if(game==TAL)return st.drawCause;
 if(game!=CHESS)return 0;
 return repCount()>=3?C_REP3:halfMoves(st.fen)>=100?C_RULE50:st.drawCause;
}
bool claimable(){return !st.end&&!pending&&mode!=2&&(netMid<0||st.stm==netSide)&&!(mode==0&&st.stm==seatAI)&&drawProof();}
int dropPremove(int index){ // remove one queued premove and every later one that needed it (a piece it would have brought); returns how many went
 if(index<0||index>=(int)queueMoves.size())return 0;std::set<int> filled{queueMoves[index].second};int gone=1;queueMoves.erase(queueMoves.begin()+index);
 for(int k=index;k<(int)queueMoves.size();){if(filled.count(queueMoves[k].first)){filled.insert(queueMoves[k].second);queueMoves.erase(queueMoves.begin()+k);gone++;}else k++;}
 return gone;}
bool cancelPremoveAt(int sq){ // a square that is a queued destination: the latest premove landing there goes
 for(int k=(int)queueMoves.size()-1;k>=0;k--)if(queueMoves[k].second==sq){dropPremove(k);return true;}return false;}
void cancel(){held.clear();sel=drag=-1;offSide=-1;route.clear();choice.clear();queueMoves.clear();paint();} // manual arrows belong to their position (fen), so they survive navigation
void clearMarks(const S& fen){marks.erase(remove_if(marks.begin(),marks.end(),[&](auto&k){return k.fen==fen;}),marks.end());}
void request(bool retry=false){
 if(!retry)retries=0;
 linePage=branchPage=0;width=sweep.empty()?4:1;passes=0;resultShut=false;
 linesAt=-1;pending=true;failed=false;stamp=0;lines.clear();suggested.clear();depth=0;eval=0;drag=sel=-1;choice.clear();route.clear();
 Request r;r.game=game;r.serial=++serial;r.root=root;r.bot=mode==0;r.engineSide=seatAI;r.analysis=mode==2;r.meme=meme;
 for(int i:pathTo(cur))r.moves.push_back(tree[i].m.id);
 r.budget=mode==2?1300:activeTime?int(clamp((leftMs[seatAI]+period)/30+inc/3,40LL,1500LL)):1050;
 {int lvl=localMid>=0?max(0,localAI[st.stm]-1):strength;if(localMid>=0){r.bot=localAI[st.stm]>0;r.engineSide=st.stm;r.meme=false;if(activeTime)r.budget=int(clamp((leftMs[st.stm]+period)/30+inc/3,40LL,1500LL));}
  if(!r.analysis&&lvl<4){r.level=lvl;r.skill=0;r.budget=min(r.budget,600);}} // five levels; 5 is full strength; 1-4 are graded players
 if(r.analysis&&sweep.empty())r.budget=judgeAt>=0?900:260; // first answer fast; deepen() keeps refining what is shown
 r.width=judgeAt>=0?1:width;if(r.analysis&&!sweep.empty())r.budget=450;
 worker.submit(r);paint();
}
void deepen(){ // refine the analysis already on screen: wider while every line stays worthwhile, then longer
 Request r;r.game=game;r.serial=++serial;r.root=root;r.analysis=true;r.deeper=true;
 for(int i:pathTo(cur))r.moves.push_back(tree[i].m.id);
 r.width=width;r.budget=passes<4?1500:4000;worker.submit(r);
}
void reset(int g,int m){
 pacedOn=false;localMid=-1;localAI[0]=localAI[1]=0; // a new board leaves a tournament game unplayed, never half-recorded
 game=g;mode=m;n=game==SHOGI?9:8;menu=0;seatAI=m==0?(nextSide==2?now()%2:1-nextSide):1;rot=(game==TAL)^(seatAI==0);if(voice>=19)voice=lastMenuLine;delayed=-1;reason=0;warned[0]=warned[1]=false;offerVoice=-1;

 sweep.clear();quiz=false;quizMsg=hintLevel=0;practiceKind=0;lessonAt=-1;judgeAt=-1;pictureStage=0;afterSweep=0;anaTab=0;st=Engines::initial(game);previous=st;tree.assign(1,Node{});marks.clear();clearFx();cur=0;view=-1;histTop=-1;root.clear();step=0;animAt=0;cancel();clocks();tree[0].snap=st;tree[0].has=true;
 surgeType=0;fxSq=-1;request();pending=false;nextSpeech=now()+4200;
}
void change(int g,int m){
 if(game==g&&mode==m)return;
 tick();park();view=-1;histTop=-1;int old=mode;auto&x=parked[g][m];
 int saveSide=nextSide;nextSide=0;reset(g,m);nextSide=saveSide;
 if(x.valid){
  st=x.pos;tree=x.nodes;cur=x.at;root=x.fen;seatAI=x.side;rot=x.flip;flag=x.timeout;reason=x.outcome;
  activeTime=x.time;leftMs[0]=x.ms[0];leftMs[1]=x.ms[1];period=x.byo;inc=x.bonus;matchTime=x.label;
  if(!st.end){request();pending=x.needs;stamp=cur&&mode!=2?now():0;}
  else{wanted=++serial;pending=false;}
 }
 if(old==2&&mode!=2){delayed=drawLine(0,19);readUntil=max(readUntil,now()+500);}
}
void visit(int i,bool keep=false){
 clearFx(); // effects belong to the move that made them, not to the position browsed to
 if(i<0||i>=(int)tree.size())return;if(mode!=2){tick();park();}
 if(!keep){quizMsg=0;judgeAt=-1;hintLevel=0;} // practice messages belong to the position they were given for
 follow(i);mode=2;view=-1;histTop=-1;cur=i;cancel();animAt=0;surgeType=0;fxSq=-1;reason=0;flag=false;step=0;request(); // a move's sound and effects belong to the node it was played to
 if(tree[i].has)st=tree[i].snap; // exact stored position shows at once; the engine refreshes it
}
int liveAt(){return view>=0?view:cur;}
void goTo(int i){ // a history entry was clicked
 if(i<0||i>=(int)tree.size())return;
 if(mode==2){visit(i);return;}
 cancel();view=(i==cur||!tree[i].has)?-1:i;histTop=-1;paint();
}
void stepHistory(int id){ // 30 first, 31 back, 32 forward, 33 last
 if(mode==2){
  if(id==30)visit(0);else if(id==31)visit(tree[cur].parent);
  else{int k=cur;while(nextOf(k)>=0){k=nextOf(k);if(id==32)break;}visit(k);}
  return;
 }
 int at=liveAt();auto p=pathTo(cur);
 if(id==30)goTo(0);else if(id==31)goTo(at?tree[at].parent:0);else if(id==33)goTo(cur);
 else{int nx=cur;if(at==0&&!p.empty())nx=p[0];else{auto it=find(p.begin(),p.end(),at);if(it!=p.end()&&it+1!=p.end())nx=*(it+1);}goTo(nx);}
}
extern bool reduced;
void playMove(int id){
 if(netMid>=0&&!netApplying){ // Kralle Link: the move goes to the host, which plays it back once it has checked it
  if(netSide>=0&&st.stm==netSide&&!pending&&!st.end&&id>=0&&id<(int)st.legal.size())netSend("MOVE "+to_string(netMid)+" "+to_string(pathTo(cur).size())+" "+st.legal[id].id);
  sel=-1;route.clear();choice.clear();paint();return;}
 if(!netApplying)tick();if(pending||st.end||failed||id<0||id>=(int)st.legal.size())return;
 if(mode==2&&quiz&&judgeAt<0){ // practice: Kralle's top moves pass at once; anything else is played and judged by the engine
  if(suggested.empty()||linesAt!=cur||linesFen!=st.fen){quizMsg=3;sel=-1;route.clear();choice.clear();held.clear();paint();return;}
  if(find(suggested.begin(),suggested.end(),st.legal[id].id)==suggested.end()){
   judgeAt=cur;judgeBest=eval;judgeMover=st.stm;quizMsg=5;judgeMove=st.legal[id].id;
   if(game!=TAL){ // chess and shogi: one search from this position compares the move with the best one at the same depth
    Request r;r.game=game;r.serial=++serial;judgeSerial=r.serial;r.root=root;r.analysis=true;r.deeper=true;for(int i:pathTo(cur))r.moves.push_back(tree[i].m.id);
    r.width=2;r.budget=900;r.searchmoves={judgeMove,suggested.front()};worker.submit(r);sel=-1;route.clear();choice.clear();paint();return;}
  }
  else{quizMsg=1;hintLevel=0;}
 }else if(mode==2&&judgeAt>=0)return; // one judgement at a time
 if(mode==2&&practiceKind==3&&!guessLine.empty()){ // guess the move: compare with the game that was loaded
  auto it=find(guessLine.begin(),guessLine.end(),cur);
  if(it!=guessLine.end()&&it+1!=guessLine.end()){int nx=*(it+1);guessTried++;
   if(tree[nx].m.id==st.legal[id].id){guessOk++;quizMsg=7;}
   else{ // another move: compared with Kralle's view of this position, when it is ready, not with the game alone
    bool known=linesAt==cur&&linesFen==st.fen&&!suggested.empty()&&suggestedVals.size()==suggested.size();int mine=INT_MIN,best=INT_MIN;
    if(known)for(size_t i=0;i<suggested.size();i++){best=max(best,suggestedVals[i]);if(suggested[i]==st.legal[id].id)mine=suggestedVals[i];}
    // the margin is per game: scores are not comparable across engines (chess and shogi in pawns, checkers in men, all x100)
    const int margin=game==CHESS?35:game==SHOGI?60:20,clear=game==CHESS?400:game==SHOGI?800:250,still=game==CHESS?300:game==SHOGI?600:200;
    bool good=known&&mine!=INT_MIN&&(mine>=best-margin||(best>=clear&&mine>=still)||(best>=90000&&mine>=90000)); // close, still clearly winning, or still mating
    guessLoss=known&&mine!=INT_MIN?best-mine:-1;guessBestLabel.clear();
    if(known){int bi=int(max_element(suggestedVals.begin(),suggestedVals.end())-suggestedVals.begin());int k=st.find(suggested[bi]);if(k>=0)guessBestLabel=st.legal[k].label;}
    if(good){guessGood++;quizMsg=10;sound(3);}else{quizMsg=8;sound(8);}visit(nx,true);return;}}
 }
 Turn m=st.legal[id];previous=st;
 if(activeTime&&mode!=2&&!netApplying){auto&ms=leftMs[st.stm];ms=max(ms,0LL)+inc;}
 int next=-1;for(int k:tree[cur].kids)if(tree[k].m.id==m.id)next=k;
 if(next<0){
  S taken=tree[cur].captured;
  if(game==CHESS){char c=st.board[m.b];if(c!='.')taken+=c;
   else if(toupper(st.board[m.a])=='P'&&m.a%8!=m.b%8)taken+=st.stm?'P':'p';}
  if(game==TAL)for(char c:m.id)if(c=='x')taken+=st.stm?'P':'p';
  next=(int)tree.size();tree[cur].kids.push_back(next);tree.push_back({m,cur,{},taken});
 }
 cur=next;histTop=-1;follow(cur);
 for(int s:{0,1})tree[cur].clk[s]=mode!=2?leftMs[s]:tree[tree[cur].parent].clk[s];
 preview(m);step=1;request();animAt=animMs&&!reduced&&view<0?now():0;stamp=mode==2?0:now();
}
bool matching(const Turn&m){
 if(m.a!=sel)return false;
 return route.empty()||(m.via.size()>route.size()&&equal(route.begin(),route.end(),m.via.begin()));
}
int landing(const Turn&m){return game==TAL?m.via[route.size()]:m.b;}
#include "guide.h"
void pick(int i){
 dropReason=0;
 sweep.clear();
 if(view>=0){view=-1;paint();return;} // a board click while viewing history returns to the live game
 if(localMid>=0&&((localAI[0]&&localAI[1])||(!pending&&localAI[st.stm])))return; // an AI side's pieces are not the mouse's
 if(pending){if(i>=0&&held.size()<24&&(premoves||premoveSide()<0))held.push_back(i);return;} // clicks in the opponent's turn are premoves: kept only when premoves are on
 if(failed||st.end||!choice.empty())return;
 if(i<0){cancel();return;}
 if(sel<0&&i<81&&sharedPre()&&premoveSide()<0&&owner(st.board[i])==1-st.stm)offSide=1-st.stm; // the waiting player's own piece: their premove
 if(sel<0&&i<81&&sharedPre()&&premoveSide()<0&&queueSide==1-st.stm&&any_of(queueMoves.begin(),queueMoves.end(),[&](auto q){return q.second==i;}))offSide=queueSide; // a square a premove lands on: continue from it
 if(int ps=premoveSide();ps>=0){ // the other side is to move: a premove, played the instant it becomes legal
  auto from=[&](int s){return any_of(queueMoves.begin(),queueMoves.end(),[&](auto a){return a.first==s;});};
  if(sel<0){if(i>=81||owner(st.board[i])==ps||any_of(queueMoves.begin(),queueMoves.end(),[&](auto a){return a.second==i;}))sel=i;else offSide=-1;}
  else if(i==sel){sel=-1;offSide=-1;} // the same piece again: nothing queued
  else if(i<81&&sel<81&&owner(st.board[i])==ps&&!from(i))sel=i; // another of the waiting side's pieces
  else{auto same=find(queueMoves.begin(),queueMoves.end(),pair<int,int>(sel,i));
   if(same!=queueMoves.end()&&queueSide==ps)dropPremove(int(same-queueMoves.begin())); // the same premove again takes it back
   else if(premoves&&i<81&&queueMoves.size()<12){if(queueSide!=ps)queueMoves.clear();queueMoves.emplace_back(sel,i);queueSide=ps;}sel=-1;offSide=-1;}
 }else if(netMid>=0&&netSide<0){return; // only watching
 }else if(false){
 }else{
  for(int j=0;j<(int)st.legal.size();j++){
   auto&m=st.legal[j];if(matching(m)&&landing(m)==i)choice.push_back(j);
  }
  if(!choice.empty()){
   if(game==TAL&&st.legal[choice[0]].via.size()>route.size()+1){route.push_back(i);choice.clear();}
   else if(choice.size()==1){auto&m=st.legal[choice.front()];if(game==SHOGI&&m.a<81&&m.id.back()=='+'&&!st.promoted[m.a])forcedAt=now();playMove(choice.front());}
  }else{if(learning()&&(dropReason=explainDrop(sel,i))){paint();return;}route.clear();sel=sel==i?-1:i;if(i<81&&owner(st.board[i])!=st.stm)sel=-1;}
 }paint();
}
void react(){
 if(!cur||mode!=0)return;
 int k=-1;auto&m=tree[cur].m;
 if(game==CHESS){
  if(st.end==2-seatAI&&st.check&&st.legal.empty())k=28;
  else if(!st.end&&!bot()&&any_of(st.legal.begin(),st.legal.end(),[](auto&m){return m.label.find('#')!=S::npos;}))k=27;
  else if(!st.end&&bot()&&offerVoice>=0&&m.id==expected&&m.b==tree[tree[cur].parent].m.b){
   bool retake=any_of(st.legal.begin(),st.legal.end(),[&](auto&t){return t.b==m.b;});if(!retake)k=offerVoice;
  }
  if(k<0&&st.check&&!st.end)k=drawLine(19,bot()?3:2);
 }else if(!st.end&&cur%(2+frequency)==0)k=game==TAL?drawLine(38,2):drawLine(29,9);
 if(k>=0)say(k,k<=28);
}
// Judges a practice move the engine did not list first. Accepted when it keeps the evaluation within 0.4 of
// Kralle's best, keeps a clearly winning position winning, or also mates. Returns true when it was refused.
bool judged(int after){
 int sign=judgeMover?-1:1,best=judgeBest*sign,mine=after*sign,back=judgeAt;judgeLoss=max(0,best-mine);judgeAt=-1;
 bool ok=mine>=best-40||(best>=400&&mine>=300)||(best>=29000&&mine>=29000);
 if(ok){quizMsg=6;hintLevel=0;sound(3);return false;}
 quizMsg=2;sound(9);visit(back,true);return true;
}
void accept(Answer a){ if(a.serial!=serial)return;
 if(judgeSerial>=0&&a.serial==judgeSerial){ // the comparison for a practice move (chess and shogi)
  judgeSerial=-1;int vc=INT_MIN,vb=INT_MIN;
  if(a.phase>0)for(size_t i=0;i<a.candidates.size()&&i<a.values.size();i++){if(a.candidates[i]==judgeMove)vc=a.values[i];else vb=max(vb,a.values[i]);}
  if(judgeAt!=cur||vc==INT_MIN){judgeAt=-1;quizMsg=3;request();return;}
  if(vb==INT_MIN)vb=vc;judgeAt=-1;judgeLoss=clamp(vb-vc,0,9999);judgeReply.clear();
  for(size_t i=0;i<a.candidates.size()&&i<a.replies.size();i++)if(a.candidates[i]==judgeMove)judgeReply=a.replies[i];
  bool ok=vc>=vb-35||(vb>=400&&vc>=300)||(vb>=90000&&vc>=90000); // as good, still clearly winning, or also mating
  if(ok){bool q=quiz;quiz=false;int k=st.find(judgeMove);if(k>=0)playMove(k);quiz=q;quizMsg=6;hintLevel=0;sound(3);}
  else{quizMsg=2;sound(9);sel=-1;route.clear();choice.clear();held.clear();} // the position and its suggestions stay
  paint();return;
 }
 if(a.phase<0&&edApplied){edApplied=false;bool fromEditor=undoSetup.fromEditor; // the engine refused a new position: put the old analysis back
  if(undoSetup.on){mode=undoSetup.mode;tree=std::move(undoSetup.nodes);cur=undoSetup.at;root=undoSetup.fen;st=undoSetup.pos;undoSetup=Undo{};}
  pending=failed=false;request();if(!fromEditor)reloadEditor();editing=true;edErr=5;paint();return;}
 if(a.phase<0){if(!retries++){auto clock=stamp;request(true);stamp=clock;return;}pending=false;failed=true;stamp=0;paint();return;}
 if(a.phase==0){
  st=std::move(a.st);tree[cur].snap=st;tree[cur].has=true;pending=false;if(edApplied){edApplied=false;undoSetup=Undo{};}if(!cur||mode==2||st.end)stamp=0;else if(!stamp)stamp=now();
  if(mode==2&&practiceKind>=6&&quiz&&!cur)exSide=st.stm; // the side the exercise is played for
  if(mode==2&&practiceKind>=6&&quiz&&st.end){exDone=true;if(lessonAt>=0&&exSide>=0&&st.end==1+exSide)lessonDone[lessonAt]=true;} // a lesson counts only when the player won it
  if(st.end){cancel();animAt=0;delayed=-1;auto&nd=tree[cur];nd.hasEv=true;nd.evDepth=0;nd.ev=st.end==1?30000:st.end==2?-30000:0; // the game result itself, not an estimate
   if(judgeAt>=0&&tree[cur].parent==judgeAt&&judged(nd.ev))return;
   if(mode==2&&!sweep.empty()){int nx=sweep.front();sweep.pop_front();visit(nx,true);return;}
   if(mode==2&&afterSweep){practiceAfterSweep();return;}}
  if(step){
   auto&m=tree[cur].m;step=0;
   sound(st.end?4:st.check?2:m.label.find('x')!=S::npos?1:m.label.find("O-O")==0?5:m.id[1]=='@'?6:game!=TAL&&m.id.size()>4?3:game==TAL?7:0);
   bool capture=cur&&(tree[cur].captured.size()>tree[tree[cur].parent].captured.size()||m.label.find('x')!=S::npos||previous.board[m.b]!='.');
   bool promotion=game!=TAL?m.id.size()>4:(tolower(previous.board[m.a])=='p'&&tolower(st.board[m.b])=='k');
   if(st.end)surge(4,m.b);else if(st.check)surge(3,m.b);else if(promotion)surge(2,m.b);else if(capture)surge(1,m.b);
   {MoveFxEvent e;e.game=game;e.kind=st.end?4:st.check?3:promotion?2:capture?1:0;e.from=m.a;e.to=game==TAL&&!m.via.empty()?m.via.back():m.b; // built once, here, for every mode
    int par=tree[cur].parent;e.jumps=(int)count(m.id.begin(),m.id.end(),'x');
    e.captured=!capture&&!e.jumps?'.':tree[cur].captured.size()>tree[par].captured.size()?tree[cur].captured.back():m.b<81?previous.board[m.b]:'.';
    e.attacker=m.a<81?previous.board[m.a]:m.id.empty()?'.':m.id[0];e.wasPromoted=m.a<81&&previous.promoted[m.a];e.promoted=promotion;
    e.path=m.via;e.intensity=effectIntensity();e.variant=(int)pathTo(cur).size();playEvent(e);}
   react();
  }
  if(!premoves)queueMoves.clear();
  if(game==CHESS&&!st.end&&mode!=2&&netMid<0){int rep=repCount(),hm=halfMoves(st.fen); // FIDE 9.6: fivefold repetition and 75 moves end the game by themselves
   if(rep>=5||hm>=150){st.end=3;st.cause=rep>=5?102:103;tree[cur].snap=st;stamp=0;cancel();sound(4);}}
  if(mode==0)queueSide=1-seatAI;
  if((mode==0||localMid>=0)&&bot()&&game==TAL&&st.claim&&!st.end){ // an AI claims an available checkers draw, in tournament games too
   st.end=3;st.cause=st.drawCause;stamp=0;tree[cur].snap=st;wanted=++serial;cancel();sound(4);}
  if(offSide==st.stm)offSide=-1; // that side's turn now: its selection becomes an ordinary move
  if(!st.end&&!queueMoves.empty()&&st.stm==queueSide&&premoveSide()<0&&mode!=2){
   auto [x,y]=queueMoves.front();queueMoves.pop_front();int id=-1;
   for(int j=0;j<(int)st.legal.size();j++){auto&m=st.legal[j];if(m.a==x&&m.b==y){id=j;if(game==TAL||m.id.size()==4||m.id.back()=='q')break;}}
   if(id>=0)playMove(id);else queueMoves.clear();
  }
  while(!pending&&!held.empty()){int i=held.front();held.pop_front();pick(i);}
 }else if(mode==2){
  eval=a.score;lines=a.pv;depth=a.depth;suggested=a.candidates;suggestedVals=a.values;linesAt=cur;linesFen=st.fen;
  auto&nd=tree[cur];if(a.depth>=nd.evDepth||!nd.hasEv){nd.ev=a.score;nd.evDepth=a.depth; /* think() already reports from the first player's side */nd.hasEv=true;}
  if(judgeAt>=0&&tree[cur].parent==judgeAt&&judged(a.score))return;
  if(!sweep.empty()){int nx=sweep.front();sweep.pop_front();visit(nx,true);return;} // reviewing a whole game: one line each
  if(afterSweep){practiceAfterSweep();return;}
  if(quiz&&practiceKind>=6&&exSide>=0&&st.stm!=exSide&&!st.end&&judgeAt<0&&!a.candidates.empty()){ // the exercise's opponent: Kralle's best reply
   int k=st.find(a.candidates.front());if(k>=0){replyLabel=st.legal[k].label;bool q=quiz;int msg=quizMsg;quiz=false;playMove(k);quiz=q;quizMsg=msg;paint();return;}}
  refining=false;
  if(width>1&&game!=TAL&&(int)a.candidates.size()>=width&&width<(int)st.legal.size()){width*=2;passes++;deepen();refining=true;}
  else if(width>1&&passes<4){passes=4;deepen();refining=true;}
  paint();
 }
 else if(bot()&&!st.end&&netMid<0){
  extern bool localAuto,aiHeld;if(localMid>=0&&localAuto&&!aiRun){aiHeld=true;tick();stamp=0;paint();return;} // paused: this move waits
  if(localMid>=0&&localAI[0]&&localAI[1]){long long due=lastAIMove+aiPace;if(now()<due){paced=std::move(a);pacedAt=due;pacedOn=true;return;}lastAIMove=now();} // two AIs move at a pace people can follow
  int id=st.find(a.best);if(id<0){failed=true;return;}
  offerVoice=-1;
  if(game==CHESS&&!a.pv.empty()&&st.legal.size()>1){
   auto v=split(a.pv[0]);auto&m=st.legal[id];int i=int(S("prnbq").find(tolower(st.board[m.a])));
   if(i>=0&&st.board[m.b]=='.'&&v.size()>2&&v[1]==m.id&&v[2].size()>=4&&sq(v[2],8,2)==m.b){offerVoice=22+i;expected=v[2];}
  }
  playMove(id);
 }paint();
}
void drain(){deque<Answer> items;{lock_guard<mutex> lock(worker.guard);swap(items,worker.results);}for(auto&a:items)accept(std::move(a));}
