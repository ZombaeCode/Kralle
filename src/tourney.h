#pragma once
// Kralle tournament organizer. The four main modes:
//  0 Knockout      single elimination: seeding, automatic byes, semifinals, championship, optional third place
//  1 Blood Rounds  double elimination: upper and lower brackets, out after two losses, grand final, reset when needed
//  2 Gauntlet      round robin in one or more groups, configurable scoring and tie-breaks, optional finals
//  3 Duals         team against team on several boards: pools, team knockout, semifinals, final, optional third place
// The schedule is a graph. Each bout names where its two entrants come from: a seed, the winner or loser of an earlier
// bout, or a place in a group. Who plays is recomputed from the recorded results, never stored twice, so every change
// is first tried on a copy and refused if a later bout that already has a result would get different entrants.
// A bye is not a game: nobody scores it, it appears in no game list and it is never recorded as a result.
// Swiss pairing is not offered; no federation compliance is claimed.
#include <set>
#include <functional>
constexpr int TT=2000000;
enum{R_PLAYER,R_SPECTATOR,R_SCORE,R_HOST}; // Kralle Link roles
bool spectator=false;
void openName(int kind=2);
struct TPlayer{W name;int team=-1;bool out=false,here=true;int ai=0;}; // ai: 0 a person, 1-5 Kralle's engine at that level
struct TTeam{W name;int color=0,captain=-1;bool out=false;};
// result: -1 unplayed, 0 white wins, 1 draw, 2 black wins, 3 white wins by forfeit, 4 black wins by forfeit, 5 both forfeit
struct TGame{int bout=-1,board=0,a=-1,b=-1,sideA=0,table=0,result=-1,rev=0;bool digital=false,dispute=false,switched=false;
 int seat(int side)const{return (side^switched)?b:a;}
 int score(int end)const{return end==3?1:seat(0)==a?(end==1?0:2):(end==1?2:0);}
};
// src: -1 = the fixed entrant in e[], >=0 = bout*2 (+1 for its loser), <=-2 = place in a group: -2-(group*64+place)
struct TBout{int stage=0,round=0,pool=-1,src[2]={-1,-1},e[2]={-1,-1},mat[2]={-1,-1},decide=-1;bool reset=false;vector<int> games;};
struct TLog{int kind=0,i=0,before=0,after=0;}; // 0 result of game i, 1 player i withdrawn, 2 substitution in game i (after: side*1024+player), 3 bout i decided, 4 team i withdrawn
struct Tourney{
 int mode=0,pools=1,advance=0,boards=0,teamSize=4,scoring=0,tiebreak=0,tieDual=0,link=1,watch=0,game=0,tm=11;bool third=false,started=false;
 W title;vector<TPlayer> players;vector<TTeam> teams;vector<TBout> bouts;vector<TGame> games;vector<TLog> log;
 int finalB=-1,resetB=-1,thirdB=-1,lowerFinal=-1;int rev=0;
} tour;
enum{ST_POOL,ST_MAIN,ST_LOWER,ST_GRAND,ST_RESET,ST_THIRD};
constexpr int PEND=-1,EMPTY=-2;
struct Resolved{int rev=-1,bad=-1;vector<array<int,2>> ent;vector<int> out;vector<vector<int>> order;vector<bool> done;} R;
bool teamMode(const Tourney&T){return T.mode==3;}
bool isElim(const TBout&b){return b.stage!=ST_POOL;}
int eff(const Tourney&T,const TGame&g){ // the result that counts: a withdrawn or missing player forfeits an unplayed game
 if(g.result>=0)return g.result;
 bool ao=g.a<0||T.players[g.a].out,bo=g.b<0||T.players[g.b].out;
 if(teamMode(T)&&g.bout>=0){auto&B=T.bouts[g.bout];int ta=B.mat[g.sideA],tb=B.mat[1-g.sideA];if(ta>=0&&T.teams[ta].out)ao=true;if(tb>=0&&T.teams[tb].out)bo=true;}
 if(ao&&bo)return 5;if(ao)return 4;if(bo)return 3;return -1;
}
float gamePts(int e,int side){if(e<0||e==5)return 0;if(e==1)return .5f;return ((e==0||e==3)==(side==0))?1.f:0.f;}
const float winPts[]={1,3,2},drawPts[]={.5f,1,1};
int poolsOf(const Tourney&T){int p=0;for(auto&b:T.bouts)if(b.stage==ST_POOL)p=max(p,b.pool+1);return p;}
void computePools(Tourney&T,Resolved&r);
int outcomeOf(Tourney&T,Resolved&r,int bi){ // -1 undecided, 0 first entrant, 1 second, 2 drawn (groups only), 3 void
 auto&B=T.bouts[bi];int a=r.ent[bi][0],c=r.ent[bi][1];
 if(a==EMPTY&&c==EMPTY)return 3;if(a==EMPTY)return c==PEND?-1:1;if(c==EMPTY)return a==PEND?-1:0;if(a<0||c<0||B.games.empty())return -1;
 if(teamMode(T)){
  if(T.teams[a].out&&T.teams[c].out)return 3;if(T.teams[a].out)return 1;if(T.teams[c].out)return 0;
  float pa=0,pc=0;for(int gi:B.games){auto&g=T.games[gi];int e=eff(T,g);if(e<0)return -1;pa+=gamePts(e,g.sideA);pc+=gamePts(e,1-g.sideA);}
  if(pa>pc+.01f)return 0;if(pc>pa+.01f)return 1;if(!isElim(B))return 2;if(B.decide>=0)return B.decide;
  if(T.tieDual==0){vector<int> gs=B.games;sort(gs.begin(),gs.end(),[&](int x,int y){return T.games[x].board<T.games[y].board;});
   for(int gi:gs){auto&g=T.games[gi];int e=eff(T,g);if(e==1||e==5)continue;bool white=e==0||e==3;return white?g.sideA:1-g.sideA;}}
  return -1;}
 int e=eff(T,T.games[B.games[0]]);if(e<0)return -1;if(e==5)return 3;if(e==1)return isElim(B)?-1:2;return (e==0||e==3)?0:1;
}
void materialize(Tourney&T,int bi,int a,int c){ // the games of a bout whose two entrants are now known
 auto&B=T.bouts[bi];B.mat[0]=a;B.mat[1]=c;
 auto add=[&](int board,int w,int bl,int sideA){if(T.games.size()>=40000)return;TGame g;g.bout=bi;g.board=board;g.a=w;g.b=bl;g.sideA=sideA;B.games.push_back((int)T.games.size());T.games.push_back(g);};
 if(!teamMode(T)){add(0,a,c,0);return;}
 auto roster=[&](int t){vector<int> v;for(int i=0;i<(int)T.players.size();i++)if(T.players[i].team==t&&!T.players[i].out&&T.players[i].here)v.push_back(i);return v;};
 auto A=roster(a),C=roster(c);
 for(int k=0;k<T.teamSize;k++){int pa=k<(int)A.size()?A[k]:-1,pc=k<(int)C.size()?C[k]:-1;if(pa<0&&pc<0)continue;
  if(k%2==0)add(k,pa,pc,0);else add(k,pc,pa,1);} // colours alternate down the boards
}
int sourceOf(Tourney&T,Resolved&r,int bi,int s){
 auto&B=T.bouts[bi];int src=B.src[s];
 if(src==-1)return B.e[s]>=0?B.e[s]:EMPTY;
 if(src>=0){int ob=src/2,o=r.out[ob];if(o==-1||o==2)return PEND;if(o==3)return EMPTY;int side=(src&1)?1-o:o;return r.ent[ob][side];}
 int code=-2-src,pool=code/64,place=code%64;
 if(pool>=(int)r.done.size()||!r.done[pool])return PEND;return place<(int)r.order[pool].size()?r.order[pool][place]:EMPTY;
}
void resolve(Tourney&T,Resolved&r){
 int n=T.bouts.size();r.ent.assign(n,{EMPTY,EMPTY});r.out.assign(n,-1);r.bad=-1;r.order.clear();r.done.clear();bool pools=false;
 for(int bi=0;bi<n;bi++){auto&B=T.bouts[bi];
  if(B.stage!=ST_POOL&&!pools){computePools(T,r);pools=true;}
  if(B.reset){int gf=B.src[0]/2,o=r.out[gf];r.ent[bi]=o<0?array<int,2>{PEND,PEND}:o==0?array<int,2>{EMPTY,EMPTY}:r.ent[gf];} // played only when the lower bracket champion won the grand final
  else for(int s:{0,1})r.ent[bi][s]=sourceOf(T,r,bi,s);
  int a=r.ent[bi][0],c=r.ent[bi][1];
  if(!B.games.empty()&&(B.mat[0]!=a||B.mat[1]!=c)){ // entrants changed: allowed only while nothing here has a result
   bool recorded=B.decide>=0;for(int gi:B.games)recorded|=T.games[gi].result>=0||T.games[gi].digital; // a digital game in progress counts too
   if(recorded){if(r.bad<0)r.bad=bi;}else{for(int gi:B.games)T.games[gi].bout=-1;B.games.clear();B.mat[0]=B.mat[1]=-1;B.decide=-1;}}
  if(B.games.empty()&&a>=0&&c>=0)materialize(T,bi,a,c);
  r.out[bi]=outcomeOf(T,r,bi);}
 if(!pools)computePools(T,r);
 r.rev=T.rev;
}
struct Row{int e;float pts=0,sb=0,bp=0,h2h=0;int w=0,d=0,l=0,played=0;};
vector<Row> poolRows(Tourney&T,Resolved&r,int pool){ // the table of one group, in final order
 map<int,Row> rows;bool team=teamMode(T);
 for(int bi=0;bi<(int)T.bouts.size();bi++){auto&B=T.bouts[bi];if(B.stage!=ST_POOL||B.pool!=pool)continue;
  for(int s:{0,1})if(B.e[s]>=0)rows[B.e[s]].e=B.e[s];}
 auto result=[&](int bi,int side)->float{ // points for one side of a decided bout, or -1
  int o=r.out[bi];if(o<0||o==3)return -1;if(team)return o==2?1:o==side?2:0;
  auto&g=T.games[T.bouts[bi].games[0]];int e=eff(T,g);if(e==5)return 0;return e==1?drawPts[T.scoring]:gamePts(e,side)>0?winPts[T.scoring]:0;};
 for(int bi=0;bi<(int)T.bouts.size();bi++){auto&B=T.bouts[bi];if(B.stage!=ST_POOL||B.pool!=pool||r.out[bi]<0||r.out[bi]==3)continue;
  for(int s:{0,1}){auto&x=rows[B.e[s]];float p=result(bi,s);x.pts+=p;x.played++;int o=r.out[bi];if(o==2)x.d++;else if(o==s)x.w++;else x.l++;
   if(team)for(int gi:B.games){auto&g=T.games[gi];x.bp+=gamePts(eff(T,g),g.sideA==s?0:1);}}}
 if(!team)for(int bi=0;bi<(int)T.bouts.size();bi++){auto&B=T.bouts[bi];if(B.stage!=ST_POOL||B.pool!=pool||B.games.empty())continue; // Sonneborn–Berger, played games only
  auto&g=T.games[B.games[0]];if(g.result<0||g.result>2)continue;rows[g.a].sb+=gamePts(g.result,0)*rows[g.b].pts;rows[g.b].sb+=gamePts(g.result,1)*rows[g.a].pts;}
 vector<Row> v;for(auto&x:rows)v.push_back(x.second);
 vector<int> keys=team?vector<int>{0,4,1}:T.tiebreak==0?vector<int>{0,1,2,3}:T.tiebreak==1?vector<int>{0,2,3,1}:vector<int>{0,3,2,1}; // 0 points, 1 head-to-head, 2 SB, 3 wins, 4 board points
 function<void(int,int,int)> order=[&](int lo,int hi,int level){
  if(hi-lo<2)return;if(level>=(int)keys.size()){sort(v.begin()+lo,v.begin()+hi,[](auto&x,auto&y){return x.e<y.e;});return;} // last: seed
  int k=keys[level];
  if(k==1){set<int> group;for(int i=lo;i<hi;i++)group.insert(v[i].e);for(int i=lo;i<hi;i++)v[i].h2h=0;
   for(int bi=0;bi<(int)T.bouts.size();bi++){auto&B=T.bouts[bi];if(B.stage!=ST_POOL||B.pool!=pool||!group.count(B.e[0])||!group.count(B.e[1]))continue;
    for(int i=lo;i<hi;i++)for(int s:{0,1})if(v[i].e==B.e[s]){float p=result(bi,s);if(p>0)v[i].h2h+=p;}}}
  auto key=[&](const Row&x){return k==0?x.pts:k==1?x.h2h:k==2?x.sb:k==3?float(x.w):x.bp;};
  stable_sort(v.begin()+lo,v.begin()+hi,[&](auto&x,auto&y){return key(x)>key(y)+.001f;});
  for(int i=lo;i<hi;){int j=i+1;while(j<hi&&fabsf(key(v[j])-key(v[i]))<.001f)j++;order(i,j,level+1);i=j;}
 };
 order(0,v.size(),0);return v;
}
void computePools(Tourney&T,Resolved&r){
 int P=poolsOf(T);r.order.assign(P,{});r.done.assign(P,true);
 for(int bi=0;bi<(int)T.bouts.size();bi++){auto&B=T.bouts[bi];if(B.stage==ST_POOL&&r.out[bi]<0)r.done[B.pool]=false;}
 for(int p=0;p<P;p++)for(auto&x:poolRows(T,r,p))r.order[p].push_back(x.e);
}
void refresh(){if(R.rev!=tour.rev)resolve(tour,R);}
// ---------- building the schedule ----------
int addBout(Tourney&T,int stage,int round,int pool,int s0,int e0,int s1,int e1){TBout b;b.stage=stage;b.round=round;b.pool=pool;b.src[0]=s0;b.src[1]=s1;b.e[0]=e0;b.e[1]=e1;T.bouts.push_back(b);return (int)T.bouts.size()-1;}
vector<int> seedOrder(int P){vector<int> s={1};while((int)s.size()<P){vector<int> t;int m=s.size()*2;for(int x:s){t.push_back(x);t.push_back(m+1-x);}s=t;}return s;}
// slots: pairs of (src, entrant); returns the rounds (bout indices) of a single-elimination bracket
vector<vector<int>> bracket(Tourney&T,vector<pair<int,int>> slots,int stage){
 int n=slots.size(),P=2;while(P<n)P*=2;auto order=seedOrder(P);vector<vector<int>> rounds(1);
 for(int i=0;i<P;i+=2){auto slot=[&](int k)->pair<int,int>{int s=order[k]-1;return s<n?slots[s]:pair<int,int>{-1,-1};};auto x=slot(i),y=slot(i+1);
  rounds[0].push_back(addBout(T,stage,0,-1,x.first,x.second,y.first,y.second));}
 while(rounds.back().size()>1){auto&last=rounds.back();vector<int> next;int rd=rounds.size();
  for(size_t i=0;i+1<last.size();i+=2)next.push_back(addBout(T,stage,rd,-1,last[i]*2,-1,last[i+1]*2,-1));rounds.push_back(next);}
 return rounds;
}
vector<vector<int>> circle(int n){ // round robin schedule; index n (if odd) is the bye
 int m=n+(n%2);vector<int> p(m);iota(p.begin(),p.end(),0);vector<vector<int>> flat;
 for(int r=0;r<m-1;r++){vector<int> round;
  for(int i=0;i<m/2;i++){int a=p[i],b=p[m-1-i];if(i==0&&r%2)swap(a,b);else if(i>0&&i%2==r%2)swap(a,b);round.push_back(a);round.push_back(b);}
  flat.push_back(round);rotate(p.begin()+1,p.end()-1,p.end());}
 return flat;
}
vector<int> entrants(const Tourney&T){vector<int> v;
 if(teamMode(T)){for(int t=0;t<(int)T.teams.size();t++){bool any=false;for(auto&p:T.players)any|=p.team==t&&p.here&&!p.out;if(any&&!T.teams[t].out)v.push_back(t);}}
 else for(int i=0;i<(int)T.players.size();i++)if(T.players[i].here&&!T.players[i].out)v.push_back(i);return v;}
int startProblem=0; // why the last start was refused: 1 too few eligible players, 2 a group over 64, 3 more groups than the field allows, 4 too few teams
// Why a tournament can or cannot start, counted the way the organizer sees the list.
struct StartInfo{int reg=0,here=0,out=0,eligible=0,teamsReady=0,entrants=0,groups=0,fix=0,need=0,problem=0;};
StartInfo startInfo(const Tourney&T){StartInfo s;s.reg=(int)T.players.size();for(auto&p:T.players){s.here+=p.here;s.out+=p.out;s.eligible+=p.here&&!p.out;}
 s.entrants=(int)entrants(T).size();bool team=teamMode(T);if(team)s.teamsReady=s.entrants;
 if(s.eligible<2){s.problem=1;return s;}if(team&&s.entrants<2){s.problem=4;return s;}
 bool groups=T.mode==2||(T.mode==3&&T.pools>=1&&s.entrants>2);if(!groups)return s;
 int E=s.entrants;s.groups=max(1,T.pools);
 if(s.groups>max(1,E/2)){s.problem=3;s.need=2*s.groups;s.fix=max(1,E/2);return s;} // never changed silently: the organizer chooses
 if((E+s.groups-1)/s.groups>64){s.problem=2;s.fix=(E+63)/64;return s;}
 return s;}
W fillIn(W s,const vector<pair<W,int>>&v){for(auto&[k,n]:v){size_t at;while((at=s.find(k))!=W::npos)s.replace(at,k.size(),to_wstring(n));}return s;}
W startWhy(const StartInfo&s){
 const int ids[]={Y_READY,Y_WHY_FEW,Y_WHY_BIGGROUP,Y_WHY_MANYGROUPS,Y_WHY_TEAMS};
 return fillIn(wy(ids[s.problem]),{{L"{r}",s.reg},{L"{c}",s.here},{L"{w}",s.out},{L"{e}",s.problem==3||s.problem==2?s.entrants:s.eligible},{L"{t}",s.teamsReady},{L"{g}",s.problem==2?s.fix:s.groups},{L"{n}",s.need}});}
bool tourStartOn(Tourney&T){
 auto E=entrants(T);{auto why=startInfo(T);startProblem=why.problem;if(why.problem)return false;}
 T.bouts.clear();T.games.clear();T.log.clear();T.finalB=T.resetB=T.thirdB=T.lowerFinal=-1;
 int mode=T.mode;bool groups=mode==2||(mode==3&&T.pools>=1&&E.size()>2);
 if(groups){int P=max(1,T.pools);
  vector<vector<int>> pool(P);for(size_t i=0;i<E.size();i++){int row=i/P,col=i%P;pool[row%2?P-1-col:col].push_back(E[i]);} // snake seeding keeps groups balanced
  for(auto&p:pool)if(p.size()<2||p.size()>64){startProblem=2;T.bouts.clear();return false;}
  for(int q=0;q<P;q++){auto rr=circle(pool[q].size());
   for(int r=0;r<(int)rr.size();r++)for(size_t i=0;i+1<rr[r].size();i+=2){int a=rr[r][i],b=rr[r][i+1];if(a>=(int)pool[q].size()||b>=(int)pool[q].size())continue;
    addBout(T,ST_POOL,r,q,-1,pool[q][a],-1,pool[q][b]);}}
  int adv=T.advance;for(auto&p:pool)adv=min(adv,(int)p.size());
  if(adv>0&&P*adv>=2){vector<pair<int,int>> q;for(int place=0;place<adv;place++)for(int p=0;p<P;p++)q.push_back({-2-(p*64+place),-1});
   auto rounds=bracket(T,q,ST_MAIN);T.finalB=rounds.back()[0];
   if(T.third&&rounds.size()>=2){auto&semi=rounds[rounds.size()-2];T.thirdB=addBout(T,ST_THIRD,0,-1,semi[0]*2+1,-1,semi[1]*2+1,-1);}}
 }else{vector<pair<int,int>> slots;for(int e:E)slots.push_back({-1,e});
  auto U=bracket(T,slots,ST_MAIN);T.finalB=U.back()[0];
  if(mode==1){int k=U.size();int lowerChamp; // Blood Rounds: the lower bracket gives everyone a second life
   if(k==1)lowerChamp=U[0][0]*2+1;
   else{vector<int> cur;for(size_t i=0;i+1<U[0].size();i+=2)cur.push_back(addBout(T,ST_LOWER,0,-1,U[0][i]*2+1,-1,U[0][i+1]*2+1,-1));int rd=1,lf=-1;
    for(int j=1;j<k;j++){vector<int> drop=U[j];if(j%2==1)reverse(drop.begin(),drop.end()); // drop-ins reversed: fewer immediate rematches
     vector<int> D;for(size_t i=0;i<cur.size()&&i<drop.size();i++)D.push_back(addBout(T,ST_LOWER,rd,-1,cur[i]*2,-1,drop[i]*2+1,-1));rd++;
     if(j==k-1){lf=D[0];break;}
     cur.clear();for(size_t i=0;i+1<D.size();i+=2)cur.push_back(addBout(T,ST_LOWER,rd,-1,D[i]*2,-1,D[i+1]*2,-1));rd++;}
    T.lowerFinal=lf;lowerChamp=lf*2;}
   int gf=addBout(T,ST_GRAND,0,-1,T.finalB*2,-1,lowerChamp,-1);
   int rs=addBout(T,ST_RESET,0,-1,gf*2,-1,gf*2+1,-1);T.bouts[rs].reset=true;T.finalB=gf;T.resetB=rs;}
  else if(T.third&&U.size()>=2){auto&semi=U[U.size()-2];T.thirdB=addBout(T,ST_THIRD,0,-1,semi[0]*2+1,-1,semi[1]*2+1,-1);}}
 T.started=true;T.rev++;return true;
}
// ---------- results, corrections and their dependencies ----------
int conflictBout=-1,tourMsg=-1;long long tourMsgAt=0;
void assignTables(Tourney&T);
bool hosting();bool linked();bool recoverySave(const Tourney&);bool recoveryOpen(const W&);bool recoveryEnable(const W&);void recoveryClose();bool recoveryFailed();
void tourChanged();
bool commit(Tourney&next){Resolved r;next.rev++;resolve(next,r);if(r.bad>=0){conflictBout=r.bad;return false;}assignTables(next);next.rev++;if(!recoverySave(next))return false;tour=std::move(next);R.rev=-1;refresh();tourChanged();return true;}
enum{TR_OK,TR_SAME,TR_STALE,TR_DEPENDS,TR_INVALID};
int tourResult(int gi,int res,int rev=-1,bool referee=false){ // the only way a game result changes: repeated results change nothing, stale ones are refused
 refresh();if(gi<0||gi>=(int)tour.games.size()||res<-1||res>5)return TR_INVALID;auto&g=tour.games[gi];if(g.bout<0)return TR_INVALID;
 if(g.digital&&!referee)return TR_INVALID;if(rev>=0&&rev!=g.rev)return TR_STALE;if(g.result==res)return TR_SAME;
 if(g.a<0||g.b<0||(res==5))return TR_INVALID; // a missing player's forfeit follows from the roster, not from an entry
 auto&B=tour.bouts[g.bout];if(!teamMode(tour)&&isElim(B)&&res==1){tourMsg=X_NEEDWINNER;tourMsgAt=now();return TR_INVALID;}
 Tourney next=tour;auto&ng=next.games[gi];next.log.push_back({0,gi,ng.result,res});ng.result=res;ng.digital=false;ng.rev++;
 if(!commit(next)){tourMsg=X_DEPENDS;tourMsgAt=now();return TR_DEPENDS;}return TR_OK;
}
bool tourWithdraw(int p){if(p<0||p>=(int)tour.players.size())return false;Tourney next=tour;next.players[p].out=!next.players[p].out;next.log.push_back({1,p,0,0});
 if(!commit(next)){tourMsg=X_DEPENDS;tourMsgAt=now();return false;}return true;}
bool tourWithdrawTeam(int t){if(t<0||t>=(int)tour.teams.size())return false;Tourney next=tour;next.teams[t].out=!next.teams[t].out;next.log.push_back({4,t,0,0});
 if(!commit(next)){tourMsg=X_DEPENDS;tourMsgAt=now();return false;}return true;}
bool tourDecide(int bi,int side){ // a drawn team knockout dual: the organizer names the winner (after a playoff on the board)
 refresh();if(bi<0||bi>=(int)tour.bouts.size()||side<-1||side>1||!isElim(tour.bouts[bi])||!teamMode(tour))return false;
 Tourney next=tour;next.log.push_back({3,bi,next.bouts[bi].decide,side});next.bouts[bi].decide=side;if(!commit(next)){tourMsg=X_DEPENDS;tourMsgAt=now();return false;}return true;}
bool tourSubstitute(int gi,int side){ // the next available team member on this board, before the game has a result
 refresh();if(gi<0||gi>=(int)tour.games.size()||!teamMode(tour))return false;auto&g=tour.games[gi];if(g.bout<0||g.digital||g.result>=0)return false;
 auto&B=tour.bouts[g.bout];int team=B.mat[side==0?g.sideA:1-g.sideA];int now_=side==0?g.a:g.b;
 set<int> used;for(int x:B.games){used.insert(tour.games[x].a);used.insert(tour.games[x].b);}
 vector<int> roster;for(int i=0;i<(int)tour.players.size();i++)if(tour.players[i].team==team&&!tour.players[i].out&&(i==now_||!used.count(i)))roster.push_back(i);
 if(roster.size()<2)return false;auto it=find(roster.begin(),roster.end(),now_);int nx=it==roster.end()?roster[0]:roster[(it-roster.begin()+1)%roster.size()];
 Tourney next=tour;auto&ng=next.games[gi];next.log.push_back({2,gi,side*1024+now_,side*1024+nx});(side==0?ng.a:ng.b)=nx;ng.rev++;ng.table=0;return commit(next);
}
bool tourUndo(){
 if(tour.log.empty())return false;Tourney next=tour;auto u=next.log.back();next.log.pop_back();
 if((u.kind==0||u.kind==2)&&next.games[u.i].digital)return false;
 if(u.kind==0){auto&g=next.games[u.i];g.result=u.before;g.rev++;}
 else if(u.kind==1)next.players[u.i].out=!next.players[u.i].out;
 else if(u.kind==4)next.teams[u.i].out=!next.teams[u.i].out;
 else if(u.kind==3)next.bouts[u.i].decide=u.before;
 else if(u.kind==2){auto&g=next.games[u.i];((u.before/1024)==0?g.a:g.b)=u.before%1024;g.rev++;}
 if(!commit(next)){tourMsg=X_DEPENDS;tourMsgAt=now();return false;}return true;
}
bool ready(const Tourney&T,const TGame&g){return g.bout>=0&&g.a>=0&&g.b>=0&&eff(T,g)<0;}
int schedKey(const Tourney&T,int gi){auto&g=T.games[gi];auto&B=T.bouts[g.bout];int stage=B.stage==ST_POOL?0:B.stage==ST_THIRD?4:B.stage==ST_LOWER?1:B.stage;return stage*1000000+B.round*10000+g.bout*16+g.board;}
void assignTables(Tourney&T){ // boards go to the earliest games whose players are both free; a game keeps its table
 set<int> busy,inUse;vector<int> wait;
 for(int i=0;i<(int)T.games.size();i++){auto&g=T.games[i];if(!ready(T,g)){g.table=0;continue;}if(g.table>0){inUse.insert(g.table);busy.insert(g.a);busy.insert(g.b);}else wait.push_back(i);}
 sort(wait.begin(),wait.end(),[&](int x,int y){return schedKey(T,x)<schedKey(T,y);});
 for(int i:wait){auto&g=T.games[i];if(busy.count(g.a)||busy.count(g.b))continue;int t=1;while(inUse.count(t))t++;if(T.boards>0&&t>T.boards)break;
  g.table=t;inUse.insert(t);busy.insert(g.a);busy.insert(g.b);}
}
vector<int> nowPlaying(){refresh();vector<int> v;for(int i=0;i<(int)tour.games.size();i++)if(ready(tour,tour.games[i])&&tour.games[i].table>0)v.push_back(i);
 sort(v.begin(),v.end(),[](int x,int y){return tour.games[x].table<tour.games[y].table;});return v;}
vector<int> onDeck(){refresh();vector<int> v;for(int i=0;i<(int)tour.games.size();i++)if(ready(tour,tour.games[i])&&!tour.games[i].table)v.push_back(i);
 sort(v.begin(),v.end(),[](int x,int y){return schedKey(tour,x)<schedKey(tour,y);});return v;}
vector<int> finished(){refresh();vector<int> v;for(int i=0;i<(int)tour.games.size();i++)if(tour.games[i].bout>=0&&eff(tour,tour.games[i])>=0)v.push_back(i);reverse(v.begin(),v.end());return v;}
int champion(){ // the entrant who won the whole event, or -1
 refresh();if(!tour.started)return -1;
 auto win=[](int b)->int{int o=R.out[b];return o==0||o==1?R.ent[b][o]:-1;};
 if(tour.resetB>=0){int o=R.out[tour.resetB];if(o==0||o==1)return win(tour.resetB);if(o==3)return win(tour.finalB);return -1;}
 if(tour.finalB>=0)return win(tour.finalB);
 if(poolsOf(tour)==1&&R.done.size()==1&&R.done[0]&&!R.order[0].empty())return R.order[0][0];return -1;
}
vector<pair<int,int>> placements(){ // (place, entrant) once known
 refresh();vector<pair<int,int>> v;int c=champion();if(c<0)return v;v.push_back({1,c});
 auto lose=[](int b)->int{int o=R.out[b];return o==0||o==1?R.ent[b][1-o]:-1;};
 int deciding=tour.resetB>=0&&R.out[tour.resetB]<=1?tour.resetB:tour.finalB;
 if(deciding>=0){int s=lose(deciding);if(s>=0)v.push_back({2,s});
  if(tour.thirdB>=0){int o=R.out[tour.thirdB];if(o==0||o==1){v.push_back({3,R.ent[tour.thirdB][o]});v.push_back({4,lose(tour.thirdB)});}}
  else if(tour.lowerFinal>=0){int s3=lose(tour.lowerFinal);if(s3>=0)v.push_back({3,s3});}
  else{int fr=tour.bouts[tour.finalB].round;for(int b=0;b<(int)tour.bouts.size();b++)if(tour.bouts[b].stage==ST_MAIN&&tour.bouts[b].round==fr-1){int s3=lose(b);if(s3>=0)v.push_back({3,s3});}}}
 else{auto&o=R.order[0];for(int i=1;i<(int)o.size()&&i<8;i++)v.push_back({i+1,o[i]});}
 return v;
}
// ---------- names ----------
W who(int p){if(p<0||p>=(int)tour.players.size())return L"—";auto&x=tour.players[p];return x.name+(x.ai?L"  · "+fillIn(wy(Y_AILEVEL),{{L"{n}",x.ai}}):W())+(x.out?L"  ×":L"");} // AI players are always named as such
W teamName(int t){return t>=0&&t<(int)tour.teams.size()?tour.teams[t].name+(tour.teams[t].out?L"  ×":L""):L"—";}
W entrantName(int e){if(e==EMPTY)return vx(64);if(e<0)return wy(Y_WAITPREV); // says what it waits for, not "…"
return teamMode(tour)?teamName(e):who(e);}
const C teamColors[8]={0xff5140,0x4aa3ff,0xffc377,0x9bea9a,0xb68cff,0xff9a3c,0x3cd6c8,0xff7ab8};
W groupName(int p){return wx(X_GROUP)+L" "+W(1,wchar_t(L'A'+p%26));}
W boutLabel(int b){
 auto&B=tour.bouts[b];int last=0;for(auto&x:tour.bouts)if(x.stage==B.stage)last=max(last,x.round);
 switch(B.stage){
  case ST_POOL:return groupName(B.pool)+L" · "+vx(28)+L" "+to_wstring(B.round+1);
  case ST_MAIN:{W pre=tour.mode==1?wx(X_UPPER)+L" · ":L"";int left=last-B.round;return pre+(left==0?wx(X_FINAL):left==1?wx(X_SEMI):left==2?wx(X_QUARTER):vx(28)+L" "+to_wstring(B.round+1));}
  case ST_LOWER:return B.round==last?wx(X_LOWERFINAL):wx(X_LOWER)+L" · "+vx(28)+L" "+to_wstring(B.round+1);
  case ST_GRAND:return wx(X_GF);case ST_RESET:return wx(X_GFRESET);default:return wx(X_THIRDPLACE);}
}
W pts(float p){int h=int(p*2+.01f);return to_wstring(h/2)+(h%2?L"½":L"");}
W resText(int e){return e<0?L"·":e==0?L"1 – 0":e==1?L"½ – ½":e==2?L"0 – 1":e==3?L"+ / −":e==4?L"− / +":L"− / −";}
pair<float,float> dualScore(int b){float x=0,y=0;for(int gi:tour.bouts[b].games){auto&g=tour.games[gi];int e=eff(tour,g);x+=gamePts(e,g.sideA);y+=gamePts(e,1-g.sideA);}return {x,y};}
// ---------- saving and opening (version 2) ----------
S utf8(const W&w){if(w.empty())return S();int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);S s(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);return s;}
W clean(W n,size_t cap=40){W o;for(wchar_t c:n)if(c>=32&&c!=127&&!(c>=0x202a&&c<=0x202e)&&!(c>=0x2066&&c<=0x2069))o+=c; // no control or direction-override characters
 while(!o.empty()&&iswspace(o.back()))o.pop_back();while(!o.empty()&&iswspace(o.front()))o.erase(0,1);return o.substr(0,cap);}
S tourText(const Tourney&T,bool forShare=false,bool templ=false){
 ostringstream f;
 f<<"kralle-tournament 2\nsettings "<<T.mode<<" "<<T.pools<<" "<<T.advance<<" "<<T.boards<<" "<<T.teamSize<<" "<<T.scoring<<" "<<T.tiebreak<<" "<<T.tieDual<<" "<<T.link<<" "<<T.watch<<" "<<T.third<<" "<<(templ?0:T.started)<<" "<<T.game<<" "<<T.tm<<"\n";
 if(!T.title.empty())f<<"title "<<utf8(T.title)<<"\n";
 for(auto&t:T.teams)f<<"team "<<t.color<<" "<<(templ?-1:t.captain)<<" "<<(templ?0:t.out)<<" "<<utf8(t.name)<<"\n";
 if(templ)return f.str();
 for(auto&p:T.players)f<<"player "<<p.team<<" "<<p.out<<" "<<p.here<<" "<<utf8(p.name)<<"\n";
 for(size_t i=0;i<T.players.size();i++)if(T.players[i].ai)f<<"ai "<<i<<" "<<T.players[i].ai<<"\n"; // only written when there are AI players
 if(T.started){f<<"final "<<T.finalB<<" "<<T.resetB<<" "<<T.thirdB<<" "<<T.lowerFinal<<"\n";
  for(auto&b:T.bouts)f<<"bout "<<b.stage<<" "<<b.round<<" "<<b.pool<<" "<<b.src[0]<<" "<<b.src[1]<<" "<<b.e[0]<<" "<<b.e[1]<<" "<<b.mat[0]<<" "<<b.mat[1]<<" "<<b.decide<<" "<<b.reset<<"\n";
  for(auto&g:T.games)f<<"game "<<g.bout<<" "<<g.board<<" "<<g.a<<" "<<g.b<<" "<<g.sideA<<" "<<g.table<<" "<<g.result<<" "<<g.rev<<" "<<g.digital<<" "<<(forShare?0:g.dispute)<<"\n";
  for(int i=0;i<(int)T.games.size();++i)if(T.games[i].switched)f<<"gote "<<i<<"\n";
  if(!forShare)for(auto&l:T.log)f<<"log "<<l.kind<<" "<<l.i<<" "<<l.before<<" "<<l.after<<"\n";}
 return f.str();
}
bool tourParse(const S&text,Tourney&out){ // everything is checked before anything replaces the open tournament
 if(text.size()>4000000)return false;istringstream f(text);S w,line;int v;if(!(f>>w>>v)||w!="kralle-tournament"||v!=2)return false;getline(f,line);
 Tourney t;bool settings=false;int lines=0;
 while(getline(f,line)){if(line.size()>4000||++lines>200000)return false;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;istringstream in(line);in>>w;
  auto name=[&](size_t cap){S n;getline(in>>ws,n);return clean(wide(n.substr(0,cap*4)),cap);};
  if(w=="settings"){if(settings)return false;int third,started;if(!(in>>t.mode>>t.pools>>t.advance>>t.boards>>t.teamSize>>t.scoring>>t.tiebreak>>t.tieDual>>t.link>>t.watch>>third>>started>>t.game>>t.tm))return false;if(third<0||third>1||started<0||started>1)return false;t.third=third;t.started=started;settings=true;
   if(t.mode<0||t.mode>3||t.pools<0||t.pools>16||t.advance<0||t.advance>8||t.boards<0||t.boards>999||t.teamSize<1||t.teamSize>16||t.scoring<0||t.scoring>2||t.tiebreak<0||t.tiebreak>2||t.tieDual<0||t.tieDual>1||t.link<0||t.link>1||t.watch<0||t.watch>2||t.game<0||t.game>2||t.tm<0||t.tm>=TM_CUSTOM)return false;}
  else if(w=="title")t.title=name(60);
  else if(w=="team"){TTeam x;int o;if(!(in>>x.color>>x.captain>>o)||x.color<0||x.color>7||t.teams.size()>=64)return false;x.out=o;x.name=name(40);if(x.name.empty())return false;t.teams.push_back(x);}
  else if(w=="ai"){size_t i;int l;if(!(in>>i>>l)||i>=t.players.size()||l<1||l>5)return false;t.players[i].ai=l;}
  else if(w=="player"){TPlayer p;int o,h;if(!(in>>p.team>>o>>h)||t.players.size()>=512)return false;p.out=o;p.here=h;p.name=name(40);if(p.name.empty())return false;t.players.push_back(p);}
  else if(w=="final"){if(!(in>>t.finalB>>t.resetB>>t.thirdB>>t.lowerFinal))return false;}
  else if(w=="bout"){TBout b;int rs;if(!(in>>b.stage>>b.round>>b.pool>>b.src[0]>>b.src[1]>>b.e[0]>>b.e[1]>>b.mat[0]>>b.mat[1]>>b.decide>>rs)||t.bouts.size()>=8192)return false;b.reset=rs;t.bouts.push_back(b);}
  else if(w=="game"){TGame g;int d,s;if(!(in>>g.bout>>g.board>>g.a>>g.b>>g.sideA>>g.table>>g.result>>g.rev>>d>>s)||t.games.size()>=40000)return false;if(d<0||d>1||s<0||s>1)return false;g.digital=d;g.dispute=s;t.games.push_back(g);}
  else if(w=="gote"){int i;if(t.game!=SHOGI||!(in>>i)||i<0||i>=(int)t.games.size()||t.games[i].switched)return false;t.games[i].switched=true;}
  else if(w=="log"){TLog l;if(!(in>>l.kind>>l.i>>l.before>>l.after)||t.log.size()>=100000)return false;t.log.push_back(l);}
  else return false;}
 if(!settings)return false;
 int n=t.players.size(),T=t.teams.size(),B=t.bouts.size(),G=t.games.size(),E=teamMode(t)?T:n; // every index must point at something that exists
 for(auto&p:t.players)if(p.team<-1||p.team>=T)return false;
 for(auto&x:t.teams)if(x.captain<-1||x.captain>=n)return false;
 auto inB=[&](int b){return b>=-1&&b<B;};if(!inB(t.finalB)||!inB(t.resetB)||!inB(t.thirdB)||!inB(t.lowerFinal))return false;
 for(int i=0;i<B;i++){auto&b=t.bouts[i];if(b.stage<0||b.stage>5||b.round<0||b.round>64||b.pool<-1||b.pool>=16||(b.stage==ST_POOL)!=(b.pool>=0)||b.decide<-1||b.decide>1)return false;
  for(int s:{0,1}){int src=b.src[s];if(src>=0&&src/2>=i)return false; // sources come strictly earlier: no cycles
   if(src<=-2&&((-2-src)/64>=16))return false;if(b.e[s]<-1||b.e[s]>=E||b.mat[s]<-2||b.mat[s]>=E)return false;}
  if(b.reset&&(b.src[0]<0||b.src[0]/2>=i))return false;}
 for(auto&g:t.games){if(g.bout<-1||g.bout>=B||g.a<-1||g.a>=n||g.b<-1||g.b>=n||(g.a==g.b&&g.a>=0)||g.sideA<0||g.sideA>1||g.result<-1||g.result>5||g.board<0||g.board>16||g.table<0||g.table>999||g.rev<0||g.rev>1000000000)return false;}
 for(int i=0;i<G;i++)if(t.games[i].bout>=0)t.bouts[t.games[i].bout].games.push_back(i);
 for(auto&b:t.bouts){if(b.games.size()>16)return false;if(b.games.empty())continue;if(b.mat[0]<0||b.mat[1]<0||b.mat[0]==b.mat[1])return false; // a game belongs to the two entrants of its bout
  set<int> boards;for(int gi:b.games){auto&g=t.games[gi];if(!boards.insert(g.board).second)return false;
   if(!teamMode(t)){if(b.games.size()!=1||g.a!=b.mat[0]||g.b!=b.mat[1])return false;}
   else{int ta=b.mat[g.sideA],tb=b.mat[1-g.sideA];if((g.a>=0&&t.players[g.a].team!=ta)||(g.b>=0&&t.players[g.b].team!=tb))return false;}}}
 for(auto&l:t.log){if(l.kind<0||l.kind>4||l.i<0)return false;if((l.kind==0||l.kind==2)&&l.i>=G)return false;if(l.kind==1&&l.i>=n)return false;if(l.kind==3&&l.i>=B)return false;if(l.kind==4&&l.i>=T)return false;
  if(l.kind==0&&(l.before<-1||l.before>5))return false;if(l.kind==2&&(l.before%1024>=n||l.before<0||l.before/1024>1))return false;if(l.kind==3&&(l.before<-1||l.before>1))return false;}
 if((t.started&&B==0)||(!t.started&&(B||G||t.finalB>=0||t.resetB>=0||!t.log.empty()))||(t.resetB>=0&&t.finalB<0))return false;
 for(auto&b:t.bouts)if(b.stage==ST_POOL&&(b.e[0]<0||b.e[1]<0||b.e[0]==b.e[1]||b.src[0]!=-1||b.src[1]!=-1))return false;
 Resolved r;resolve(t,r);if(r.bad>=0)return false; // the results must agree with the schedule they claim to belong to
 out=std::move(t);return true;
}
W autosavePath; // set only when the organizer chooses a recovery file
int savedRev=-2;long long tourFxAt=0;int tourFxGame=-1;int forfeitAsk=-1;
W tourSide(int i){return ux(tour.game==SHOGI?35+i:1+(tour.game==TAL?1-i:i));} // the side names of the tournament's own game
 // the revision last saved or opened; a short highlight after a result (-2: the tournament ended)
#ifdef PROBE_BUILD
W probeDialogPath; // tests answer the file dialog with this path
#endif
bool tourSave(const W&path,bool templ=false){if(!templ&&any_of(tour.games.begin(),tour.games.end(),[](auto&g){return g.digital;}))return false;
 bool ok=(autosavePath.empty()||_wcsicmp(path.c_str(),autosavePath.c_str()))&&commitFile(path,tourText(tour,false,templ));if(ok&&!templ)savedRev=tour.rev;return ok;}
bool tourOpen(const W&path){
 if(hosting()||linked()||!autosavePath.empty())return false;
 ifstream probe(std::filesystem::path(path),ios::binary);char sig[4]={};probe.read(sig,4);probe.close();if(S(sig,4)=="K10R")return recoveryOpen(path);
 {std::error_code e;auto bytes=std::filesystem::file_size(std::filesystem::path(path),e);if(e||bytes>4000000||bytes==0)return false;} // size checked before reading
 ifstream f(std::filesystem::path(path),ios::binary);if(!f)return false;S s((istreambuf_iterator<char>(f)),{});if(s.rfind("\xef\xbb\xbf",0)==0)s.erase(0,3);
 Tourney t;if(!tourParse(s,t)||any_of(t.games.begin(),t.games.end(),[](auto&g){return g.digital&&g.result<0;}))return false;for(auto&g:t.games)g.digital=false;t.rev=tour.rev+2;tour=std::move(t);R.rev=-1;refresh();tourChanged();savedRev=tour.rev;return true;
}
// CSV: one participant per line, "name" or "name,team". Quotes are honoured; anything odd is skipped, never executed.
int csvImport(const W&path){
 if(tour.started)return 0;std::error_code e;auto bytes=std::filesystem::file_size(std::filesystem::path(path),e);if(e||bytes>500000)return 0;
 ifstream f(std::filesystem::path(path),ios::binary);S line;int added=0;bool first=true;
 while(getline(f,line)&&tour.players.size()<512){if(first&&line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);first=false;if(!line.empty()&&line.back()=='\r')line.pop_back();
  VS cells;S c;bool q=false;for(size_t i=0;i<line.size();i++){char ch=line[i];if(ch=='"'){if(q&&i+1<line.size()&&line[i+1]=='"'){c+='"';i++;}else q=!q;}else if((ch==','||ch==';')&&!q){cells.push_back(c);c.clear();}else c+=ch;}cells.push_back(c);
  W nm=clean(wide(cells[0]));if(nm.empty()||nm==L"name"||nm==L"Name")continue;if(!nm.empty()&&(nm[0]==L'='||nm[0]==L'+'||nm[0]==L'@'))nm.insert(0,1,L'\'');
  TPlayer p;p.name=nm;
  if(cells.size()>1){W tn=clean(wide(cells[1]));if(!tn.empty()){int t=-1;for(int i=0;i<(int)tour.teams.size();i++)if(tour.teams[i].name==tn)t=i;
    if(t<0&&tour.teams.size()<64){tour.teams.push_back({tn,(int)tour.teams.size()%8,-1,false});t=tour.teams.size()-1;}p.team=t;}}
  tour.players.push_back(p);added++;}
 tour.rev++;tourChanged();return added;
}
S csvCell(const W&w){S s=utf8(w);if(!s.empty()&&(s[0]=='='||s[0]=='+'||s[0]=='-'||s[0]=='@'))s="'"+s;S o="\"";for(char c:s){if(c=='"')o+='"';o+=c;}return o+"\"";} // no spreadsheet formulas
bool csvExport(const W&path){refresh();S t="round,table,board,white,black,result\n";
 for(auto&g:tour.games){if(g.bout<0)continue;t+=csvCell(boutLabel(g.bout))+","+to_string(g.table)+","+to_string(g.board+1)+","+csvCell(who(g.a))+","+csvCell(who(g.b))+","+utf8(resText(eff(tour,g)))+"\n";}
 return commitFile(path,t);}
S esc(const W&w){S o;for(char c:utf8(w)){if(c=='<')o+="&lt;";else if(c=='>')o+="&gt;";else if(c=='&')o+="&amp;";else if(c=='"')o+="&quot;";else if(c=='\'')o+="&#39;";else o+=c;}return o;}
bool printExport(const W&path){ // a self-contained page to print: standings, every round and blank score sheets; no scripts, no links
 refresh();S h="<!DOCTYPE html><meta charset=utf-8><title>"+esc(tour.title.empty()?vx(21):tour.title)+"</title><style>body{font:14px sans-serif}table{border-collapse:collapse;margin:8px 0}td,th{border:1px solid #444;padding:3px 8px}.sheet{page-break-before:always}</style>";
 h+="<h1>"+esc(tour.title.empty()?vx(21):tour.title)+"</h1>";
 int P=poolsOf(tour);for(int p=0;p<P;p++){h+="<h2>"+esc(groupName(p))+"</h2><table><tr><th>#<th>"+esc(vx(70))+"<th>"+esc(vx(31))+"<th>W<th>D<th>L</tr>";int k=1;
  for(auto&x:poolRows(tour,R,p))h+="<tr><td>"+to_string(k++)+"<td>"+esc(entrantName(x.e))+"<td>"+utf8(pts(teamMode(tour)?x.pts:x.pts))+"<td>"+to_string(x.w)+"<td>"+to_string(x.d)+"<td>"+to_string(x.l)+"</tr>";h+="</table>";}
 h+="<h2>"+esc(vx(66))+"</h2><table><tr><th>"+esc(vx(28))+"<th>"+esc(vx(29))+"<th><th><th></tr>";
 for(int b=0;b<(int)tour.bouts.size();b++){int x=R.ent[b][0],y=R.ent[b][1];if(x==EMPTY&&y==EMPTY)continue;
  h+="<tr><td>"+esc(boutLabel(b))+"<td><td>"+esc(entrantName(x))+"<td>"+esc(entrantName(y))+"<td>"+(R.out[b]==0||R.out[b]==1?esc(entrantName(R.ent[b][R.out[b]])):"")+"</tr>";}
 h+="</table>";
 for(int gi:nowPlaying()){auto&g=tour.games[gi];h+="<div class=sheet><h2>"+esc(boutLabel(g.bout))+" · "+esc(vx(29))+" "+to_string(g.table)+"</h2><p>"+esc(who(g.a))+" — "+esc(who(g.b))+"</p><table>";
  for(int m=1;m<=60;m++)h+="<tr><td>"+to_string(m)+"<td style=width:180px><td style=width:180px></tr>";h+="</table><p>"+esc(wx(X_SIGN))+": ________________ &nbsp; ________________</p></div>";}
 return commitFile(path,h);
}
W tourDialog(bool save,int kind=0){ // 0 tournament, 1 CSV, 2 printable page
 #ifdef PROBE_BUILD
 if(!probeDialogPath.empty())return probeDialogPath;
 #endif
 wchar_t name[1024]=L"";OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=win;o.lpstrFile=name;o.nMaxFile=1024;
 o.lpstrFilter=kind==1?L"CSV\0*.csv;*.txt\0*\0*.*\0":kind==2?L"HTML\0*.html\0":L"Kralle tournament\0*.ktour\0*\0*.*\0";o.lpstrDefExt=kind==1?L"csv":kind==2?L"html":L"ktour";
 o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 if(!(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o)))return L"";return name;
}
void netPublish(); // Kralle Link: send the public view to connected computers (net.h)
void tourChanged(){if(recoverySave(tour))netPublish();}
void tourAdd(const W&name){W n=clean(name);if(n.empty()||tour.started||tour.players.size()>=512)return;tour.players.push_back({n,-1,false,true});
 if(teamMode(tour)&&!tour.teams.empty()){vector<int> cnt(tour.teams.size());for(auto&p:tour.players)if(p.team>=0)cnt[p.team]++;tour.players.back().team=int(min_element(cnt.begin(),cnt.end())-cnt.begin());}
 tour.rev++;tourChanged();}
void teamAdd(const W&name){W n=clean(name);if(n.empty()||tour.started||tour.teams.size()>=64)return;tour.teams.push_back({n,(int)tour.teams.size()%8,-1,false});tour.rev++;tourChanged();}
void autoTeams(int count){ // snake order keeps teams balanced by seed
 int T=max(2,min(count,(int)tour.players.size()));while((int)tour.teams.size()<T)tour.teams.push_back({vx(71)+L" "+W(1,wchar_t(L'A'+tour.teams.size())),(int)tour.teams.size()%8,-1,false});
 for(int i=0;i<(int)tour.players.size();i++){int row=i/T,col=i%T;tour.players[i].team=row%2?T-1-col:col;}tour.rev++;tourChanged();}
// ---------- screens ----------
int gridCount=0,gridPage=0,gridSolo=-1;
bool drawGrid(float width);void gridOpen(int count);bool gridKey(int k);bool gridPick(int x,int y);
bool orgMore=false; // the organizer's less common settings, shown on request
int orgTab=0,orgPage=0,matchFilter=0,bracketStage=0,specPage=0,specRotate=15,specScale=0,specFormal=0;long long specTurn=0;
int followTeam=-1,followPlayer=-1;
void orgButton(int k,W t,float x,float y,float w,float h,bool on=false,float sz=13){button(TT+k,t,x,y,w,h,on,sz);}
void chip(W label,float x,float y,float w){txt(label,x,y,w,18,11,gray);}
void gameCard(int gi,float x,float y,float w); // the operator's card (two lines, readable buttons)
void gameRow(int gi,float x,float y,float w,bool controls,float size){
 if(controls){gameCard(gi,x,y,w);return;}
 auto&g=tour.games[gi];int e=eff(tour,g);
 float bw=controls?44:40;if(controls)slab(x-6,y-3,w+12,34,(gi%2)?0x161b1f:0x1b2126,230,6); // one card per game
 txt(g.table?to_wstring(g.table):L"·",x,y,30,28,size,gold,1,true);
 txt(boutLabel(g.bout)+(teamMode(tour)?L" · "+to_wstring(g.board+1):L""),x+32,y,controls?150:w*.3f,28,max(12.f,size-3),gray);
 float nx=x+(controls?186:w*.3f+36),nw=controls?(w-186-5*bw-12)/2:(w-nx+x-90)/2;
 float ax=nx,bx=nx+nw,cw=nw-4;if(controls){bool aFirst=g.seat(0)==g.a;dot(ax+6,y+14,5,aFirst?0xf2ead8:0x1a1d22,aFirst?0x2a2f36:0x9aa3ad,1);dot(bx+6,y+14,5,aFirst?0x1a1d22:0xf2ead8,aFirst?0x9aa3ad:0x2a2f36,1);ax+=16;bx+=16;cw-=16;} // ○ first mover, ● second mover
 if(controls&&teamMode(tour)&&g.result<0){orgButton(9000+gi*2,who(g.a),ax,y,cw,28,false,13);orgButton(9001+gi*2,who(g.b),bx,y,cw,28,false,13);}
 else{txt(who(g.a),ax,y,cw,28,size,e==0||e==3?mint:ink,0,e==0||e==3);txt(who(g.b),bx,y,cw,28,size,e==2||e==4?mint:ink,0,e==2||e==4);}
 if(g.digital)txt(L"⚡",nx-16,y,16,28,size-2,eyeBlue,1);
 if(controls){static const wchar_t* lab[]={L"1–0",L"½–½",L"0–1",L"+−",L"−+"};for(int k=0;k<5;k++)orgButton(100000+gi*5+k,lab[k],x+w-5*bw+k*bw,y,bw-3,28,g.result==k,13);}
 else txt(resText(e),x+w-90,y,90,28,size,e<0?gray:mint,1,true);
}

extern bool remoteView;float cardH(){return 60;}
void gameCard(int gi,float x,float y,float w){
 auto&g=tour.games[gi];int e=eff(tour,g);
 slab(x-6,y-3,w+12,cardH(),(gi%2)?0x161b1f:0x1b2126,235,7);
 if(gi==tourFxGame&&now()-tourFxAt<1200){float t=(now()-tourFxAt)/1200.f;slabEdge(x-6,y-3,w+12,cardH(),mint,.6f+2.4f*(1-t),7);} // a recorded result glows, then settles
 W head=(g.table?fillIn(wy(Y_TABLE),{{L"{t}",g.table}})+L"   ·   ":W())+boutLabel(g.bout)+(teamMode(tour)?L"   ·   "+to_wstring(g.board+1):L"");
 txt(head,x,y,w-360,20,12,gray);
 bool here=gi==localMid,live=here&&!st.end; // scheduled, being played, or completed, said in words
 txt(live?wy(Y_INPROGRESS):g.result>=0?wx(X_DONE):wy(Y_SCHEDULED),x+w-350,y,166,22,12,live?mint:g.result>=0?gold:gray,2,live);
 if(g.digital)txt(L"⚡  Kralle Link",x+w-176,y,176,22,12,eyeBlue,2);
 else if(here)orgButton(500000+gi,L"▶  "+wy(Y_RETURNMATCH),x+w-176,y-1,176,24,true,12);
 else if(!remoteView&&g.result<0&&ready(tour,g)&&(localMid<0||st.end))orgButton(500000+gi,L"▶  "+wy(Y_PLAYMATCH),x+w-176,y-1,176,24,true,12);
 float ly=y+27;bool aFirst=g.seat(0)==g.a;bool aWon=e==0||e==3,bWon=e==2||e==4;
 if(forfeitAsk==gi&&g.result<0){ // a forfeit: who wins, said with names
  txt(wy(Y_R_FORFEITQ),x,ly,300,28,12,gold,0,false,true);
  orgButton(100000+gi*5+3,who(g.a),x+306,ly,150,28,false,13);orgButton(100000+gi*5+4,who(g.b),x+462,ly,150,28,false,13);orgButton(399999,tr(29),x+618,ly,w-618,28,false,12);return;}
 auto person=[&](int p,float px,bool won){if(teamMode(tour)&&g.result<0)orgButton(9000+gi*2+(p==g.b),who(p),px,ly,150,28,false,13);
  else txt((won?L"✓ ":W())+who(p),px,ly,150,28,16,won?mint:ink,0,won);};
 person(g.a,x,aWon);txt(tourSide(aFirst?0:1),x+152,ly,54,28,11,gray);
 orgButton(100000+gi*5,wy(Y_R_WIN),x+208,ly,64,28,g.result==0,13);
 txt(L"–",x+274,ly,20,28,15,gray,1);
 person(g.b,x+298,bWon);txt(tourSide(aFirst?1:0),x+450,ly,54,28,11,gray);
 orgButton(100000+gi*5+2,wy(Y_R_WIN),x+506,ly,64,28,g.result==2,13);
 if(teamMode(tour)||!isElim(tour.bouts[g.bout]))orgButton(100000+gi*5+1,tr(13),x+578,ly,80,28,g.result==1,13); // a knockout game needs a winner: no Draw button to be refused
 orgButton(300000+gi,wy(Y_R_FORFEIT),x+664,ly,w-664,28,g.result==3||g.result==4,12);
}
void poolTable(int p,float x,float y,float w,int rows,float size){
 refresh();bool team=teamMode(tour);txt(groupName(p),x,y,w*.5f,26,size+1,gold,0,true);
 txt(team?wx(X_MATCHPTS):vx(31),x+w*.46f,y-4,w*.19f,34,max(11.f,size-3),gray,2,false,true);txt(team?wx(X_BOARDPTS):L"SB",x+w*.65f,y-4,w*.17f,34,max(11.f,size-3),gray,2,false,true);txt(L"W-D-L",x+w*.82f,y,w*.18f,26,max(11.f,size-3),gray,2);y+=size*2.2f;
 int k=0;for(auto&r:poolRows(tour,R,p)){if(k>=rows)break;bool lead=R.done.size()>(size_t)p&&R.done[p]&&k<tour.advance;
  if(k%2==0)slab(x-4,y,w+8,size*1.6f,0x171c20,200,4);
  txt(to_wstring(++k)+L".  "+entrantName(r.e),x,y,w*.46f,size*1.6f,size,lead?mint:ink,0,lead);txt(pts(r.pts),x+w*.46f,y,w*.19f,size*1.6f,size,mint,2,true);
  txt(team?pts(r.bp):pts(r.sb),x+w*.65f,y,w*.17f,size*1.6f,size,gray,2);txt(to_wstring(r.w)+L"-"+to_wstring(r.d)+L"-"+to_wstring(r.l),x+w*.82f,y,w*.18f,size*1.6f,size,gray,2);y+=size*1.75f;}
}
vector<int> stageList(){vector<int> v;bool has[6]={};for(auto&b:tour.bouts)has[b.stage]=true;if(has[ST_POOL])v.push_back(ST_POOL);if(has[ST_MAIN])v.push_back(ST_MAIN);if(has[ST_LOWER])v.push_back(ST_LOWER);if(has[ST_GRAND]||has[ST_THIRD])v.push_back(ST_GRAND);return v;}
W stageName(int s){return s==ST_POOL?wx(X_GROUPS):s==ST_MAIN?(tour.mode==1?wx(X_UPPER):wx(X_BRACKET)):s==ST_LOWER?wx(X_LOWER):wx(X_FINAL);}
void boutBox(int b,float x,float y,float w,float h,float size){ // one bout in a bracket: two entrants, the winner lit, a dual's team score
 int o=R.out[b];slab(x,y,w,h,0x171c20,240,6);slabEdge(x,y,w,h,o==0||o==1?mint:lineC,1.2f,6);
 for(int s:{0,1}){int e=R.ent[b][s];bool wn=o==s;C c=e==EMPTY?gray:wn?mint:ink;
  if(teamMode(tour)&&e>=0)box(x+3,y+3+s*h/2,4,h/2-6,teamColors[tour.teams[e].color]);
  txt(entrantName(e),x+10,y+s*h/2,w-(teamMode(tour)?54:16),h/2,size,c,0,wn);
  if(teamMode(tour)&&!tour.bouts[b].games.empty()){auto sc=dualScore(b);txt(pts(s?sc.second:sc.first),x+w-44,y+s*h/2,40,h/2,size,c,2,true);}}
 ln(x+6,y+h/2,x+w-6,y+h/2,lineC,1);
}
void drawBracket(int stage,float x,float y,float w,float h,float size,int page){
 refresh();
 if(stage==ST_POOL){int P=poolsOf(tour),cols=P<=1?1:2;float cw=w/cols;int rows=P<=2?1:(P+1)/2;float rh=h/max(1,rows);
  for(int p=0;p<P;p++)poolTable(p,x+(p%cols)*cw,y+(p/cols)*rh,cw-20,int(rh/(size*1.7f))-2,size);return;}
 vector<int> stages=stage==ST_GRAND?vector<int>{ST_GRAND,ST_RESET,ST_THIRD}:vector<int>{stage};
 map<pair<int,int>,vector<int>> cols;int maxRound=-1;
 for(int b=0;b<(int)tour.bouts.size();b++){auto&B=tour.bouts[b];if(find(stages.begin(),stages.end(),B.stage)==stages.end())continue;
  if(B.stage==ST_RESET&&R.out[b]==3)continue;int col=stage==ST_GRAND?(B.stage==ST_THIRD?0:B.stage-ST_GRAND):B.round;cols[{col,0}].push_back(b);maxRound=max(maxRound,col);}
 if(maxRound<0||cols[{0,0}].empty())return;int ncol=maxRound+1;float cw=min(w/ncol,size*24);x+=(w-cw*ncol)/2; // columns no wider than their cards need
 int firstCount=cols[{0,0}].size();int perPage=max(1,int(h/ (size*3.6f)));int pages=(firstCount+perPage-1)/perPage;page=pages?page%pages:0;
 map<int,pair<float,float>> anchors;float base=min(h/min(perPage,firstCount),size*6.5f),top=(h-base*min(perPage,firstCount))/2; // rows no taller than needed, centred
 for(int c=0;c<ncol;c++){auto&v=cols[{c,0}];int cnt=v.size();if(!cnt)continue;
  if(stage!=ST_GRAND)txt(boutLabel(v[0]),x+c*cw,y+max(0.f,top-30),cw-12,22,size-1,gold,0,true); // the round name sits just above its cards
  float scale_=float(firstCount)/cnt; // later rounds sit between the bouts that feed them
  int lo=int(page*perPage/scale_),hi=int(min<float>(cnt,(page+1)*perPage/scale_+.999f));
  float slot=base*scale_;
  for(int i=lo;i<hi&&i<cnt;i++){float by=y+top+(i-lo)*slot+slot/2-size*1.6f;if(by+size*3.2f>y+h+4)break;
   if(stage==ST_GRAND)txt(boutLabel(v[i]),x+c*cw,by-24,cw-12,22,size-3,gold,0,true);
   float ax=x+c*cw,ay=by+size*1.6f;anchors[v[i]]={ax+cw-18,ay};
   for(int s:{0,1}){int src=tour.bouts[v[i]].src[s];if(src<0||!anchors.count(src/2))continue;
    auto [u,vv]=anchors[src/2];if(u>=ax)continue;float ty=ay+(s?1:-1)*size*.76f;C col=src%2?magma:R.out[src/2]<0?lineC:mint;
    ln(u,vv,ax-9,vv,col,1.6f);ln(ax-9,vv,ax-9,ty,col,1.6f);ln(ax-9,ty,ax,ty,col,1.6f);dot(ax-9,ty,2,col);}
   boutBox(v[i],x+c*cw,by,cw-18,size*3.2f,size);}}
 if(pages>1)txt(to_wstring(page+1)+L" / "+to_wstring(pages),x+w-80,y+h,80,22,12,gray,2);
}
void organizer();void linkTab();extern HWND specWnd;
void spectatorPage(float VW,float S,bool chrome);
void specWindowToggle();
// ---------- Quick setup: four short steps for a first-time organizer; the full organizer stays one click away ----------
extern bool remoteView;bool quickSetup=true,qMore=false;int qStep=0;int aiAddLevel=2;long long koDrawAt=0;bool localAuto=false,aiHeld=false;
// an unfinished tournament is never lost without asking; ordinary navigation keeps it as it is
int confirmFor=0;W confirmPath; // confirmFor: 1 new tournament, 2 open a file, 3 a dropped file, 4 closing Kralle
bool tourActive(){return !tour.players.empty()&&!(tour.started&&champion()>=0);}
bool tourAtRisk(){return tourActive()&&!remoteView&&autosavePath.empty()&&tour.rev!=savedRev;}
void confirmOverlay(){
 #ifdef PROBE_BUILD
 textBoxes.clear(); // tests: only this screen's text counts, not the covered one behind it
 #endif

 hits.clear();box(0,0,1260,810,0x07070a,215); // nothing behind the question can be pressed
 float x=330,y=230,w=600,h=330;slab(x,y,w,h,0x16141a,252,14);slabEdge(x,y,w,h,gold,2,14);
 txt(L"⚠  "+wy(Y_CF_TITLE),x+28,y+22,w-56,40,21,gold,0,true);
 txt(wy(confirmFor==4?Y_CF_CLOSE:confirmFor==1?Y_CF_NEW:Y_CF_OPEN),x+28,y+74,w-56,110,16,ink,0,false,true);
 orgButton(9300,L"✓  "+wy(Y_CF_SAVE),x+28,y+200,w-56,48,true,16);
 orgButton(9301,wy(Y_CF_DISCARD),x+28,y+258,(w-66)/2,44,false,14);orgButton(9302,tr(29),x+38+(w-66)/2,y+258,(w-66)/2,44,false,14);
}

const int quickTimes[]={0,10,11,12,14,15,17}; // unlimited, 3+2, 5+3, 10 min, 15+10, 30+20, 5 min + 30 s byoyomi (shogi)
W qTime(int m){if(m==0)return tr(21);TC c=tcOf(m);return secs(c.base)+(c.base>=60&&c.base%60==0?L"′":W())+(c.inc?L" + "+to_wstring(c.inc):W())+(c.byo?L" + "+to_wstring(c.byo)+L"″":W());}
void quickPanel(){
 const W steps[]={wy(Y_QS_S1),wy(Y_QS_S2),wy(Y_QS_S3),wy(Y_QS_S4)};
 txt(wy(Y_QS_TITLE),36,74,500,44,22,mint,0,true);
 txt(fillIn(wy(Y_QS_STEP),{{L"{n}",qStep+1}}),540,74,300,44,14,gray,0);
 orgButton(9190,L"⚙  "+wy(Y_QS_ADV),1004,76,220,40,false,13);
 for(int i=0;i<4;i++){float x=36+i*298;orgButton(9101+i,to_wstring(i+1)+L"   "+steps[i],x,124,290,42,qStep==i,14);}
 float y=186;
 txt(steps[qStep],36,y,1188,40,24,ink,0,true);y+=52;
 if(qStep==0){ // the game: a big card each, with one of its pieces
  const char shown[]={'N','K','K'};
  for(int i=0;i<3;i++){float x=36+i*400;orgButton(24+i,L"",x,y,388,250,tour.game==i,14);piece(i,shown[i],false,x+134,y+26,120);
   txt(tr(i+1),x,y+160,388,60,26,tour.game==i?bg:ink,1,true);}
 }else if(qStep==1){ // the format: what happens to a player, in one sentence
  const W modes[]={vx(25),wx(X_BLOOD),wx(X_GAUNTLET),wx(X_DUALS)};const int shortD[]={Y_QK_KO,Y_QK_BR,Y_QK_GA,Y_QK_DU},longD[]={Y_KO_DESC,Y_BR_DESC,Y_GA_DESC,Y_DU_DESC};
  for(int i=0;i<4;i++){float x=36+(i%2)*600,yy=y+(i/2)*124;bool on=tour.mode==i;orgButton(20+i,L"",x,yy,588,112,on,14);
   txt(modes[i],x+20,yy+10,548,40,21,on?bg:mint,0,true);txt(wy(shortD[i]),x+20,yy+50,548,52,16,on?bg:ink,0,false,true);}
  float yy=y+256;orgButton(9120,(qMore?L"▾  ":L"▸  ")+wy(Y_QS_MORE),36,yy,320,36,qMore,13);
  if(qMore){W t=wy(longD[tour.mode])+L"\n"+(tour.mode<=1?wy(Y_QS_DRAWKO):tour.mode==2?wy(Y_QS_DRAWGA):wx(X_TBTEAM))+L"\n"+wy(Y_QS_REST);
   slab(36,yy+44,1188,140,0x15151d,255,8);txt(t,50,yy+50,1160,128,14,ink,0,false,true);}
 }else if(qStep==2){ // the players, and for Duals the teams. headings, note and lists each have their own band, nothing overlaps
  bool team=teamMode(tour);int N=(int)tour.players.size();
  orgButton(50,L"+  "+wy(Y_ADDPLAYERS),36,y,260,44,true,15);orgButton(9130,L"⚡  "+wy(Y_QS_INVITE),306,y,330,44,false,13);
  if(team){orgButton(54,L"+  "+wx(X_ADDTEAM),760,y,200,44,false,13);orgButton(55,wy(Y_QS_TEAMAUTO),968,y,256,44,false,13);}
  y+=54;txt(vx(22)+L"  ("+to_wstring(N)+L")",36,y,team?700:1188,30,17,gold,0,true);
  if(team)txt(vx(23)+L"  ("+to_wstring(tour.teams.size())+L")",760,y,464,30,17,gold,0,true);
  y+=32;txt(L"ⓘ  "+wy(Y_QS_READYALL)+(N%2?L"  "+wy(Y_QS_REST):W()),36,y,1188,38,13,gray,0,false,true);y+=44;
  const int rows=7;int cols=team?2:3,per=cols*rows,pages=max(1,(N+per-1)/per);orgPage=min(orgPage,pages-1);float cw=team?350.f:392.f;
  for(int i=orgPage*per;i<N&&i<(orgPage+1)*per;i++){int s=i-orgPage*per;float x=36+(s/rows)*(cw+8),yy=y+(s%rows)*36;auto&p=tour.players[i];
   if(s%2==0)box(x-4,yy-2,cw,34,0xffffff,8);txt(to_wstring(i+1)+L".  "+who(i)+(team&&p.team>=0&&p.team<(int)tour.teams.size()?L"   ·  "+tour.teams[p.team].name:W()),x,yy,cw-50,30,15,ink);
   orgButton(1000+i*8+3,L"×",x+cw-46,yy,36,30,false,15);}
  if(pages>1){float py=y+rows*36+4;orgButton(52,L"‹",36,py,44,32,false,16);txt(to_wstring(orgPage+1)+L" / "+to_wstring(pages),84,py,70,32,13,gray,1);orgButton(53,L"›",158,py,44,32,false,16);}
  {float py=y+rows*36+4;orgButton(9160,L"+  "+wy(Y_ADDAI),222,py,230,32,false,13);orgButton(9161,L"‹",460,py,34,32,false,15); // Kralle's engines can take part
   txt(fillIn(wy(Y_AILEVEL),{{L"{n}",aiAddLevel}}),496,py,150,32,13,ink,1);orgButton(9162,L"›",648,py,34,32,false,15);}
  if(team){float tx=760;int shownT=min<int>((int)tour.teams.size(),rows);
   for(int t=0;t<shownT;t++){auto&TT_=tour.teams[t];int cnt=0;for(auto&p:tour.players)cnt+=p.team==t;
    box(tx,y+t*36+7,16,16,teamColors[TT_.color]);txt(TT_.name+L"  ("+to_wstring(cnt)+L")",tx+24,y+t*36,380,30,15,ink);orgButton(6000+t*4+1,L"×",tx+420,y+t*36,36,30,false,15);}
   if((int)tour.teams.size()>shownT)txt(L"+ "+to_wstring(tour.teams.size()-shownT),tx+24,y+rows*36,200,28,13,gray);}
 }else{ // time limit, a summary, and start
  int n=0;for(int i=0;i<7;i++){int m=quickTimes[i];if(tcOf(m).byo&&tour.game!=SHOGI)continue;TC c=tcOf(m);
   W t=qTime(m);(void)c;
   orgButton(9140+i,t,36+n*168,y,160,56,tour.tm==m,17);n++;}
  y+=80;const W modes[]={vx(25),wx(X_BLOOD),wx(X_GAUNTLET),wx(X_DUALS)};
  slab(36,y,1188,150,0x15151d,255,10);
  txt(tr(tour.game+1)+L"   ·   "+modes[tour.mode],56,y+14,1140,40,22,mint,0,true);
  txt(vx(22)+L": "+to_wstring(tour.players.size())+(teamMode(tour)?L"   ·   "+vx(23)+L": "+to_wstring(tour.teams.size()):W())+L"   ·   "+tr(20)+L": "+qTime(tour.tm),56,y+58,1140,34,16,ink);
  txt(L"ⓘ  "+wy(tour.mode<=1?Y_QS_DRAWKO:tour.mode==2?Y_QS_DRAWGA:Y_DU_DESC),56,y+96,1140,46,14,gray,0,false,true);
 }
 // footer: back, continue, and on the last step the start button with the reason it cannot start yet
 if(qStep>0)orgButton(9110,L"‹  "+tr(19),36,690,200,48,false,16);
 if(qStep<3)orgButton(9111,wy(Y_CONTINUE)+L"  ›",940,690,284,48,true,17);
 else{auto why=startInfo(tour);bool ok=!why.problem;orgButton(56,L"▶  "+wx(X_START),940,690,284,48,ok,17);
  float fx=why.fix&&why.problem>=2&&why.problem<=3?170:0;txt(startWhy(why),250,688,680-fx,52,13,ok?mint:red,0,false,true);
  if(fx)orgButton(59,fillIn(wy(Y_FIXGROUPS),{{L"{g}",why.fix}}),936-fx,694,fx-12,40,false,13);}
}
void organizer(){
 #ifdef PROBE_BUILD
 textBoxes.clear(); // tests: only this screen's text counts, not the covered one behind it
 #endif

 if(recoveryFailed()){tourMsg=X_BADFILE;tourMsgAt=now();}refresh();hits.clear();box(0,0,1260,810,obsidian,236);slab(16,14,1228,782,panel,252,18);slabEdge(16,14,1228,782,magma,1.5f,18,190);
 txt(tour.title.empty()?vx(21):tour.title,36,20,250,44,24,mint,0,true);
 const W tabs[]={wx(X_SETUP),wx(X_MATCHES),wx(X_BRACKET),vx(30),wx(X_LINK)};
 for(int i=0;i<5;i++)orgButton(1+i,tabs[i],290+i*124,24,118,38,orgTab==i,14);
 orgButton(12,vx(35),920,24,150,38,false,12);orgButton(0,tr(19),1080,24,150,38,false,15);
 if(now()-tourMsgAt<6000&&tourMsg>=0){slab(36,752,1188,34,0x2a0e10,245,8);txt(L"⚠  "+wx(tourMsg)+(tourMsg==X_DEPENDS&&conflictBout>=0&&conflictBout<(int)tour.bouts.size()?L"  ("+boutLabel(conflictBout)+L")":L""),46,752,1170,34,13,ink,0,true);}
 bool team=teamMode(tour);
 if(orgTab==0){
  if(quickSetup&&!tour.started&&!remoteView){quickPanel();return;}
  // the four formats, and what the chosen one means
  const W modes[]={vx(25),wx(X_BLOOD),wx(X_GAUNTLET),wx(X_DUALS)};const int descs[]={Y_KO_DESC,Y_BR_DESC,Y_GA_DESC,Y_DU_DESC};
  for(int i=0;i<4;i++)orgButton(20+i,modes[i],36+i*160,76,154,40,tour.mode==i,16);
  orgButton(13,vx(55),700,76,128,40,false,13);orgButton(14,vx(62),834,76,96,40,false,13);orgButton(15,vx(63),936,76,96,40,false,13);orgButton(16,wx(X_TEMPLATE),1038,76,186,40,false,13);
  slab(36,124,1188,50,0x15151d,255,8);txt(wy(descs[tour.mode]),48,124,1164,50,14,ink,0,false,true);
  // the essentials: readable labels, controls of one height
  float x=36,y=184;auto opt=[&](W label,float w){txt(label,x,y,w+16,20,13,gray);float bx=x;x+=w+18;return bx;};
  bool groups=tour.mode==2||tour.mode==3;
  {float bx=opt(wy(Y_GAMEKIND),252);for(int i=0;i<3;i++)orgButton(24+i,tr(i+1),bx+i*84,y+22,80,34,tour.game==i,13);}
  {float bx=opt(tr(20),130);orgButton(27,tour.tm?[]{W t=secs(tcOf(tour.tm).base);if(tcOf(tour.tm).inc)t+=L" + "+to_wstring(tcOf(tour.tm).inc);if(tcOf(tour.tm).byo)t+=L" + "+to_wstring(tcOf(tour.tm).byo)+L"″";return t;}():tr(21),bx,y+22,130,34,false,13);}
  {float bx=opt(wx(X_BOARDS),112);orgButton(39,L"−",bx,y+22,36,34,false,16);txt(tour.boards?to_wstring(tour.boards):L"∞",bx+36,y+22,40,34,16,ink,1,true);orgButton(40,L"+",bx+76,y+22,36,34,false,16);}
  if(groups){float bx=opt(wx(X_GROUPS),112);orgButton(30,L"−",bx,y+22,36,34,false,16);txt(to_wstring(tour.pools),bx+36,y+22,40,34,16,ink,1,true);orgButton(31,L"+",bx+76,y+22,36,34,false,16);
   bx=opt(wx(X_ADVANCE),172);for(int k=0;k<4;k++){int a=vector<int>{0,1,2,4}[k];orgButton(32+k,to_wstring(a),bx+k*44,y+22,40,34,tour.advance==a,14);}}
  if(tour.mode!=1){float bx=opt(wx(X_THIRD),80);orgButton(36,tour.third?L"✓":L"—",bx,y+22,80,34,tour.third,15);}
  if(team){float bx=opt(wx(X_TEAMSIZE),112);orgButton(41,L"−",bx,y+22,36,34,false,16);txt(to_wstring(tour.teamSize),bx+36,y+22,40,34,16,ink,1,true);orgButton(42,L"+",bx+76,y+22,36,34,false,16);}
  // what those controls mean, right under them
  W help=groups?wy(Y_GROUP_EXPL)+L"  "+wx(X_ADVANCE)+L": "+wy(Y_ADV_EXPL):wy(Y_BYE_EXPL);
  txt(L"ⓘ  "+help,36,y+62,1188,22,12,gray,0,false,true);
  // Kralle Link games stay in sight; everything else waits behind "More settings"
  y=272;orgButton(44,L"⚡  "+wx(X_PLAYLINK)+(tour.link?L"  ✓":L"  —"),36,y,260,34,tour.link,13);
  orgButton(58,wy(orgMore?Y_HIDEADV:Y_ADVANCED),306,y,210,34,orgMore,13);if(!tour.started)orgButton(9191,L"‹  "+wy(Y_QS_TITLE),526,y,220,34,false,13);
  if(orgMore){x=36;y=316;
   float bx=opt(wx(X_LIVEVIS),190);const int vis[]={X_EVERYONE,X_SPECONLY,X_NOBODY};orgButton(45,wx(vis[tour.watch]),bx,y+22,190,34,false,13);
   bx=opt(wx(X_RECOVERY),230);orgButton(46,autosavePath.empty()?L"—":std::filesystem::path(autosavePath).filename().wstring(),bx,y+22,230,34,!autosavePath.empty(),12);
   if(tour.mode==2){bx=opt(wx(X_SCORING),150);const wchar_t* sc[]={L"1 · ½ · 0",L"3 · 1 · 0",L"2 · 1 · 0"};orgButton(37,sc[tour.scoring],bx,y+22,150,34,false,14);
    bx=opt(wx(X_TIEBREAKS),120);orgButton(38,L"▸ "+to_wstring(tour.tiebreak+1),bx,y+22,120,34,false,14);}
   if(team){bx=opt(wx(X_DUALTIE),190);orgButton(43,tour.tieDual?wx(X_ORGDECIDES):wx(X_TOPBOARD),bx,y+22,190,34,false,12);}
   orgButton(47,wx(X_IMPORT),x,y+22,110,34,false,12);orgButton(48,wx(X_EXPORT),x+116,y+22,110,34,false,12);orgButton(49,wx(X_PRINT),x+232,y+22,100,34,false,12);
   W note=tour.mode==2?wy(Y_SCORE_EXPL)+L"  "+wx(X_TB0+tour.tiebreak):team?wx(X_TBTEAM):W();
   if(!note.empty())txt(L"ⓘ  "+note,36,y+60,1188,34,12,gray,0,false,true);}
  // participants: two readable columns, or players beside their teams
  float px=36,py=orgMore?412:318;int N=tour.players.size();
  int rows=max(3,int((676-(py+64))/34)),cols=team?1:2,per=rows*cols,pages=max(1,(N+per-1)/per);orgPage=min(orgPage,pages-1);
  txt(vx(22)+L"  ("+to_wstring(N)+L")",px,py,200,34,18,ink,0,true);
  if(!tour.started){orgButton(50,L"+  "+vx(27),px+200,py,160,34,true,14);orgButton(51,wx(X_SHUFFLE),px+366,py,150,34,false,13);}
  if(pages>1){float q=team?px+522:px+530,bw=team?34:40,lw=team?50:64; // beside the teams the pager stays narrow, clear of their heading
   orgButton(52,L"‹",q,py,bw,34,false,16);txt(to_wstring(orgPage+1)+L" / "+to_wstring(pages),q+bw,py,lw,34,13,gray,1);orgButton(53,L"›",q+bw+lw,py,bw,34,false,16);}
  for(int c=0;c<cols;c++){float cx=px+c*600; // column headings say what the small buttons do
   if(N>c*rows)txt(tour.started?W():wy(Y_COLHELP),cx+250,py+38,340,20,11,gray,0);} /* only over a column that has players */
  for(int i=orgPage*per;i<N&&i<(orgPage+1)*per;i++){auto&p=tour.players[i];int slot=i-orgPage*per;float cx=px+(slot/rows)*600,ry=py+60+34*(slot%rows);
   if(slot%2==0)box(cx-6,ry-2,588,34,0xffffff,8);
   txt(to_wstring(i+1)+L".",cx,ry,34,30,13,gray);txt(p.name,cx+36,ry,210,30,15,p.out||!p.here?gray:ink,0,!p.out&&p.here);
   int base=1000+i*8;float bx=cx+250;
   if(!tour.started){orgButton(base,p.here?L"✓":L"·",bx,ry,40,30,p.here,14);bx+=46;}
   if(team){bool cap=p.team>=0&&p.team<(int)tour.teams.size()&&tour.teams[p.team].captain==i;
    orgButton(base+1,p.team>=0&&p.team<(int)tour.teams.size()?tour.teams[p.team].name:L"—",bx,ry,140,30,false,12);if(p.team>=0&&p.team<(int)tour.teams.size())box(bx+3,ry+5,4,20,teamColors[tour.teams[p.team].color]);bx+=146;
    orgButton(base+5,cap?L"★":L"☆",bx,ry,36,30,cap,14);bx+=42;}
   if(!tour.started){orgButton(base+2,L"↑",bx,ry,36,30,false,14);bx+=42;orgButton(base+3,L"×",bx,ry,36,30,false,15);}
   else orgButton(base+4,vx(33),bx,ry,120,30,p.out,12);}
  // teams
  if(team){float tx=700,ty=py;txt(vx(23)+L"  ("+to_wstring(tour.teams.size())+L")",tx,ty,170,34,18,ink,0,true);
   if(!tour.started){orgButton(54,L"+  "+wx(X_ADDTEAM),tx+170,ty,160,34,true,13);orgButton(55,vx(50),tx+336,ty,150,34,false,13);}
   float yy=ty+44;for(int t=0;t<(int)tour.teams.size()&&yy<640;t++){auto&T=tour.teams[t];int base=6000+t*4;
    orgButton(base,L"",tx,yy,30,30,false,10);box(tx+6,yy+7,18,16,teamColors[T.color]);
    int cnt=0;for(auto&p:tour.players)cnt+=p.team==t;
    txt(T.name+L"  ("+to_wstring(cnt)+L")",tx+38,yy,250,30,15,T.out?gray:ink);txt(T.captain>=0?L"★ "+who(T.captain):L"",tx+290,yy,140,30,12,gold);
    if(!tour.started)orgButton(base+1,L"×",tx+440,yy,36,30,false,15);else orgButton(base+2,vx(33),tx+404,yy,120,30,T.out,12);yy+=34;}}
  // start
  if(!tour.started){auto why=startInfo(tour);bool ok=!why.problem;orgButton(56,L"▶  "+wx(X_START),940,690,284,48,ok,17);
   float fx=why.fix&&why.problem>=2&&why.problem<=3?170:0;txt(startWhy(why),36,688,890-fx,52,13,ok?mint:red,0); // the reason, in the organizer's own counts
   if(fx)orgButton(59,fillIn(wy(Y_FIXGROUPS),{{L"{g}",why.fix}}),936-fx,694,fx-12,40,false,13);}
 }else if(orgTab==1){
  if(!tour.started){txt(wx(X_START)+L"  →  "+wx(X_SETUP),36,100,600,40,16,gray);return;}
  int champ=champion();bool over=champ>=0;{static int seen=-1;if(over&&seen<0){tourFxAt=now();tourFxGame=-2;}seen=champ;} // the moment it ends
  const int filt[]={X_NOW,X_DONE,X_ALL};for(int i=0;i<3;i++)orgButton(60+i,wx(filt[i]),36+i*134,74,128,32,matchFilter==i,12);
  vector<int> list=matchFilter==0?nowPlaying():matchFilter==1?finished():vector<int>{};
  if(matchFilter==2){for(int i=0;i<(int)tour.games.size();i++)if(tour.games[i].bout>=0)list.push_back(i);}
  int per=team?6:8,pages=max(1,int(list.size()+per-1)/per);orgPage=min(orgPage,pages-1);
  if(now()-koDrawAt<9000)txt(wy(Y_KODRAW),446,72,pages>1?190:350,36,12,gold,0,true,true); // a knockout game drawn on this computer is played again
  else if(!over||matchFilter)txt(wy(team||tour.mode==2?Y_RECORDHELP:Y_RECORDHELPKO),446,72,pages>1?190:350,36,12,gray,0,false,true); // how to record a result, beside the filters
  if(pages>1){orgButton(52,L"‹",650,74,34,32,false,15);txt(to_wstring(orgPage+1)+L"/"+to_wstring(pages),684,74,60,32,12,gray,1);orgButton(53,L"›",744,74,34,32,false,15);}
  float y=124;int lastBout=-1;
  if(over&&matchFilter==0){ // a finished tournament says so, names the winner and leads to the placings
   float a=tourFxGame==-2?min(1.f,(now()-tourFxAt)/700.f):1.f;
   slab(36,y,760,150,0x2a1a10,int(140+110*a),14);slabEdge(36,y,760,150,gold,1+1.5f*a,14);
   if(a<1){float sx=36+760*a;ln(sx,y+4,sx-60,y+146,0xfff2c0,3,int(200*(1-a)));} // one light sweep, then still
   txt(L"★  "+vx(36),56,y+12,720,30,17,gold,0,true);txt(entrantName(champ),56,y+40,720,50,30,gold,0,true);
   txt(wy(Y_TOUR_DONE),56,y+92,460,48,13,ink,0,false,true);orgButton(9150,wy(Y_SHOWPLACINGS),530,y+96,250,40,true,14);y+=170;}
  else if(list.empty())txt(wy(matchFilter==1?Y_NORESULTS:Y_NOGAMES),36,y+10,760,40,16,gray,0,false,true);
  for(int k=orgPage*per;k<(int)list.size()&&k<(orgPage+1)*per;k++){int gi=list[k];auto&g=tour.games[gi];
   if(team&&g.bout!=lastBout){auto sc=dualScore(g.bout);auto&B=tour.bouts[g.bout];
    txt(teamName(B.mat[0])+L"   "+pts(sc.first)+L" – "+pts(sc.second)+L"   "+teamName(B.mat[1]),36,y,600,24,14,gold,0,true);
    if(isElim(B)&&R.out[g.bout]<0&&fabsf(sc.first-sc.second)<.01f){orgButton(40000+g.bout*2,L"▲ "+teamName(B.mat[0]),640,y,70,24,B.decide==0,10);orgButton(40001+g.bout*2,L"▲ "+teamName(B.mat[1]),714,y,70,24,B.decide==1,10);}
    y+=28;lastBout=g.bout;}
   if(y>648)break;gameRow(gi,36,y,760,true,15);y+=cardH()+8;}
  orgButton(9,L"↶  "+wy(Y_UNDOLAST),36,714,240,34,false,13);
  if(!over&&any_of(tour.players.begin(),tour.players.end(),[](auto&p){return p.ai>0;})){ // AI matches: start, pause, resume
   orgButton(9170,aiRun?L"❚❚  "+wy(Y_PAUSEAI):L"▶  "+wy(Y_RUNAI),288,714,240,34,aiRun,13);txt(wy(Y_AINOTE),540,704,256,52,11,gray,0,false,true);}
  float rx=830,yy;
  if(!over){txt(wx(X_ONDECK),rx,74,380,30,17,gold,0,true);yy=110;auto deck=onDeck();
   if(deck.empty())txt(wy(Y_NOONEWAITING),rx,yy,380,28,14,gray);
   for(int gi:deck){if(yy>410)break;auto&g=tour.games[gi];txt(who(g.a)+L"  —  "+who(g.b),rx,yy,250,28,15,ink);txt(boutLabel(g.bout),rx+250,yy,140,28,12,gray,2);yy+=31;}
   txt(wx(X_UPCOMING),rx,440,380,30,17,gold,0,true);yy=476;int shownUp=0;
   for(int b=0;b<(int)tour.bouts.size()&&yy<720;b++){int x=R.ent[b][0],c=R.ent[b][1];if(R.out[b]>=0||(x>=0&&c>=0)||(x==EMPTY||c==EMPTY))continue;
    txt(x<0&&c<0?wy(Y_WAITPREV):entrantName(x)+L"  —  "+entrantName(c),rx,yy,250,28,14,gray); /* both unknown: say it once */txt(boutLabel(b),rx+250,yy,140,28,12,gray,2);yy+=31;shownUp++;}
   if(!shownUp)txt(wy(Y_NOTHINGNEXT),rx,yy,380,28,14,gray);}
  else{txt(wy(Y_RECENT),rx,74,380,30,17,gold,0,true);yy=110;
   for(int gi:finished()){if(yy>700)break;auto&g=tour.games[gi];txt(who(g.a)+L"  "+resText(eff(tour,g))+L"  "+who(g.b),rx,yy,300,28,14,ink);txt(boutLabel(g.bout),rx+300,yy,90,28,11,gray,2);yy+=30;}}
 }else if(orgTab==2){
  if(!tour.started)return;auto sl=stageList();if(sl.empty())return;bracketStage=min(bracketStage,(int)sl.size()-1);
  for(int i=0;i<(int)sl.size();i++)orgButton(70+i,stageName(sl[i]),36+i*170,74,164,32,bracketStage==i,12);
  orgButton(52,L"‹",1110,74,34,32,false,15);orgButton(53,L"›",1150,74,34,32,false,15);
  drawBracket(sl[bracketStage],36,150,1188,590,13,orgPage);
 }else if(orgTab==3){
  if(!tour.started)return;int P=poolsOf(tour);
  if(P)drawBracket(ST_POOL,36,80,800,600,16,0);else txt(wy(Y_NOSTANDINGS),36,100,760,40,16,gray,0);
  if(P&&tour.advance>0)txt(L"■  "+wy(Y_ADVLEGEND),36,690,500,28,13,mint,0);
  float x=860;txt(wx(X_PLACEMENTS),x,80,360,32,18,gold,0,true);float y=120;
  for(auto [place,e]:placements()){txt(to_wstring(place)+L".",x,y,40,30,16,gold,0,true);txt(entrantName(e),x+44,y,300,30,16,place==1?gold:ink,0,place==1);y+=34;}
  int c=champion();if(c>=0){slab(x,y+10,360,64,0x2a1a10,250,12);txt(L"★  "+vx(36)+L":  "+entrantName(c),x+10,y+10,340,64,20,gold,1,true);}
  txt(team?wx(X_TBTEAM):tour.mode==2?wx(X_TB0+tour.tiebreak):wx(X_BYENOTE),x,560,360,80,11,gray,0,false,true);
  // the big screen: rotation, text size, formal or cinematic, and a second display
  chip(wx(X_ROTATION),x,650,170);const int rot_[]={0,8,15,30};for(int i=0;i<4;i++)orgButton(80+i,rot_[i]?to_wstring(rot_[i])+L"″":L"—",x+i*44,668,40,28,specRotate==rot_[i],11);
  chip(wx(X_TEXTSIZE),x+190,650,170);for(int i=0;i<3;i++)orgButton(84+i,vector<W>{L"A",L"A+",L"A++"}[i],x+190+i*56,668,52,28,specScale==i,11);
  orgButton(87,specFormal?wx(X_FORMAL):wx(X_CINEMATIC),x,704,170,30,false,11);orgButton(17,wx(X_SECONDSCREEN)+(specWnd?L"  ✓":L""),x+190,704,170,30,specWnd!=nullptr,11);
 }else linkTab();
}
// The big-screen display: read-only, no buttons, no credentials, nothing the organizer controls.
// VW is the virtual width for this screen's shape (810 high), so ultrawide and portrait-ish screens use their space.
// spectator pieces: one featured match, match tiles, the final podium
float specK=1;
void liveBoard(int gi,float x,float y,float w,float h); // defined after the board tiles (boards.h)
void featuredMatch(int gi,float x,float y,float w,float h){
 if(gi==localMid){liveBoard(gi,x,y,w,h);return;}
 auto&g=tour.games[gi];int e=eff(tour,g);bool aFirst=g.seat(0)==g.a;float K=specK;
 txt(tr(1+tour.game)+L"   ·   "+boutLabel(g.bout),x,y+10,w,40,22*K,gold,1,true);
 float cy=y+h*.36f;
 txt(who(g.a),x,cy,w*.42f,80,44*K,e==0||e==3?mint:ink,1,true);txt(tourSide(aFirst?0:1),x,cy+84,w*.42f,30,17*K,gray,1);
 txt(L"vs",x+w*.42f,cy+10,w*.16f,60,26*K,gold,1,true);
 txt(who(g.b),x+w*.58f,cy,w*.42f,80,44*K,e==2||e==4?mint:ink,1,true);txt(tourSide(aFirst?1:0),x+w*.58f,cy+84,w*.42f,30,17*K,gray,1);
 if(e<0){float p=.5f+.5f*sinf(now()/400.f);dot(x+w/2-70,y+h-60,7,mint,mint,1,int(120+120*p));txt(wy(Y_INPROGRESS),x+w/2-56,y+h-76,260,32,18*K,mint,0,true);}
 else txt(resText(e),x,y+h-80,w,40,28*K,gold,1,true);
}
void matchTile(int gi,float x,float y,float w,float h){
 auto&g=tour.games[gi];int e=eff(tour,g);float K=specK;slab(x,y,w,h,0x14181c,245,12);slabEdge(x,y,w,h,e<0?accent():gold,1.2f,12);
 txt(boutLabel(g.bout)+(g.table?L"   ·   "+fillIn(wy(Y_TABLE),{{L"{t}",g.table}}):W()),x+14,y+8,w-28,24,13*K,gray);
 float ny=y+h*.30f,nh=min(46.f,h*.3f);
 txt(who(g.a),x+14,ny,w*.44f,nh,22*K,e==0||e==3?mint:ink,0,true);txt(L"vs",x+w*.44f,ny,w*.12f,nh,15*K,gold,1);txt(who(g.b),x+w*.56f,ny,w*.44f-14,nh,22*K,e==2||e==4?mint:ink,2,true);
 bool sched=e<0&&localMid>=0&&gi!=localMid&&!g.digital; // one game at a time on this computer: the others wait
 txt(e<0?wy(sched?Y_SCHEDULED:Y_INPROGRESS):resText(e),x+14,y+h-36,w-28,28,14*K,sched?gray:e<0?mint:gold,1,e>=0);
}
void podium(float VW){ // the final placings: first in the middle and highest, then second and third
 float K=specK;auto pl=placements();int c=champion();
 txt(wx(X_PLACEMENTS),0,96,VW,44,26*K,gold,1,true);
 float a=tourFxGame==-2?min(1.f,(now()-tourFxAt)/900.f):1.f; // the steps rise once
 const float hs[3]={300,210,160};const int order[3]={1,0,2};float bw=280,gap=26,cx=VW/2;
 for(int k=0;k<3;k++){int place=order[k]+1;int who_=-1;for(auto [p,e]:pl)if(p==place){who_=e;break;}if(place==1)who_=c;if(who_<0&&place>1)continue;
  float bx=cx+(k-1)*(bw+gap)-bw/2,hh=hs[place-1]*a,by=700-hh;
  slab(bx,by,bw,hh,place==1?0x2a1a10:0x16181c,250,10);slabEdge(bx,by,bw,hh,place==1?gold:accent(),place==1?2.5f:1.2f,10);
  txt(to_wstring(place),bx,by+10,bw,60,44*K,place==1?gold:gray,1,true);
  txt(entrantName(who_),bx-30,by-70,bw+60,60,(place==1?32:24)*K,place==1?gold:ink,1,true);
  if(place==1)txt(L"★  "+vx(36),bx,by-112,bw,36,18*K,gold,1,true);}
 float y=716;W rest;for(auto [p,e]:pl)if(p>3)rest+=(rest.empty()?W():L"     ")+to_wstring(p)+L".  "+entrantName(e);
 if(!rest.empty())txt(rest,40,y,VW-80,40,16*K,ink,1,false,true);
}
int specShown=-1;long long specFadeAt=0;
// a tournament game played on this computer. The board keeps the game; the result comes only from its end.
void localBegin(int gi,bool automatic){
 if(gi<0||gi>=(int)tour.games.size()||remoteView)return;auto&g=tour.games[gi];if(!ready(tour,g)||g.result>=0||g.digital)return;
 TC tc=tcOf(tour.tm);tick();park();int ns=nextSide;nextSide=0;reset(tour.game,1);nextSide=ns;
 activeTime=tc.base>0||tc.byo>0;leftMs[0]=leftMs[1]=tc.base*1000LL;inc=tc.inc*1000;period=tc.byo*1000LL;stamp=0;
 tree[0].clk[0]=leftMs[0];tree[0].clk[1]=leftMs[1];matchTime=activeTime?secs(tc.base)+(tc.inc?L" + "+to_wstring(tc.inc):L"")+(tc.byo?L" + "+to_wstring(tc.byo)+L"″":L""):tr(21);
 localMid=gi;localRev=g.rev;localEndAt=0;localAuto=automatic;aiHeld=false;
 for(int s:{0,1}){int p=g.seat(s);localAI[s]=p>=0&&p<(int)tour.players.size()?tour.players[p].ai:0;netNames[s]=who(p);}
 rot=(game==TAL)^(localAI[0]&&!localAI[1]); // a person playing an AI sits at the bottom
 menu=0;request();sound(5);paint();
}
void localReturn(){localMid=-1;localAI[0]=localAI[1]=0;localAuto=false;aiHeld=false;if(menu!=8){menu=7;orgTab=1;matchFilter=0;}paint();} // the spectator screen stays where it is
void localPoll(){ // every 100 ms: record a finished game once, go back to the organizer, start the next AI game when asked
 if(localMid>=0&&st.end){
  if(!localEndAt){localEndAt=now();int gi=localMid;
   if(gi<(int)tour.games.size()){int res=tour.games[gi].score(st.end);int r=tourResult(gi,res,localRev,true);
    if(r==TR_OK){tourFxAt=now();tourFxGame=gi;}else if(res==1&&r==TR_INVALID)koDrawAt=now();}} // a stale or repeated result changes nothing
  if(menu==7||menu==8||now()-localEndAt>(localAuto?1500:3500))localReturn();}
 if(aiRun&&localMid<0&&(menu==7||menu==8)&&!remoteView&&!confirmFor){
  for(int gi:nowPlaying()){auto&g=tour.games[gi];if(g.digital||g.result>=0||g.a<0||g.b<0)continue;
   if(tour.players[g.a].ai&&tour.players[g.b].ai){int m=menu;localBegin(gi,true);menu=m;return;}}} // AI games run behind the organizer or the spectator screen
}
void aiPause(bool run){aiRun=run;if(run&&aiHeld){aiHeld=false;stamp=now();request();}}

void spectatorPage(float VW,float K,bool cinematic){
 specK=K;refresh();if(gridCount&&drawGrid(VW))return;box(0,0,VW,810,bg);if(cinematic){fade(0,0,VW,110,0x1a0d0d,bg);sigil(60,52,30);}
 txt(tour.title.empty()?vx(21):tour.title,cinematic?100:40,20,VW*.55f,64,34*K,ink,0,true);
 vector<int> pages={0,1};if(tour.started){pages.push_back(2);if(teamMode(tour))pages.push_back(3);}
 int c=champion();if(c>=0)pages.push_back(4);
 if(specRotate>0&&now()-specTurn>specRotate*1000LL){specTurn=now();specPage++;}
 int page=pages[specPage%pages.size()];
 float m=30,w=VW-2*m;
 if(!tour.started||page==0){ // the live matches scale with their number; one match fills the stage
  if(c>=0){podium(VW);return;}
  float lw=w*.66f;slab(m,110,lw,670,panel,240,14);slabEdge(m,110,lw,670,accent(),1.5f,14);
  txt(wx(X_NOW),m+22,120,400,40,22*K,gold,0,true);auto np=nowPlaying();int n=(int)np.size();float top=176,avail=590;
  if(!n)txt(wy(tour.started?Y_NOGAMES:Y_NOBRACKET),m+22,top,lw-44,120,20*K,gray,0,false,true);
  else if(n==1||(localMid>=0&&find(np.begin(),np.end(),localMid)!=np.end()))featuredMatch(n==1?np[0]:localMid,m+22,top,lw-44,avail); // the game on this board takes the stage
  else if(n<=6){int cols=2,rows_=(n+1)/2;float cw=(lw-44-16)/2,ch=min(200.f,(avail-(rows_-1)*14)/rows_);
   for(int i=0;i<n;i++)matchTile(np[i],m+22+(i%2)*(cw+16),top+(i/2)*(ch+14),cw,ch);}
  else{float rh=max(30.f,min(44.f,avail/n));int fit=int(avail/rh);
   for(int i=0;i<n&&i<fit;i++){if(i%2==0)box(m+16,top+i*rh-2,lw-32,rh,0xffffff,8);gameRow(np[i],m+22,top+i*rh,lw-44,false,rh*.5f);}
   if(n>fit)txt(L"+ "+to_wstring(n-fit),m+22,top+fit*rh,200,24,14*K,gray);}
  float x=m+lw+20,ww=w-lw-20;slab(x,110,ww,670,panel,240,14);slabEdge(x,110,ww,670,accent(),1.5f,14);float y=122;
  auto section=[&](W title,const vector<W>&rows_,W none){txt(title,x+22,y,ww-44,34,19*K,gold,0,true);y+=40;
   if(rows_.empty()){txt(none,x+22,y,ww-44,26,14*K,gray,0,false,true);y+=34;}
   for(size_t i=0;i<rows_.size()&&i<5;i++){txt(rows_[i],x+22,y,ww-44,26*K,15*K,ink);y+=28*K;}y+=14;};
  vector<W> deck,byes,recent;if(n>1&&localMid>=0)for(int gi:np)if(gi!=localMid){auto&g=tour.games[gi];deck.push_back(who(g.a)+L"  —  "+who(g.b));}
  for(int gi:onDeck()){auto&g=tour.games[gi];deck.push_back(who(g.a)+L"  —  "+who(g.b));}
  {set<pair<int,int>> live;for(int gi:np)live.insert({tour.bouts[tour.games[gi].bout].stage,tour.bouts[tour.games[gi].bout].round});
   for(int b=0;b<(int)tour.bouts.size();b++){auto&B=tour.bouts[b];if(!live.count({B.stage,B.round}))continue;int a=R.ent[b][0],d=R.ent[b][1];
    if(a==EMPTY&&d>=0)byes.push_back(entrantName(d));else if(d==EMPTY&&a>=0)byes.push_back(entrantName(a));}}
  for(int gi:finished()){auto&g=tour.games[gi];recent.push_back(who(g.a)+L"  "+resText(eff(tour,g))+L"  "+who(g.b));if(recent.size()>=4)break;}
  section(wx(X_ONDECK),deck,wy(Y_NOONEWAITING));if(!byes.empty())section(wy(Y_BYES),byes,W());section(wy(Y_RECENT),recent,wy(Y_NORESULTS));
 }else if(page==1){auto sl=stageList();if(sl.empty()){txt(wy(Y_NOBRACKET),m,300,w,80,24*K,gray,1,true);return;}int s=sl[(specPage/pages.size())%sl.size()];
  txt(stageName(s),m,84,600,30,18*K,gold,0,true);drawBracket(s,m,150,w,620,13*K,0);}
 else if(page==2){if(poolsOf(tour))drawBracket(ST_POOL,m,110,w*.64f,660,16*K,0);
  float x=m+w*.66f;txt(wx(X_PLACEMENTS),x,110,w*.34f,40,22*K,gold,0,true);float y=160;
  if(placements().empty())txt(wy(Y_NOSTANDINGS),x,y,w*.34f,120,18*K,gray,0,false,true);
  for(auto [place,e]:placements()){txt(to_wstring(place)+L".  "+entrantName(e),x,y,w*.34f,36*K,18*K,place==1?gold:ink,0,place==1);y+=40*K;}}
 else if(page==3){ // duals scoreboard: every team match in progress or finished, board by board
  float x=m,y=110;int shown=0;
  for(int b=0;b<(int)tour.bouts.size()&&shown<4;b++){auto&B=tour.bouts[b];if(B.games.empty()||R.ent[b][0]<0||R.ent[b][1]<0)continue;bool live=R.out[b]<0;if(!live&&shown>=2)continue;
   float bw=w/2-10,bx=x+(shown%2)*(bw+20),by=y+(shown/2)*340;shown++;slab(bx,by,bw,320,panel,240,12);
   auto sc=dualScore(b);int A=R.ent[b][0],Cc=R.ent[b][1];
   box(bx,by,8,320,teamColors[tour.teams[A].color]);box(bx+bw-8,by,8,320,teamColors[tour.teams[Cc].color]);
   txt(boutLabel(b),bx+16,by+6,bw-32,24,13*K,gray,1);
   txt(teamName(A),bx+16,by+30,bw*.4f,44,20*K,ink,0,true);txt(pts(sc.first)+L" – "+pts(sc.second),bx+bw*.4f,by+30,bw*.2f,44,26*K,gold,1,true);txt(teamName(Cc),bx+bw*.6f,by+30,bw*.4f-16,44,20*K,ink,2,true);
   float yy=by+84;for(int gi:B.games){auto&g=tour.games[gi];int e=eff(tour,g);int pa=g.sideA==0?g.a:g.b,pc=g.sideA==0?g.b:g.a;
    txt(to_wstring(g.board+1),bx+16,yy,24,26,13*K,gray);txt(who(pa),bx+44,yy,bw*.38f,26,14*K,ink);txt(resText(e),bx+bw*.42f,yy,bw*.16f,26,14*K,e<0?gray:mint,1,true);txt(who(pc),bx+bw*.6f,yy,bw*.4f-16,26,14*K,ink,2);yy+=28*K;if(yy>by+300)break;}}}
 else podium(VW);
 txt(to_wstring(specPage%pages.size()+1)+L" / "+to_wstring(pages.size()),30,780,100,24,12,gray,0); // bottom left: the exit control uses the bottom right
 {int now_=specPage%int(pages.size());if(now_!=specShown){specShown=now_;specFadeAt=now();} // a page change fades in from the stage colour
  long long d=now()-specFadeAt;if(d<600&&cinematic)box(0,0,VW,810,bg,int(230*(1-d/600.f)));}
}
long long specEnteredAt=0,specMouseAt=0; // the exit control shows after the screen opens and while the mouse moves, then hides
void spectatorScreen(){
 #ifdef PROBE_BUILD
 textBoxes.clear(); // tests: only this screen's text counts, not the covered one behind it
 #endif
hits.clear();spectatorPage(1260,1+.25f*specScale,!specFormal);
 long long t=now();bool fresh=t-specEnteredAt<5000,moving=t-specMouseAt<3000;
 if(fresh||moving){slab(820,770,420,32,obsidian,230,8);txt(L"✕  "+wy(Y_EXITFULL),830,770,400,32,13,ink,2,true);if(moving)hits.push_back({820,770,420,32,299});}}
void spectatorExit(){gridOpen(0);menu=7;if(fullscreen)toggleFull();paint();}
// ---------- a second, read-only screen (television, projector, extended monitor) ----------
HWND specWnd=nullptr;
LRESULT CALLBACK specProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_TIMER:InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_KEYDOWN:if(w==VK_ESCAPE)DestroyWindow(h);return 0;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);int W_=r.right,H_=r.bottom;
  if(W_>0&&H_>0){G::Bitmap buf(W_,H_,PixelFormat32bppPARGB);{G::Graphics canvas(&buf);auto keepG=g;auto keepHits=hits;g=&canvas;float s=H_/810.f;
    g->ScaleTransform(s,s);g->SetSmoothingMode(G::SmoothingModeAntiAlias);g->SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit);
    spectatorPage(W_/s,1+.25f*specScale,!specFormal);g=keepG;hits=keepHits;}
   G::Graphics out(dc);out.DrawImage(&buf,0,0);}
  EndPaint(h,&ps);return 0;}
 case WM_DESTROY:specWnd=nullptr;paint();return 0;}
 return DefWindowProcW(h,msg,w,l);
}
void specWindowToggle(){
 if(specWnd){DestroyWindow(specWnd);return;}
 static bool reg=false;if(!reg){WNDCLASSW wc{};wc.lpfnWndProc=specProc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"GraceVelKralleScreen";RegisterClassW(&wc);reg=true;}
 // prefer a monitor other than the organizer's: borderless fullscreen there; otherwise a normal window
 struct Find{HMONITOR mine;RECT r;bool found=false;} f{MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY),{}};
 EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR m,HDC,LPRECT rc,LPARAM p)->BOOL{auto*f=(Find*)p;if(m!=f->mine&&!f->found){f->r=*rc;f->found=true;}return TRUE;},(LPARAM)&f);
 if(f.found)specWnd=CreateWindowExW(0,L"GraceVelKralleScreen",L"Kralle   /   GraceVel",WS_POPUP|WS_VISIBLE,f.r.left,f.r.top,f.r.right-f.r.left,f.r.bottom-f.r.top,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 else specWnd=CreateWindowExW(0,L"GraceVelKralleScreen",L"Kralle   /   GraceVel",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1280,760,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(specWnd)SetTimer(specWnd,1,1000,nullptr);
}
// ---------- organizer actions ----------
bool linkAct(int k);extern bool remoteView;int viewerRole();void netSend(const S&);
void tourAct(int k){
 if(linkAct(k))return;
 if((hosting()||linked())&&(k==13||k==14||k==46))return;
 if(!autosavePath.empty()&&(k==13||k==46)&&any_of(tour.games.begin(),tour.games.end(),[](auto&g){return g.digital;}))return;
 if(remoteView){ // another computer's tournament: look, and (as scorekeeper) send results to its host; never change it here
  bool look=k<=5||k==12||k==17||k==52||k==53||(k>=60&&k<=62)||(k>=70&&k<88)||k==9150;
  if(k>=300000&&k<400000&&viewerRole()==R_SCORE){forfeitAsk=k==399999||forfeitAsk==k-300000?-1:k-300000;paint();return;}
  if(k>=100000&&k<300000&&viewerRole()==R_SCORE){int gi=(k-100000)/5,res=(k-100000)%5;if(gi<(int)tour.games.size())netSend("RESULT "+to_string(gi)+" "+to_string(tour.games[gi].rev)+" "+to_string(tour.games[gi].result==res?-1:res));}
  if(!look){paint();return;}}
 refresh();bool locked=tour.started;
 if(confirmFor&&k!=9300&&k!=9301&&k!=9302)return; // only the question can be answered
 if(k==0){menu=0;} // back to the board; the tournament stays as it is and Resume is shown there
 else if(k>=1&&k<=5){orgTab=k-1;orgPage=0;}
 else if(k==58)orgMore=!orgMore;
 else if(k==9190){quickSetup=false;orgPage=0;}else if(k==9191){quickSetup=true;orgPage=0;}
 else if(k>=9101&&k<=9104){qStep=k-9101;orgPage=0;}else if(k==9110){qStep=max(0,qStep-1);orgPage=0;}else if(k==9111){qStep=min(3,qStep+1);orgPage=0;}
 else if(k==9120)qMore=!qMore;else if(k==9130){orgTab=4;}
 else if(k>=9140&&k<9147&&!locked){tour.tm=quickTimes[k-9140];tour.rev++;}
 else if(k==59&&!tour.started){auto why=startInfo(tour);if(why.fix){Tourney next=tour;next.pools=why.fix;tour=next;tourChanged();}} // the organizer's one-click correction
 else if(k==9)tourUndo();
 else if(k==12){gridOpen(0);spectator=true;menu=8;specTurn=now();specEnteredAt=now();if(!fullscreen)toggleFull();}
 else if(k==17)specWindowToggle();
 else if(k>=80&&k<=83)specRotate=vector<int>{0,8,15,30}[k-80];
 else if(k>=84&&k<=86)specScale=k-84;
 else if(k==87)specFormal^=1;
 else if(k==13){if(tourAtRisk()){confirmFor=1;return;}tour=Tourney{};tour.rev=R.rev+5;recoveryClose();orgPage=0;savedRev=tour.rev;tourChanged();quickSetup=true;qStep=0;}
 else if(k==14){if(tourAtRisk()){confirmFor=2;return;}W p=tourDialog(false);if(!p.empty()&&!tourOpen(p)){tourMsg=X_BADFILE;tourMsgAt=now();sound(9);}}
 else if(k==9300||k==9301||k==9302){int f=confirmFor;
  if(k==9302){confirmFor=0;return;}
  if(k==9300){W p=tourDialog(true);if(p.empty()||!tourSave(p)){if(!p.empty())sound(9);return;}sound(3);} // not saved: the question stays
  confirmFor=0;savedRev=tour.rev; // saved, or discarded on purpose
  if(f==1)tourAct(13);else if(f==2)tourAct(14);else if(f==3){if(tourOpen(confirmPath))menu=7;else sound(9);confirmPath.clear();}else if(f==4)DestroyWindow(win);}
 else if(k==9150){orgTab=3;orgPage=0;}
 else if(k==9160&&!locked){size_t n=tour.players.size();int c=0;for(auto&p:tour.players)c+=p.ai>0;tourAdd(L"Kralle "+to_wstring(c+1));if(tour.players.size()>n){tour.players.back().ai=aiAddLevel;tour.rev++;tourChanged();}}
 else if(k==9161||k==9162)aiAddLevel=clamp(aiAddLevel+(k==9162?1:-1),1,5);
 else if(k==9170)aiPause(!aiRun);
 else if(k>=500000&&k<600000){int gi=k-500000;if(gi==localMid&&!st.end)menu=0;else if(localMid<0||st.end){if(localMid>=0)localReturn();localBegin(gi,false);}}
 else if(k>=300000&&k<399999){int gi=k-300000;forfeitAsk=forfeitAsk==gi?-1:gi;if(gi<(int)tour.games.size()&&tour.games[gi].result>=3){tourResult(gi,-1);forfeitAsk=-1;}} // Forfeit asks who won; pressing it on a forfeit clears it
 else if(k==399999)forfeitAsk=-1;
 else if(k==15){W p=tourDialog(true);if(!p.empty())sound(tourSave(p)?3:9);}
 else if(k==16){W p=tourDialog(true);if(!p.empty())sound(tourSave(p,true)?3:9);}
 else if(k>=20&&k<=23&&!locked){tour.mode=k-20;if(tour.mode==3&&tour.teams.size()<2)autoTeams(2);if(tour.mode==2&&tour.pools<1)tour.pools=1;tour.rev++;}
 else if(k>=24&&k<=26&&!locked){tour.game=k-24;if(tour.game!=SHOGI&&tcOf(tour.tm).byo)tour.tm=11;tour.rev++;}
 else if(k==27&&!locked){do tour.tm=(tour.tm+1)%TM_CUSTOM;while(tour.game!=SHOGI&&tcOf(tour.tm).byo);tour.rev++;}
 else if((k==30||k==31)&&!locked){tour.pools=clamp(tour.pools+(k==30?-1:1),tour.mode==3?0:1,16);tour.rev++;}
 else if(k>=32&&k<=35&&!locked){tour.advance=vector<int>{0,1,2,4}[k-32];tour.rev++;}
 else if(k==36&&!locked){tour.third=!tour.third;tour.rev++;}
 else if(k==37&&!locked){tour.scoring=(tour.scoring+1)%3;tour.rev++;}
 else if(k==38&&!locked){tour.tiebreak=(tour.tiebreak+1)%3;tour.rev++;}
 else if(k==39||k==40){Tourney next=tour;next.boards=clamp(next.boards+(k==39?-1:1),0,999);for(auto&g:next.games)g.table=0;commit(next);}
 else if((k==41||k==42)&&!locked){tour.teamSize=clamp(tour.teamSize+(k==41?-1:1),1,16);tour.rev++;}
 else if(k==43&&!locked){tour.tieDual^=1;tour.rev++;}
 else if(k==44){tour.link^=1;tour.rev++;tourChanged();}
 else if(k==45){tour.watch=(tour.watch+1)%3;tour.rev++;tourChanged();}
 else if(k==46){if(!autosavePath.empty())recoveryClose();else{W p=tourDialog(true);if(!p.empty()&&!recoveryEnable(p)){tourMsg=X_BADFILE;tourMsgAt=now();sound(9);}}}
 else if(k==47&&!locked){W p=tourDialog(false,1);if(!p.empty())csvImport(p);}
 else if(k==48){W p=tourDialog(true,1);if(!p.empty())sound(csvExport(p)?3:9);}
 else if(k==49){W p=tourDialog(true,2);if(!p.empty())sound(printExport(p)?3:9);}
 else if(k==50&&!locked){openName(2);return;}
 else if(k==51&&!locked){mt19937 rng(random_device{}());shuffle(tour.players.begin(),tour.players.end(),rng);for(auto&t:tour.teams)t.captain=-1;tour.rev++;}
 else if(k==52)orgPage=max(0,orgPage-1);else if(k==53)orgPage++;
 else if(k==54&&!locked){openName(3);return;}
 else if(k==55&&!locked)autoTeams(max(2,(int)tour.teams.size()));
 else if(k==56&&!locked){if(tourStartOn(tour)){R.rev=-1;refresh();assignTables(tour);tour.rev++;tourChanged();orgTab=1;orgPage=0;}else{tourMsg=X_NEEDMORE;tourMsgAt=now();}}
 else if(k>=60&&k<=62){matchFilter=k-60;orgPage=0;}
 else if(k>=70&&k<80){bracketStage=k-70;orgPage=0;}
 else if(k>=1000&&k<6000){int i=(k-1000)/8,a=(k-1000)%8;if(i>=(int)tour.players.size()){paint();return;}auto&p=tour.players[i];
  if(a==0&&!locked){p.here=!p.here;tour.rev++;}
  else if(a==1&&!tour.teams.empty()&&!locked){if(p.team>=0&&tour.teams[p.team].captain==i)tour.teams[p.team].captain=-1;p.team=(p.team+1)%tour.teams.size();tour.rev++;}
  else if(a==2&&i>0&&!locked){swap(tour.players[i],tour.players[i-1]);for(auto&t:tour.teams){if(t.captain==i)t.captain=i-1;else if(t.captain==i-1)t.captain=i;}tour.rev++;}
  else if(a==3&&!locked){tour.players.erase(tour.players.begin()+i);for(auto&t:tour.teams){if(t.captain==i)t.captain=-1;else if(t.captain>i)t.captain--;}tour.rev++;}
  else if(a==4&&locked)tourWithdraw(i);
  else if(a==5&&p.team>=0&&p.team<(int)tour.teams.size()){auto&c=tour.teams[p.team].captain;c=c==i?-1:i;tour.rev++;tourChanged();}}
 else if(k>=6000&&k<6256){int t=(k-6000)/4,a=(k-6000)%4;if(t<(int)tour.teams.size()){
  if(a==0){tour.teams[t].color=(tour.teams[t].color+1)%8;tour.rev++;tourChanged();}
  else if(a==1&&!locked){tour.teams.erase(tour.teams.begin()+t);for(auto&p:tour.players){if(p.team==t)p.team=-1;else if(p.team>t)p.team--;}tour.rev++;}
  else if(a==2&&locked)tourWithdrawTeam(t);}}
 else if(k>=9000&&k<40000){int gi=(k-9000)/2;tourSubstitute(gi,(k-9000)%2);}
 else if(k>=40000&&k<100000){int b=(k-40000)/2,s=(k-40000)%2;if(b<(int)tour.bouts.size())tourDecide(b,tour.bouts[b].decide==s?-1:s);}
 else if(k>=100000){int gi=(k-100000)/5,res=(k-100000)%5;if(gi<(int)tour.games.size()&&tourResult(gi,tour.games[gi].result==res?-1:res)==TR_OK){tourFxAt=now();tourFxGame=gi;}forfeitAsk=-1;} // pressing the shown result again clears it
 if(!locked&&k>=20)tourChanged();
 paint();
}
// A printable record of the game on the board: players, result, every move of the main line, clocks when the game had them.
// A study and archive aid, not an official scoresheet: events decide what their players must write by hand.
S gameRecordHtml(){
 auto p=mainline();p.erase(p.begin());
 W gname=tr(game==CHESS?1:game==TAL?2:3);
 S h="<!DOCTYPE html><meta charset=utf-8><title>"+esc(gname)+"</title><style>body{font:14px sans-serif;margin:24px}table{border-collapse:collapse;margin:10px 0}td,th{border:1px solid #444;padding:3px 10px;text-align:left}th{background:#eee}.c{color:#555;font-size:12px}.sign td{height:34px;width:220px}</style>";
 h+="<h1>"+esc(gname)+"</h1><table><tr><th>"+esc(sideName(0))+"<td>"+esc(player(0))+"</tr><tr><th>"+esc(sideName(1))+"<td>"+esc(player(1))+"</tr><tr><th>"+esc(wy(Y_RESULTWORD))+"<td>"+esc(st.end?resultText():W(L"*"))+"</tr>";
 if(!root.empty())h+="<tr><th>FEN / SFEN<td>"+esc(wide(root))+"</tr>";
 h+="</table>";
 bool clocks=false;for(int i:p)clocks|=tree[i].clk[0]>0||tree[i].clk[1]>0;
 auto clockOf=[&](int i,int side){long long ms=tree[i].clk[side];if(ms<=0)return S();long long s=ms/1000;char b[24];snprintf(b,24,"%lld:%02lld",s/60,s%60);return S(b);};
 int first=tree[0].has?tree[0].snap.stm:0;
 if(game==SHOGI){ // one move a line, numbered from 1, with the side that played it, as in a kifu
  h+="<table><tr><th>#<th><th>"+esc(wy(Y_MOVEWORD))+(clocks?"<th>⏱":"")+"</tr>";int ply=0;
  for(int i:p){int side=(ply+first)%2;h+="<tr><td>"+to_string(ply+1)+"<td>"+(side?"☖":"☗")+"<td>"+esc(wide(tree[i].m.label))+(clocks?"<td class=c>"+clockOf(i,side):"")+"</tr>";ply++;}
  h+="</table>";
 }else{ // two columns a row, as on a chess or checkers scoresheet
  h+="<table><tr><th>#<th>"+esc(sideName(0))+(clocks?"<th>⏱":"")+"<th>"+esc(sideName(1))+(clocks?"<th>⏱":"")+"</tr>";
  size_t k=0;int num=1;
  if(first==1&&!p.empty()){h+="<tr><td>1<td>…"+S(clocks?"<td>":"")+"<td>"+esc(wide(tree[p[0]].m.label))+(clocks?"<td class=c>"+clockOf(p[0],1):"")+"</tr>";k=1;num=2;}
  for(;k<p.size();k+=2,num++){h+="<tr><td>"+to_string(num)+"<td>"+esc(wide(tree[p[k]].m.label))+(clocks?"<td class=c>"+clockOf(p[k],0):"");
   if(k+1<p.size())h+="<td>"+esc(wide(tree[p[k+1]].m.label))+(clocks?"<td class=c>"+clockOf(p[k+1],1):"");else h+="<td>"+S(clocks?"<td>":"");h+="</tr>";}
  h+="</table>";
 }
 h+="<table class=sign><tr><th>"+esc(sideName(0))+"<td></tr><tr><th>"+esc(sideName(1))+"<td></tr></table>";
 h+="<p class=c>"+esc(wy(Y_RECORDNOTE))+"</p>";
 return h;
}
