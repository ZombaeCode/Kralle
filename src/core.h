#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <windowsx.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <map>
#include <set>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>
#include <memory>
#include <cmath>
#include <random>
#include "board.h"
#include "search.h"
#include "eval.h"
#include "nnue.h"
#include "egdb.h"
using namespace std;
using S=string; using W=wstring; using VS=vector<S>;
long long now(){return GetTickCount64();}
atomic<int> wanted{0};thread_local int active=0;
bool obsolete(){return active&&active!=wanted.load();}
u32 engine_now_ms(){if(obsolete())search_stop=true;return (u32)now();}
W wide(S s){W w(s.size(),0);w.resize(MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),(int)w.size()));return w;}
VS split(S s,char ch=' '){VS v;istringstream in(s);while(getline(in,s,ch))if(s.size())v.push_back(s);return v;}
S fileData(S path){ifstream f(path,ios::binary); return S(istreambuf_iterator<char>(f),{});}
void require(bool ok){if(!ok)throw runtime_error("validation");}
#ifdef PROBE_BUILD
void requireAt(bool ok,int line){if(!ok)throw runtime_error("validation at line "+to_string(line));} // tests: which check failed
#define require(x) requireAt((x),__LINE__)
#endif
enum {CHESS,TAL,SHOGI};
struct Turn {S id,label; int a=-1,b=-1; vector<int> via;};
struct State {
 S board=S(81,'.'),hand,fen; bool promoted[81]={},check=false,dead[2]={},claim=false;
 S proof;int drawCause=0;int stm=0,end=0,cause=0; // 1 first wins, 2 second wins, 3 draw
 vector<Turn> legal;
 int find(S id)const{for(int i=0;i<(int)legal.size();++i)if(legal[i].id==id)return i;return -1;}
};
struct Request{
 int game=0,serial=0,budget=800,engineSide=1,skill=20,level=4;unsigned seed=0; // level 0-3: a graded player, 4: full strength; seed: tests make the choice repeatable
 VS moves,searchmoves; S root; bool bot=false,analysis=false,meme=false,deeper=false;int width=4; // deeper: refine an analysis already shown; searchmoves: compare only these
 S position()const{S s="position "+(root.empty()?"startpos":"fen "+root)+" moves";for(auto&m:moves)s+=" "+m;return s;}
};
struct Answer{int serial=0,phase=0,score=0;State st;S best;VS pv;vector<S> candidates;vector<int> values;VS replies;int depth=0;}; // replies: the engine's answer to each candidate, when it has one // values: side-to-move scores of the candidates, mates as ±(100000-plies)
struct Pipe {
 HANDLE proc=nullptr,out=nullptr,in=nullptr,job=nullptr;
 S buffer;
 // A reader thread blocks on the pipe and wakes the waiting side the moment a reply arrives: no polling, no timer granularity.
 thread reader;mutex mu;condition_variable cv;S incoming;bool eof=false;
 void close(){
  if(job)CloseHandle(job);
  if(proc){if(WaitForSingleObject(proc,250)==WAIT_TIMEOUT)TerminateProcess(proc,1);CloseHandle(proc);}
  if(reader.joinable())reader.join(); // the engine has exited, so its end of the pipe is closed and the read returns
  if(out)CloseHandle(out);if(in)CloseHandle(in);
  job=proc=in=out=nullptr;buffer.clear();incoming.clear();eof=false;
 }
 ~Pipe(){close();}
 void send(S s){s+="\n";DWORD n; require(WriteFile(in,s.data(),(DWORD)s.size(),&n,nullptr)&&n==s.size());}
 S until(S prefix,VS*lines=nullptr){
  auto limit=now()+6000;bool interrupted=false;
  while(now()<limit){if(lines&&!interrupted&&obsolete()){send("stop");interrupted=true;}
   auto e=buffer.find('\n');
   if(e!=S::npos){S line=buffer.substr(0,e);buffer.erase(0,e+1);if(line.size()&&line.back()=='\r')line.pop_back();
    if(line.rfind(prefix,0)==0)return line;if(lines&&line.find(" pv ")!=S::npos)lines->push_back(line);continue;}
   unique_lock<mutex> l(mu);
   if(incoming.empty()&&!eof){long long left=limit-now();if(left<=0)break;cv.wait_for(l,chrono::milliseconds(lines&&!interrupted?min(left,20LL):left));} // a search being shown also checks for a newer request
   if(!incoming.empty()){buffer+=incoming;incoming.clear();continue;}
   if(eof)throw runtime_error("engine closed");
  }throw runtime_error("timeout");
 }
 void start(const wchar_t*exe){
  if(proc)return;
  SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};HANDLE rd=nullptr,wr=nullptr;
  job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{};
  l.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  require(SetInformationJobObject(job,JobObjectExtendedLimitInformation,&l,sizeof l));
  require(CreatePipe(&out,&wr,&sa,0));require(CreatePipe(&rd,&in,&sa,0));
  SetHandleInformation(out,HANDLE_FLAG_INHERIT,0);SetHandleInformation(in,HANDLE_FLAG_INHERIT,0);
  STARTUPINFOW si{};si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;si.hStdOutput=si.hStdError=wr;si.hStdInput=rd;
  PROCESS_INFORMATION pi{};
  BOOL ok=CreateProcessW(exe,nullptr,nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,nullptr,&si,&pi);
  CloseHandle(wr);CloseHandle(rd);require(ok);proc=pi.hProcess;
  if(!AssignProcessToJobObject(job,proc)){TerminateProcess(proc,1);CloseHandle(pi.hThread);throw runtime_error("job");}
  eof=false;incoming.clear();reader=thread([this]{char b[8192];for(;;){DWORD n=0;if(!ReadFile(out,b,sizeof b,&n,nullptr)||!n){lock_guard<mutex> l(mu);eof=true;cv.notify_all();return;}{lock_guard<mutex> l(mu);incoming.append(b,n);}cv.notify_all();}});
  ResumeThread(pi.hThread);CloseHandle(pi.hThread);send("uci");until("uciok");send("setoption name Hash value 16");
  SetProcessWorkingSetSize(proc,(SIZE_T)-1,(SIZE_T)-1); // start-up tables touched once leave RAM; pages a search needs come back on demand (4 GB machines)
 }
};
int sq(S m,int n,int k=0){return (n-(m[k+1]-'0'))*n+m[k]-'a';}
int cell(int p){return row_of(p)*8+col_of(p);}
int handId(char c){return 81+int(S("PLNSGBR").find(toupper(c)));}
S moveName(Position p,Move m){
 Move list[MAX_MOVES];Path paths[MAX_MOVES];int n=p.gen_moves(list,paths);
 for(int i=0;i<n;i++)if(m==list[i]){char s[100];move_to_text(m,paths+i,s,sizeof s);return s;}return "";
}
S talpv;
void reportTal(const SearchReport&r){char s[512];pv_to_text(r,s,sizeof s);talpv=s;}
struct Engines{
 Pipe rules,chess;
 vector<u8> mem,cache,hash;S db,net;TT tt;Position p{};vector<u64>keys;int reversible=0,last=-1;
 void init(){
  static once_flag talOnce;call_once(talOnce,[]{board_init();});egdb_index_init();hash.resize(16<<20);tt.init(hash.data(),hash.size());search_init(&tt);
  db=fileData("egdb.bin");net=fileData("nnue.bin");require(db.size()==1666357&&net.size()==618684);
  cache.resize(2<<20);require(egdb_open((u8*)db.data(),db.size(),cache.data(),cache.size()));search_use_egdb=true;
  mem.resize(nnue_bytes((u8*)net.data(),net.size())+64);
  require(nnue_load((u8*)net.data(),net.size(),mem.data()));eval_use_nnue=true;
 }
 State checkers(const Request&r){
  State s;keys.clear();reversible=0;
  if(r.root.empty())p.set_start();else require(p.set_fen(r.root.c_str()));
  for(auto&id:r.moves){Move m;require(parse_move(p,id.c_str(),&m));keys.push_back(p.key);reversible=p.make(m)?0:reversible+1;}
  s.stm=p.stm;char fen[300];p.to_fen(fen,sizeof fen);s.fen=fen;
  for(int i=0;i<32;i++)for(int c:{0,1})if(p.pieces[c]&sqbit(i))s.board[cell(i)]=(p.kings&sqbit(i))?"Kk"[c]:"Pp"[c];
  Move list[MAX_MOVES];Path path[MAX_MOVES];int n=p.gen_moves(list,path);
  for(int i=0;i<n;i++){char t[100];move_to_text(list[i],path+i,t,sizeof t);
   Turn a{t,t,cell(list[i].from),cell(list[i].to)};for(int j=0;j<path[i].n;j++)a.via.push_back(cell(path[i].sq[j]));s.legal.push_back(a);}
  if(!n)s.end=2-s.stm;
  else if(reversible>=80){s.claim=true;s.drawCause=7;} // WCDF 1.32.2, forty quiet king moves EACH
  else if(reversible>=7)for(int j=0;j<n;j++){Position next=p;next.make(list[j]);
   if(count(keys.begin(),keys.end(),next.key)>=2){s.claim=true;s.drawCause=6;s.proof=s.legal[j].id;break;}}
  return s;
 }
 State state(const Request&r){
  if(r.game==TAL)return checkers(r);
  rules.start(L".\\Fairy.exe");
  if(last!=r.game){rules.send(S("setoption name UCI_Variant value ")+(r.game?"shogi":"chess"));last=r.game;}
  if(!r.root.empty()){rules.send("validate "+r.root);require(rules.until("valid ")=="valid 1");}
  rules.send(r.position());rules.send("state");return decode(r,rules.until("state "));
 }
 // FIDE 5.2.2 / 6.9: a chess position with only kings and pawns, every pawn blocked by a pawn, no pawn capture available,
 // and neither king able to reach a capturable pawn, can never contain a check, so neither side can mate. Conservative:
 // anything it is unsure about counts as alive.
 static bool frozenPawns(const State&s){
  auto at=[&](int r,int c)->char{return r<0||r>7||c<0||c>7?'#':s.board[r*8+c];};
  int king[2]={-1,-1};
  for(int i=0;i<64;i++){char p=s.board[i];if(p=='.')continue;if(p=='K')king[0]=i;else if(p=='k')king[1]=i;else if(p!='P'&&p!='p')return false;
   if(p=='P'||p=='p'){int r=i/8,c=i%8,d=p=='P'?-1:1;char a=at(r+d,c);if(a!='P'&&a!='p')return false;
    for(int e:{-1,1}){char x=at(r+d,c+e);if(x!='.'&&x!='#'&&bool(isupper((unsigned char)x))!=(p=='P'))return false;}}}
  if(king[0]<0||king[1]<0)return false;
  for(int side=0;side<2;side++){char own=side?'p':'P',foe=side?'P':'p';int fd=side?1:-1; // row offset from a square to the foe pawns that attack it
   auto attacked=[&](int r,int c){for(int e:{-1,1})if(at(r+fd,c+e)==foe)return true;return false;};
   vector<bool> seen(64);vector<int> todo{king[side]};seen[king[side]]=true;
   while(!todo.empty()){int q=todo.back();todo.pop_back();int r=q/8,c=q%8;
    for(int dr=-1;dr<=1;dr++)for(int dc=-1;dc<=1;dc++){int rr=r+dr,cc=c+dc;if((!dr&&!dc)||rr<0||rr>7||cc<0||cc>7)continue;int j=rr*8+cc;if(seen[j])continue;
     char x=s.board[j];if(x==own||attacked(rr,cc))continue;if(x==foe)return false; // an undefended pawn could be taken
     seen[j]=true;todo.push_back(j);}}}
  return true;
 }
 static State decode(const Request&r,S line){
  size_t z=line.find('|');require(z!=S::npos);
  istringstream in(line.substr(6,z-6));State s;int result;in>>s.check>>result>>s.dead[0]>>s.dead[1];getline(in>>ws,s.fen);
  int n=r.game?9:8,i=0;auto parts=split(s.fen);s.stm=parts.at(1)=="b";
  bool plus=false,hand=false;
  for(char c:parts[0]){
   if(c=='['){hand=true;continue;}if(hand){if(isalpha(c))s.hand+=c;continue;}
   if(c=='/'){continue;}if(c=='+'){plus=true;continue;}if(isdigit(c)){i+=c-'0';continue;}
   s.board.at(i)=c;s.promoted[i++]=plus;plus=false;
  }require(i==n*n);
  if(!r.game&&frozenPawns(s))s.dead[0]=s.dead[1]=true; // dead position: drawn at once, and no win on time
  size_t marker=line.find('|',z+1);
  if(!r.game&&marker!=S::npos&&marker+1<line.size()){auto v=split(line.substr(marker+1),':');
   if(v.size()==2){s.proof=v[1];s.drawCause=v[0]=="50"?101:100;}}
  for(auto token:split(line.substr(z+1,marker-z-1))){
   auto m=split(token,':');S u=m.at(0);require(u.size()>=4);
   s.legal.push_back({u,m.at(1),u[1]=='@'?handId(u[0]):sq(u,n),sq(u,n,2)});
  }
  if(s.legal.empty())s.end=(s.check||r.game)?2-s.stm:3;
  else if(!r.game&&s.dead[0]&&s.dead[1])s.end=3;
  else if(result!=99999){
   if(!r.game&&result==0)s.claim=true; // FIDE 9.2 and 9.3: threefold repetition and fifty moves are claimed by a player, not automatic
   else{s.end=result==0?3:result>0?1+s.stm:2-s.stm;if(r.game==SHOGI&&result!=0)s.cause=105;}} // shogi: repetition with continuous check loses for the checking side
  if(!s.proof.empty()&&s.find(s.proof)<0){s.proof.clear();s.drawCause=0;}
  return s;
 }
 static State initial(int game){
  Request r;r.game=game;
  if(game!=TAL)return decode(r,game==CHESS?"state 0 99999 0 0 rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1| a2a3:a3 b2b3:b3 c2c3:c3 d2d3:d3 e2e3:e3 f2f3:f3 g2g3:g3 h2h3:h3 a2a4:a4 b2b4:b4 c2c4:c4 d2d4:d4 e2e4:e4 f2f4:f4 g2g4:g4 h2h4:h4 b1a3:Na3 b1c3:Nc3 g1f3:Nf3 g1h3:Nh3":"state 0 99999 0 0 lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] w - - 0 1| h2c2:R-7h h2d2:R-6h h2e2:R-5h h2f2:R-4h h2g2:R-3h h2i2:R-1h c1c2:S-7h c1d2:S-6h g1f2:S-4h g1g2:S-3h a3a4:P-9f b3b4:P-8f c3c4:P-7f d3d4:P-6f e3e4:P-5f f3f4:P-4f g3g4:P-3f h3h4:P-2f i3i4:P-1f a1a2:L-9h i1i2:L-1h d1c2:G-7h d1d2:G-6h d1e2:G6i-5h f1e2:G4i-5h f1f2:G-4h f1g2:G-3h e1d2:K-6h e1e2:K-5h e1f2:K-4h");
  State s;
  for(int i=0;i<32;i++)s.board[cell(i)]=i<12?'P':i>=20?'p':'.';
  for(int i=8;i<12;i++)for(int j:{i+4,i+5})if(j<16){
   auto u=to_string(i+1)+"-"+to_string(j+1);s.legal.push_back({u,u,cell(i),cell(j),{cell(j)}});
  }return s;
 }

 // levels 1-4 judge every move (or the best few) shallowly, then choose like a learner: usually a sensible move,
 // sometimes a weaker one, now and then one that ignores the position. Every choice is one of the legal moves.
 static bool graded(const Request&r,const State&s){return r.bot&&!r.analysis&&r.level<4&&s.legal.size()>1;}
 static S choose(const Request&r,const State&s,vector<pair<S,int>> scored){ // scored: move id and side-to-move score
  static const double wild[]={.07,.025,.008,0},temp[]={260,120,50,18}; // per level: chance of an unconsidered move; how far from the best it strays
  double scale=r.game==SHOGI?2:r.game==TAL?.8:1; // the engines' own score units differ
  mt19937 rng(r.seed?r.seed:unsigned(GetTickCount()^(r.serial*2654435761u)));uniform_real_distribution<double> u(0,1);
  scored.erase(remove_if(scored.begin(),scored.end(),[&](auto&x){return s.find(x.first)<0;}),scored.end());
  if(scored.empty()||u(rng)<wild[r.level])return s.legal[rng()%s.legal.size()].id;
  int best=-1000000;for(auto&x:scored)best=max(best,x.second);
  vector<double> w;double sum=0;for(auto&x:scored){double d=min(4000,best-x.second);w.push_back(exp(-d/(temp[r.level]*scale)));sum+=w.back();}
  double pick=u(rng)*sum;for(size_t i=0;i<scored.size();i++){pick-=w[i];if(pick<=0)return scored[i].first;}return scored.back().first;
 }
 Answer think(const Request&r,const State&s){
  Answer a;a.serial=r.serial;a.phase=1;
  if(graded(r,s)){static const int depth[]={1,2,3,5};
   vector<pair<S,int>> scored;
   if(r.game==TAL){ // each legal move searched briefly from the opponent's side
    for(auto&m:s.legal){Position q=p;Move mv;if(!parse_move(q,m.id.c_str(),&mv))continue;vector<u64> h=keys;h.push_back(q.key);int rev=q.make(mv)?0:reversible+1;
     static const int tdepth[]={2,4,7,10};Limits lim;lim.depth=tdepth[r.level];lim.nodes=20000ull<<(2*r.level);lim.hard_ms=150; /* checkers: cheap moves, so each level looks further */search_stop=false;
     auto res=::search(q,h.data(),(int)h.size(),rev,lim,nullptr);scored.push_back({m.id,-res.score});}
   }else{Pipe& e=r.game?rules:chess;if(!r.game)e.start(L".\\Stockfish.exe");
    e.send("setoption name Skill Level value 20");e.send("setoption name MultiPV value "+to_string(min<int>((int)s.legal.size(),14-2*r.level)));e.send("ucinewgame");e.send(r.position()); // a clean table: the same position gives the same scores
    e.send("go depth "+to_string(depth[r.level]));VS lines;a.best=split(e.until("bestmove ",&lines)).at(1);
    map<int,pair<S,int>> byK;for(auto&l:lines){size_t at=l.find(" pv ");if(at==S::npos)continue;auto w=split(l);int k=1,sc=0;bool got=false;
     for(int i=0;i+2<(int)w.size();i++){if(w[i]=="multipv")k=atoi(w[i+1].c_str());if(w[i]=="score"){sc=atoi(w[i+2].c_str());if(w[i+1]=="mate")sc=sc>0?30000-sc:-30000-sc;got=true;}}
     auto t=split(l.substr(at+4));if(got&&!t.empty())byK[k]={t[0],sc};}
    for(auto&x:byK)scored.push_back(x.second);e.send("setoption name MultiPV value 1");}
   a.best=choose(r,s,scored);int k=s.find(a.best);a.score=0;for(auto&x:scored)if(x.first==a.best)a.score=x.second;
   a.candidates.push_back(a.best);if(k>=0)a.pv.push_back(s.legal[k].label);if(s.stm)a.score=-a.score;return a;}
  if(r.game==TAL){
   Limits lim;lim.hard_ms=r.budget;lim.soft_ms=r.budget;search_stop=false;talpv.clear();
   auto res=::search(p,keys.data(),(int)keys.size(),reversible,lim,reportTal);
 a.best=moveName(p,res.best);a.score=res.score;a.depth=res.depth;
   a.candidates.push_back(a.best);a.pv.push_back(a.best+"   "+(a.score*(s.stm?-1:1)>0?"+":"")+to_string(a.score*(s.stm?-1:1)/100.0).substr(0,a.score*(s.stm?-1:1)<0?5:4));
  }else{
   Pipe& e=r.game?rules:chess;if(!r.game)e.start(L".\\Stockfish.exe");
   e.send("setoption name Skill Level value "+to_string(r.analysis?20:r.skill));
   e.send("setoption name MultiPV value "+to_string(r.analysis?max(1,min((int)s.legal.size(),r.width)):1));e.send(r.position());
   {S go="go movetime "+to_string(r.budget);if(!r.searchmoves.empty()){go+=" searchmoves";for(auto&m:r.searchmoves)go+=" "+m;}e.send(go);}VS lines;
   a.best=split(e.until("bestmove ",&lines)).at(1);
   map<int,S> pv,ids,rep;map<int,int> val;
   for(auto&l:lines){if(l.find(" pv ")==S::npos)continue;auto w=split(l);int k=1,score=0,depth=0,mate=0;for(int i=0;i+2<(int)w.size();i++){
    if(w[i]=="depth")depth=atoi(w[i+1].c_str());if(w[i]=="multipv")k=atoi(w[i+1].c_str());
    if(w[i]=="score"){score=atoi(w[i+2].c_str());if(w[i+1]=="mate"){mate=score;score=score>0?30000:-30000;}}
   }if(k==1){a.score=score;a.depth=depth;}
    if(r.analysis){
     auto toks=split(l.substr(l.find(" pv ")+4));auto id=toks.at(0);int idx=s.find(id);if(idx<0)continue;rep[k]=toks.size()>1?toks[1]:S();
     char buf[64];int sign=s.stm?-1:1;
     if(mate)snprintf(buf,64,"   #%+d",sign*mate);else snprintf(buf,64,"   %+.2f",sign*score/100.);
     pv[k]=s.legal[idx].label+buf;ids[k]=id;val[k]=mate?(mate>0?100000-abs(mate):-100000+abs(mate)):score;
    }else pv[k]=(score>0?"+":"")+to_string(score)+"  "+l.substr(l.find(" pv ")+4);}
   vector<pair<int,int>> order;for(auto&x:pv)order.push_back({r.analysis&&val.count(x.first)?-val[x.first]:x.first,x.first});sort(order.begin(),order.end());
   for(auto&o:order){auto x=*pv.find(o.second);if(r.analysis&&r.searchmoves.empty()&&o!=order.front()&&o.first-order.front().first>60)continue; // keep only worthwhile alternatives, best first
    a.pv.push_back(x.second);if(r.analysis){a.candidates.push_back(ids[x.first]);a.values.push_back(val[x.first]);a.replies.push_back(rep[x.first]);}}
   if(!r.game&&r.meme&&r.bot&&r.engineSide==0){if(r.moves.empty())a.best="e2e4";else if(r.moves.size()==2&&s.find("e1e2")>=0)a.best="e1e2";}
   if(!r.game&&r.meme&&r.bot&&r.engineSide==1){
    static const VS meme={"e7e5","e8e7","h7h5","a7a5"};
    if(r.moves.size()==1)a.best=meme[(GetTickCount()%3)?0:2];
    if(r.moves.size()==3&&r.moves[1]=="e7e5"&&s.find(meme[1])>=0)a.best=meme[1];
   }
  }
  if(s.find(a.best)<0){require(r.game==SHOGI&&s.legal.size()>0);a.best=s.legal.front().id;}
  if(s.stm)a.score=-a.score;return a;
 }
};
struct Worker{
 HWND wnd{};mutex guard;condition_variable cv;Request req;deque<Answer> results;bool stop=false;thread t;
 void submit(Request r){lock_guard<mutex> lock(guard);wanted=r.serial;req=std::move(r);cv.notify_one();}
 void deliver(Answer a){lock_guard<mutex> lock(guard);if(!stop&&req.serial==a.serial){results.push_back(std::move(a));PostMessageW(wnd,WM_APP,0,0);}}
 void run(){
  Engines e;int prev=0;bool init=false;
  for(;;){Request r;{unique_lock<mutex> lock(guard);cv.wait(lock,[&]{return stop||req.serial!=prev;});if(stop)return;r=req;active=prev=r.serial;}
   try{
    if(!init){e.init();init=true;}
    auto st=e.state(r);if(!r.deeper)deliver({r.serial,0,0,st});
    {lock_guard<mutex> lock(guard);if(stop)return;if(req.serial!=prev)continue;}
    if(!st.end&&(r.analysis||(r.bot&&st.stm==r.engineSide)))deliver(e.think(r,st));
   }catch(...){e.rules.close();e.chess.close();e.last=-1;deliver({r.serial,-1});}
  }
 }
 void shutdown(){{lock_guard<mutex> lock(guard);stop=true;wanted=-1;cv.notify_one();}if(t.joinable())t.join();}
};
S posKey(const S&fen){auto v=split(fen);S k;for(int i=0;i<4&&i<(int)v.size();i++)k+=v[i]+" ";return k;}
int halfmoves(const S&fen){auto v=split(fen);return v.size()>=5?atoi(v[4].c_str()):0;}
// Japan Shogi Association entering-king declaration (27-point rule): the declarer's turn, not in check, own king in the
// opponent's camp with at least ten other pieces there, and 28 points for the first player or 27 for the second,
// counting rooks and bishops (promoted or not) as five and every other piece as one, in that camp and in hand.
bool declarable(const State&s,int side){
 if(s.check||s.end)return false;int pieces=0,points=0;bool king=false;
 for(int i=0;i<81;i++){char c=s.board[i];if(c=='.'||(side==0)!=bool(isupper((unsigned char)c)))continue;int row=i/9;bool camp=side==0?row<=2:row>=6;if(!camp)continue;
  char u=(char)toupper((unsigned char)c);if(u=='K'){king=true;continue;}pieces++;points+=u=='R'||u=='B'?5:1;}
 for(char c:s.hand){if((side==0)!=bool(isupper((unsigned char)c)))continue;char u=(char)toupper((unsigned char)c);points+=u=='R'||u=='B'?5:1;}
 return king&&pieces>=10&&points>=(side==0?28:27);
}
enum{C_REP3=100,C_RULE50,C_REP5,C_RULE75,C_DECLARE,C_PERPETUAL,C_RESIGN,C_AGREED,C_TIME,C_DEADTIME,C_ABANDON};
// Saving is all-or-nothing: the data goes to a temporary file beside the target, which then replaces it in one step,
// so an interrupted save never leaves a half-written game, tournament or settings file.
#ifdef PROBE_BUILD
atomic<bool> crashAtRename{false};
#endif
bool commitFile(const W&path,const S&data,bool leaseOwner=false){
 // Competing writers use the same create-new lock, including ordinary export dialogs.
 struct Writer {HANDLE h=INVALID_HANDLE_VALUE;~Writer(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}} writer;
 if(!leaseOwner){
  writer.h=CreateFileW((path+L".kralle-lease").c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
  if(writer.h==INVALID_HANDLE_VALUE)return false;
 }
 static atomic<unsigned> seq{0};
 W tmp=path+L".kralle-tmp-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(now())+L"-"+to_wstring(++seq);
 HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;DWORD wrote=0;
 bool ok=WriteFile(h,data.data(),(DWORD)data.size(),&wrote,nullptr)&&wrote==data.size()&&FlushFileBuffers(h);
 CloseHandle(h);if(!ok){DeleteFileW(tmp.c_str());return false;}
 #ifdef PROBE_BUILD
 if(crashAtRename&&path.find(L"k10-trip.ktour")!=W::npos)ExitProcess(77);
 #endif
 if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(tmp.c_str());return false;}return true;
}
