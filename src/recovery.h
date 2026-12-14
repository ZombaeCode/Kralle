#pragma once
#include <dpapi.h>
// One elected writer for a user-chosen local recovery file. Never serialize transport credentials.
// The referee and the organizer commit through the same lock. Results awaiting UI dispatch are
// journaled with the final position, then folded into the next tournament image.
struct Recovery {
 mutex guard;
 HANDLE lease=INVALID_HANDLE_VALUE;
 atomic<bool> broken{false};
 Tourney base;
 map<int,NetMatch> saved;
 W location;
 S last;
 bool acquire(const W&path){
  if(lease!=INVALID_HANDLE_VALUE||path.empty())return false;
  error_code ec;auto p=filesystem::absolute(filesystem::path(path),ec).lexically_normal();
  if(ec||p.native().size()>235||p.root_name().native().size()!=2||GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)return false;
  location=p.native();
  // CREATE_NEW never takes over an existing file. The OS releases this temporary lease on exit, including a crash.
  lease=CreateFileW((location+L".kralle-lease").c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,
                   FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
  return lease!=INVALID_HANDLE_VALUE;
 }
 void clear(){
  if(lease!=INVALID_HANDLE_VALUE)CloseHandle(lease);
  lease=INVALID_HANDLE_VALUE;saved.clear();base=Tourney{};location.clear();last.clear();broken=false;autosavePath.clear();
 }
 bool protect(const S&in,S&out,bool seal){
  W key=location;CharUpperBuffW(key.data(),(DWORD)key.size());
  DATA_BLOB extra{(DWORD)(key.size()*sizeof(wchar_t)),(BYTE*)key.data()},src{(DWORD)in.size(),(BYTE*)in.data()},dst{};
  BOOL ok=seal?CryptProtectData(&src,nullptr,&extra,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&dst)
              :CryptUnprotectData(&src,nullptr,&extra,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&dst);
  if(!ok)return false;out.assign((char*)dst.pbData,dst.cbData);LocalFree(dst.pbData);return true;
 }
 bool flush(){
  if(broken)return false;
  S text=tourText(base);ostringstream f;f<<base.rev<<" "<<text.size()<<"\n"<<text;
  for(auto&[id,x]:saved){
   f<<id<<" "<<x.rev<<" "<<x.ms[0]<<" "<<x.ms[1]<<" "<<x.end<<" "<<x.cause<<" "<<x.offer<<" "<<x.moves.size();
   for(auto&u:x.moves)f<<" "<<u;f<<"\n";
  }
  S plain=f.str(),cipher;if(last==plain)return true;
  if(plain.size()>8000000||!protect(plain,cipher,true)||!commitFile(location,"K10R"+cipher,true)){broken=true;return false;}
  last=std::move(plain);return true;
 }
 bool update(const Tourney&t){
  lock_guard<mutex> l(guard);if(lease==INVALID_HANDLE_VALUE)return true;
  for(auto it=saved.begin();it!=saved.end();){int i=it->first;
   if(i>=(int)t.games.size()||!t.games[i].digital||t.games[i].result>=0)it=saved.erase(it);
   else{auto&x=it->second;auto&g=t.games[i];if(x.player[0]!=g.seat(0)||x.player[1]!=g.seat(1)||eff(t,g)>=0)return false;++it;}}
  base=t;return flush();
 }
 bool record(const NetMatch&x){
  lock_guard<mutex> l(guard);if(lease==INVALID_HANDLE_VALUE||x.friendly)return true;
  int i=x.mid;if(i<0||i>=(int)base.games.size()||!base.games[i].digital)return false;
  auto&g=base.games[i];if(g.a!=x.player[0]||g.b!=x.player[1])return false;
  auto&dst=saved[i];dst=x;dst.client[0]=dst.client[1]=0;
  // Restore clocks at the confirmed boundary. Downtime is never charged.
  if(x.timed&&!x.moves.empty()&&!x.end)dst.ms[x.st.stm]-=max(0LL,now()-x.turnAt);
  return flush();
 }
 bool resume(NetMatch&x){
  lock_guard<mutex> l(guard);auto it=saved.find(x.mid);if(it==saved.end()||it->second.end)return false;
  int a=x.client[0],b=x.client[1];x=it->second;x.client[0]=a;x.client[1]=b;x.turnAt=now();return true;
 }
 bool load(){
  error_code ec;auto bytes=filesystem::file_size(location,ec);if(ec||bytes<5||bytes>8100000)return false;
  ifstream f(filesystem::path(location),ios::binary);S raw(bytes,'\0'),plain;
  if(!f.read(raw.data(),bytes)||raw.substr(0,4)!="K10R"||!protect(raw.substr(4),plain,false))return false;
  istringstream in(plain);size_t n;int rev;
  if(!(in>>rev>>n)||rev<0||rev>1000000000||n>4000000||in.get()!='\n')return false;
  S text(n,'\0');if(!in.read(text.data(),n)||!tourParse(text,base))return false;base.rev=rev;
  TC tc=tcOf(base.tm);S row;Engines rules;
  while(getline(in,row)){
   NetMatch x;int count;istringstream a(row);
   if(!(a>>x.mid>>x.rev>>x.ms[0]>>x.ms[1]>>x.end>>x.cause>>x.offer>>count)||count<0||count>4000||x.rev<count||
      x.end<0||x.end>3||x.mid<0||x.mid>=(int)base.games.size()||saved.count(x.mid))return false;
   auto&g=base.games[x.mid];if(!g.digital||!ready(base,g))return false;
   x.player[0]=g.seat(0);x.player[1]=g.seat(1);x.game=base.game;x.timed=tc.base||tc.byo;x.period=tc.byo*1000LL;x.inc=tc.inc*1000LL;
   Request r;r.game=x.game;
   for(int i=0;;i++){
    x.st=rules.state(r);if(x.game==CHESS)x.keys.push_back(posKey(x.st.fen));
    if(i==count)break;S id;if(!(a>>id)||x.st.end||x.st.find(id)<0)return false;
    r.moves.push_back(id);
   }
   if(x.st.end&&x.st.end!=x.end)return false;
   x.moves=std::move(r.moves);x.started=true;saved[x.mid]=std::move(x);
  }
  return true;
 }
} recovery;
bool recoveryFailed(){return recovery.broken;}
bool recoverySave(const Tourney&t){return recovery.update(t);}
void recoveryClose(){lock_guard<mutex> l(recovery.guard);recovery.clear();}
bool recoveryEnable(const W&path){
 if(hosting()||linked()||!recovery.acquire(path))return false;
 if(!recoverySave(tour)){recoveryClose();return false;}
 autosavePath=recovery.location;return true;
}
// JSA article 8. Keep the bracket and team order stable. Replay at the event's initial time control.
bool repeatShogi(int i,int end,int cause){
 if(tour.game!=SHOGI||end!=3||cause||i<0||i>=(int)tour.games.size())return false;
 auto&g=tour.games[i];if(g.digital&&g.result<0){
  Tourney next=tour;auto&m=next.games[i];m.digital=false;m.switched=!m.switched;++m.rev;
  if(!commit(next))recovery.broken=true;
 }
 return true;
}
bool recoveryOpen(const W&path){
 if(hosting()||linked()||!recovery.acquire(path))return false;
 try{if(!recovery.load()){recoveryClose();return false;}}catch(...){recoveryClose();return false;}
 autosavePath=recovery.location;tour=recovery.base;R.rev=-1;refresh();
 vector<pair<int,int>> done;
 for(auto&[i,x]:recovery.saved)if(x.end)done.emplace_back(i,x.end);
 for(auto [i,end]:done){
  if(repeatShogi(i,end,recovery.saved.at(i).cause))continue;
  int r=tourResult(i,tour.games[i].score(end),-1,true);
  if(r==TR_INVALID&&end==3){tour.games[i].digital=false;tour.rev++;R.rev=-1;recoverySave(tour);}
 }
 return true;
}
