#include "probe.h"
#include <psapi.h>
double firstFrameMs=0;
void windowFrame(const wchar_t* name){
 paint();UpdateWindow(win);require(surface.pixels&&surface.width>0&&surface.height>0);
 G::Bitmap internal(surface.width,surface.height,surface.width*4,PixelFormat32bppRGB,(BYTE*)surface.pixels);
 CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
 require(internal.Save(name,&png,nullptr)==G::Ok);
}
int findHit(int id){
 for(auto&b:hits)if(b.id==id)return hit(b.x+b.w/2,b.y+b.h/2);
 return -1;
}
// Crash only this isolated probe process, during replacement of its own synthetic recovery file.
int crashProbe(){
 tour=Tourney{};tour.tm=TM_3_2;for(int i=0;i<4;i++)tourAdd(L"P"+to_wstring(i));
 require(tourStartOn(tour));R.rev=-1;refresh();assignTables(tour);require(tourResult(1,0)==TR_OK);
 require(recoveryEnable(L"k10-trip.ktour"));auto&b=tour.games[0];b.digital=true;require(recoverySave(tour));
 require(host.start());Client white,black;
 auto wait=[](auto ok){for(int j=0;j<2000;j++){if(ok())return;Sleep(5);}ExitProcess(55);};
 for(auto*c:{&white,&black}){require(c->setInvitation(inviteText(R_PLAYER))&&c->start());wait([&]{return c->status==2;});}
 host.post("match 0 0 "+to_string(white.id)+" "+to_string(black.id)+" "+to_string(b.a)+" "+to_string(b.b)+" 180 2 0 0 -");
 auto confirmed=[](int ply){lock_guard<mutex> l(recovery.guard);return recovery.saved.count(0)&&recovery.saved[0].moves.size()==ply;};
 wait([&]{return confirmed(0);});white.post("MOVE 0 0 e2e4");wait([&]{return confirmed(1);});
 white.post("MOVE 0 0 e2e4");Sleep(40);crashAtRename=true;black.post("MOVE 0 1 e7e5");
 Sleep(10000);ExitProcess(56);return 56;
}
// Isolated role instances receive fresh test invitations on private anonymous pipes.
int roleProbe(){
 char buf[256];DWORD n=0;require(ReadFile(GetStdHandle(STD_INPUT_HANDLE),buf,sizeof buf,&n,nullptr)&&n>1);
 client.alias=W(1,buf[0]);require(client.setInvitation(S(buf+1,n-1))&&client.addr=="127.0.0.1"&&client.start());
 bool sent=false,watch=false;long long end=now()+18000;
 while(now()<end){
  if(client.status==2&&client.role==R_SPECTATOR&&!watch){client.post("GRID 1");watch=true;}
  deque<kl::Event> batch;{lock_guard<mutex> l(kl::evLock);swap(batch,kl::events);}
  for(auto&e:batch)if(e.kind==kl::E_FRAME){
   VS w;S body;if(!kl::words(e.text,w,body))continue;
   if(w[0]=="BOARD"&&watch&&w[1]=="0"&&w[3]=="2"&&body.size()>=162)return 0;
   if(w[0]=="STATE"&&w[1]=="0"){
    if(!sent&&buf[0]=='B'&&w[2]=="1"&&body=="e2e4 "){client.post("MOVE 0 1 e7e5");sent=true;}
    if(w[2]=="2"&&body=="e2e4 e7e5 ")return 0;
   }
  }Sleep(4);
 }
 return 57;
}
void recoveryProbe(ostream&log){
 wchar_t exe[32768];GetModuleFileNameW(nullptr,exe,32768);W cmd=L"\""+W(exe)+L"\" --trip";
 STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};require(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
 CloseHandle(pi.hThread);require(WaitForSingleObject(pi.hProcess,30000)==WAIT_OBJECT_0);DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);
 if(code!=77)throw runtime_error("crash child "+to_string(code));
 Tourney keep=tour;W path=L"k10-trip.ktour";require(tourOpen(path));
 Recovery rival;require(!rival.acquire(path));require(!tourOpen(path));
 require(tour.games[1].result==0&&tour.games[1].rev>0&&tour.games[0].digital&&recovery.saved.size()==1);
 NetMatch x;x.mid=0;x.client[0]=7;x.client[1]=8;require(recovery.resume(x)&&x.moves==VS{"e2e4"}&&x.rev==1&&x.ms[0]==182000&&x.ms[1]>179000&&x.st.stm==1&&x.client[1]==8);
 require(tourResult(0,2)==TR_INVALID);int a=tour.games[0].a,b=tour.games[0].b;
 hostStart();require(hosting());long long started=now();vector<HANDLE> children;
 for(char tag:S("SWB")){
  SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};HANDLE rd=nullptr,wr=nullptr;require(CreatePipe(&rd,&wr,&sa,0));SetHandleInformation(wr,HANDLE_FLAG_INHERIT,0);
  STARTUPINFOW s{};s.cb=sizeof s;s.dwFlags=STARTF_USESTDHANDLES;s.hStdInput=rd;PROCESS_INFORMATION p{};
  W role=L"\""+W(exe)+L"\" --role-fixture";require(CreateProcessW(exe,role.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&s,&p));CloseHandle(rd);CloseHandle(p.hThread);
  S packet=tag+inviteText(tag=='S'?R_SPECTATOR:R_PLAYER);DWORD bytes=0;require(WriteFile(wr,packet.data(),packet.size(),&bytes,nullptr));CloseHandle(wr);children.push_back(p.hProcess);
 }
 set<int> assigned;double peak=0;while(now()-started<22000){
  netEvents();
  if(linkInfo().size()==3)for(auto&c:linkInfo())if(c.role==R_PLAYER&&assigned.insert(c.id).second)host.post("assign "+to_string(c.id)+" "+to_string(c.alias==L"W"?a:b));
  double ws=0;for(auto h:children){PROCESS_MEMORY_COUNTERS cm{};if(K32GetProcessMemoryInfo(h,&cm,sizeof cm))ws+=cm.WorkingSetSize/1048576.;}peak=max(peak,ws);
  if(WaitForMultipleObjects(3,children.data(),TRUE,4)==WAIT_OBJECT_0)break;
 }
 hostStop();menu=0;orgTab=0;
 for(auto h:children){DWORD e=0;GetExitCodeProcess(h,&e);CloseHandle(h);if(e)throw runtime_error("role child "+to_string(e));}
 require(recovery.saved.at(0).rev==2&&recovery.saved.at(0).moves.size()==2);
 log<<"10: recovered TLS host + 2 players + spectator in separate processes, second move observed, elapsed ms "<<now()-started<<" children peak sum WS MiB "<<peak<<endl;
 recoveryClose();
 S bytes=fileData("k10-trip.ktour");require(bytes.find("e2e4")==S::npos&&commitFile(L"k10-copy.ktour",bytes)&&!tourOpen(L"k10-copy.ktour"));
 bytes.resize(bytes.size()/2);require(commitFile(path,bytes)&&!tourOpen(path));tour=keep;R.rev=-1;
}
int exercise(){
 ofstream log("exercise.log");
 try{
  auto wait=[&](int ply){
   long long limit=now()+6000;while(now()<limit){
    MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);
    drain();if(failed)throw 1;if(!pending&&cur==ply)return;Sleep(5);
   }throw runtime_error("wait for ply "+to_string(ply)+" stuck at "+to_string(cur));
  };
  auto display=[&](int id){
   G::Bitmap buf(1260,810,PixelFormat32bppPARGB);{G::Graphics canvas(&buf);g=&canvas;draw();g=nullptr;}
   if(id>=0){CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
   require(buf.Save((L"board"+to_wstring(id)+L".png").c_str(),&png,nullptr)==G::Ok);}
  };
  auto click=[&](int i,UINT msg){SendMessageW(win,msg,0,MAKELPARAM(int(ox+scale*(X(i)+20)),int(oy+scale*(Y(i)+20))));};
  wait(0);display(0);recoveryProbe(log);log<<"10: isolated loopback host exit during flush-to-rename, confirmed clock/move/revisions/result, duplicate move, writer exclusion, copy and truncation refusal PASS"<<endl;
  log<<"startup entry to first UpdateWindow ms "<<firstFrameMs<<endl;
  windowFrame(L"window.png");require(seams.mapped&&!seams.sites.empty());log<<"exposed seam pixels "<<seams.sites.size()<<endl;
  {auto t=clockMs(),last=t;auto old=frameCounter;int changed=0;vector<double> dt;
   while(clockMs()-t<5000){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE)){DispatchMessageW(&m);if(old!=frameCounter){changed++;old=frameCounter;auto curT=clockMs();dt.push_back(curT-last);last=curT;}}MsgWaitForMultipleObjectsEx(0,nullptr,32,QS_ALLINPUT,MWMO_INPUTAVAILABLE);}
   if(!dt.empty())stats(log,"ambient interval",dt);log<<"window ambient FPS "<<changed*1000./(clockMs()-t)<<endl;}
  log<<"window + portrait initialized"<<endl;
  if(W(GetCommandLineW()).find(L"--brief")!=W::npos){
   // Build the Explorer icon from the same vector mark used in the title bar.
   {
    ofstream out("Kralle.ico",ios::binary);
    auto put=[&](int num,int bytes){out.write((char*)&num,bytes);};
    put(0,2);put(1,2);put(3,2);int offset=54;
    for(int n:{64,32,16}){
     int bytes=40+4*n*n+((n+31)/32)*4*n;
     put(n,1);put(n,1);put(0,2);put(1,2);put(32,2);put(bytes,4);put(offset,4);offset+=bytes;
    }
    for(int n:{64,32,16}){
     G::Bitmap ico(n,n,PixelFormat32bppARGB);
     {G::Graphics cg(&ico);cg.SetSmoothingMode(G::SmoothingModeAntiAlias);g=&cg;cg.ScaleTransform(n/64.f,n/64.f);slab(0,0,64,64,bg,255,12);sigil(32,32,29);g=nullptr;}
     put(40,4);put(n,4);put(n*2,4);put(1,2);put(32,2);put(0,4);put(4*n*n,4);for(int i=0;i<4;i++)put(0,4);
     for(int y=n-1;y>=0;y--)for(int x=0;x<n;x++){G::Color c;ico.GetPixel(x,y,&c);put(c.GetValue(),4);}
     for(int i=0;i<((n+31)/32)*n;i++)put(0,4);
    }
   }
   vector<double> full,selection,input,overlay;
   for(int i=0;i<42;i++){
    sel=-1;auto t=clockMs();click(52,WM_LBUTTONDOWN);selection.push_back(clockMs()-t);
    display(-1);input.push_back(clockMs()-t);click(52,WM_LBUTTONUP);
    t=clockMs();display(-1);full.push_back(clockMs()-t);
    sceneDirty=boardDirty=false;t=clockMs();InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);overlay.push_back(clockMs()-t);
   }
   stats(log,"selection",selection);stats(log,"mouse hybrid",input);stats(log,"offscreen frame",full);stats(log,"atmosphere",overlay);
   return 0;
  }
  require(!cur&&findHit(7)==7);act(7);display(-1);require(menu==3&&findHit(331)==331);act(331);display(-1);
  require(setupMode==1&&findHit(352)==352);act(352);wait(0);require(mode==1&&!cur&&!st.end);
  reset(0,0);wait(0);log<<"new game setup Two Players pass"<<endl;
  for(int a:{0,1,2}){
   if(a)act(a);wait(0);display(a);
   int i=a==0?st.find("e2e4"):0;auto m=st.legal.at(i);
   click(m.a,WM_LBUTTONDOWN);click(m.b,WM_MOUSEMOVE);click(m.b,WM_LBUTTONUP);
   wait(2);log<<a<<" drag + reply "<<tree[1].m.id<<" "<<tree[2].m.id<<endl;
   act(5);wait(0);
   for(int k=0;k<2;k++){auto u=st.legal.front();for(int pos:{u.a,u.b}){click(pos,WM_LBUTTONDOWN);click(pos,WM_LBUTTONUP);}wait(k+1);}
   log<<a<<" local click pass"<<endl;
   act(6);act(31);wait(1);auto limit=now()+5000;
   while(lines.empty()&&now()<limit){drain();Sleep(10);}require(!lines.empty());log<<"analysis "<<lines[0]<<endl;
   playMove(1);wait(3);require(tree[1].kids.size()==2);log<<"branch pass"<<endl;
   act(4);
  }
  for(int i=0;i<13;i++){lang=i;display(-1);menu=1;display(20+i);require(findHit(395)==395);menu=3;display(40+i);require(findHit(352)==352);menu=0;}lang=0;
  log<<"13 interface draw passes"<<endl;
  reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);
  act(6);wait(1);display(-1);
  require(hit(912,350)<0&&hit(976,350)==1000&&hit(1210,350)==1001&&hit(1000,400)==46&&hit(1100,315)==T+321); // full-width graph, Review below, section tabs above
  log<<"short graph bounds pass"<<endl;
  for(int i=0;i<25;i++)reset(i%3,0);wait(0);require(st.legal.size()==20);log<<"rematch pass"<<endl;
  playMove(st.find("e2e4"));wait(1);pick(62);pick(45);pick(57);pick(42);
  require(queueMoves.size()==2);wait(5);require(tree[3].m.id=="g1f3"&&tree[5].m.id=="b1c3");log<<"queued premoves pass"<<endl;
  reset(0,1);wait(0);root="4k3/P7/8/8/8/8/8/4K3 w - - 0 1";request();wait(0);
  pick(8);pick(0);require(choice.size()==4);act(100);wait(1);require(st.board[0]=='Q');log<<"promotion click pass"<<endl;
  timeMode=TM_1_0;reset(0,1);wait(0);timeMode=0;leftMs[0]=1;stamp=now()-500;tick();require(flag&&st.end==2);
  timeMode=TM_BYO;reset(2,1);wait(0);leftMs[0]=1;stamp=now()-500;tick();require(!flag);playMove(0);wait(1);require(leftMs[0]==0);
  log<<"clock and byoyomi pass"<<endl;
  timeMode=0;reset(0,1);wait(0);{int ply=0;
   for(S u:VS{"e2e4","d7d5","e4d5","g8f6","f1b5","c7c6","g1f3","c6b5","e1g1"}){playMove(st.find(u));wait(++ply);}
   log<<"root present "<<tree[0].has<<endl;S liveBoard=st.board;auto p=pathTo(cur);require(p.size()==9);
   display(-1);require(findHit(1000+p[1])==1000+p[1]);act(findHit(1000+p[1]));require(view==p[1]&&mode==1&&cur==9&&st.board==liveBoard);
   auto&h=tree[p[1]].snap;require(h.board[sq("d5",8)]=='p'&&h.board[sq("e4",8)]=='P'&&h.stm==0&&split(h.fen)[2]=="KQkq");
   display(12);act(1000+p[2]);require(tree[p[2]].snap.board[sq("d5",8)]=='P'&&tree[cur].captured.size()>=2);
   act(31);require(view==p[1]);act(32);require(view==p[2]);act(30);require(view==0&&tree[0].snap.board==Engines::initial(CHESS).board);
   act(33);require(view<0);act(1000+p[7]);require(split(tree[p[7]].snap.fen)[2]=="KQkq"&&split(tree[p[8]].snap.fen)[2]=="kq");
   pick(10);require(view<0&&st.board==liveBoard);
   playMove(st.find("b5b4"));wait(10);require(tree[cur].kids.empty()&&tree[tree[cur].parent].kids.size()==1);
   log<<"history view: captures castling rights clocks separate from live game pass"<<endl;}
  reset(2,1);wait(0);{int ply=0;
   for(S u:VS{"c3c4","g7g6","b2h8+","b8h8"}){playMove(st.find(u));wait(++ply);}
   auto p=pathTo(cur);act(1000+p[2]);require(tree[p[2]].snap.hand=="B"||tree[p[2]].snap.hand.find('B')!=S::npos);
   act(1000+p[1]);require(tree[p[1]].snap.hand.empty()&&view==p[1]);display(13);act(33);
   log<<"shogi hand history pass"<<endl;}
  timeMode=TM_1_0;reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);auto t1=tree[1].clk[0];playMove(st.find("e7e5"));wait(2);
  act(1000+1);require(view==1&&clockText(0)!=L"∞");act(33);timeMode=0;
  log<<"history clocks pass"<<endl;
  timeMode=0;reset(0,1);wait(0);{int ply=0;
   for(S u:VS{"f2f3","e7e5","g2g4","d8h4"}){playMove(st.find(u));wait(++ply);}
   require(st.end==2&&!resultShut);display(14);require(findHit(48)==48&&findHit(7)==7&&findHit(46)==46);act(48);require(resultShut);act(46);
   auto pump=[&](auto done,int ms){long long limit=now()+ms;while(now()<limit&&!done()){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(done());};
   pump([&]{for(int i:{0,1,2,3,4})if(!tree[i].hasEv)return false;return sweep.empty()&&mode==2;},20000);
   for(int i:{0,1,2,3,4})log<<"eval node "<<i<<" "<<tree[i].ev<<" depth "<<tree[i].evDepth<<endl;
 require(tree[4].ev==-30000&&tree[3].ev<-1000&&tree[1].ev<0);display(15);log<<"result panel and review sweep pass"<<endl;
   visit(0);pump([&]{return passes>=4&&!lines.empty();},30000);
   log<<"progressive analysis width "<<width<<" kept "<<suggested.size()<<" depth "<<depth<<endl;
   for(auto&u:suggested)require(st.find(u)>=0);display(16);if(lines.size()>3){require(findHit(314)==314);act(314);display(-1);require(linePage==1&&findHit(310)==310);act(313);display(-1);require(!linePage);log<<"paged recommendations pass"<<endl;}log<<"progressive analysis pass"<<endl;}
  probe(log,wait,display,click);
  reset(0,1);wait(0);int ply=0;
  for(S u:VS{"f2f3","e7e5","g2g4","d8h4"}){playMove(st.find(u));wait(++ply);}
  display(-1);require(st.end==2&&findHit(7)==7);act(findHit(7));wait(0);require(st.end==0&&cur==0&&stamp==0);
  log<<"rematch pass"<<endl;
  reset(0,0);wait(0);menu=1;act(395);require(!effects());act(395);require(effects());menu=0;
  mode=1;ply=0;for(S u:VS{"f2f3","e7e5","g2g4","d8h4"}){playMove(st.find(u));wait(++ply);}
  mode=0;display(17);require(outcome()==2);mode=1;
  reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);act(321);act(323);require(outcome()==3);display(18);
  log<<"draw, loss and FX toggle pass"<<endl;
  { // tools
   auto pump=[&](auto done,int ms){long long limit=now()+ms;while(now()<limit&&!done()){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(done());};
   timeMode=0;arrows=4;reset(0,0);wait(0);playMove(st.find("e2e4"));pump([&]{return !pending&&cur==2;},9000);
   for(int i=0;i<12;i++){act(6);drain();act(4);drain();}
   act(6);pump([&]{return mode==2&&!pending&&!suggested.empty();},9000);
   for(auto&u:suggested)require(st.find(u)>=0);require(st.board==tree[cur].snap.board);display(60);
   log<<"fast analysis switching shows fresh legal suggestions pass"<<endl;
   // printable game records: every game type, the moves of the main line, no scripts and no links
   {auto readAll=[](const W&p){ifstream f(utf8(p),ios::binary);return S((istreambuf_iterator<char>(f)),istreambuf_iterator<char>());};
    reset(0,1);wait(0);{int k=0;for(S u:VS{"e2e4","e7e5","g1f3","b8c6"}){playMove(st.find(u));wait(++k);}}
    require(saveTo2(L"record-chess.html"));S h=readAll(L"record-chess.html");
    require(h.find("<td>1<td>e4")!=S::npos&&h.find("Nc6")!=S::npos&&h.find("not an official scoresheet")!=S::npos&&h.find("<script")==S::npos&&h.find("http")==S::npos);
    reset(1,1);wait(0);playMove(0);wait(1);playMove(0);wait(2);require(saveTo2(L"record-checkers.html"));h=readAll(L"record-checkers.html");require(h.find("<td>1<td>")!=S::npos&&h.find("<script")==S::npos);
    reset(2,1);wait(0);playMove(st.find("c3c4"));wait(1);playMove(st.find("g7g6"));wait(2);require(saveTo2(L"record-shogi.html"));h=readAll(L"record-shogi.html");
    require(h.find("<td>1<td>☗<td>")!=S::npos&&h.find("<td>2<td>☖<td>")!=S::npos&&h.find("<script")==S::npos);
    for(auto f:{L"record-chess.html",L"record-checkers.html",L"record-shogi.html"})DeleteFileW(f);
    reset(0,1);wait(0);
    log<<"printable game records for chess, checkers and shogi: moves, sides, note, no scripts or links pass"<<endl;}
   // effects never cover a choice the player must make: with the promotion picker open, a running effect draws nothing
   {int keepA=animMs;bool keepR=reduced;animMs=180;reduced=false;
    reset(0,1);wait(0);root="4k3/P7/8/8/8/8/8/4K3 w - - 0 1";request();wait(0);pick(8);pick(0);require(choice.size()==4);
    auto frame=[&]{G::Bitmap buf(1260,810,PixelFormat32bppPARGB);{G::Graphics canvas(&buf);g=&canvas;draw();g=nullptr;}
     G::BitmapData bd;G::Rect rc(0,0,1260,810);buf.LockBits(&rc,G::ImageLockModeRead,PixelFormat32bppPARGB,&bd);uint64_t h=1469598103934665603ull;
     for(int y=int(BY);y<int(BY+BW);y++){auto*row=(unsigned char*)bd.Scan0+y*bd.Stride;for(int x=int(BX)*4;x<int(BX+BW)*4;x++){h^=row[x];h*=1099511628211ull;}}buf.UnlockBits(&bd);return h;}; // the board only: the eye and glows elsewhere move on their own
    for(auto&f:fxs)f.ms=0;auto clean=frame();if(frame()!=clean)log<<"DIAG board frame not stable"<<endl;float d=unit();addFx(FX_ROYAL,X(27)+d/2,Y(27)+d/2,0,0,900);addFx(FX_IMPACT,X(36)+d/2,Y(36)+d/2,0,0,900);
    require(frame()==clean);act(100);wait(1);require(choice.empty());
    addFx(FX_ROYAL,X(27)+d/2,Y(27)+d/2,0,0,900);require(frame()!=clean); // and the same effect is drawn once the choice is made
    for(auto&f:fxs)f.ms=0;animMs=keepA;reduced=keepR;reset(0,1);wait(0);
    log<<"effects never draw over the promotion choice; they draw again once it is made pass"<<endl;}
   // photosensitivity: every effect, rendered at 60 frames a second over the board, measured with the WCAG 2.3.1 general flash
   // definition (a flash is a pair of opposing changes in relative luminance of 0.1 or more where the darker state is below 0.8),
   // over 341x256 windows (about a quarter of a 10 degree field at typical distance); no window may flash more than 3 times in any second.
   {int keepA=animMs;bool keepR=reduced;animMs=180;reduced=false;reset(0,1);wait(0);for(auto&f:fxs)f.ms=0;
    static float lin[256];for(int i=0;i<256;i++){float c=i/255.f;lin[i]=c<=.04045f?c/12.92f:powf((c+.055f)/1.055f,2.4f);}
    G::Bitmap base(1260,810,PixelFormat32bppPARGB);{G::Graphics canvas(&base);g=&canvas;draw(false);g=nullptr;}
    const int WX[]={int(BX),int(BX+BW-341),int(BX+(BW-341)/2),int(BX),int(BX+BW-341)},WY[]={int(BY),int(BY),int(BY+(BW-256)/2),int(BY+BW-256),int(BY+BW-256)};
    auto flashes=[](const vector<float>&L){ // turning points that differ by 0.1 or more; two opposing changes make one flash
     vector<float> ext{L[0]};int dir=0;for(size_t i=1;i<L.size();i++){float v=L[i],e=ext.back();int sg=v>e?1:v<e?-1:0;if(!sg)continue;
      if(dir&&sg==dir)ext.back()=v;else if(fabsf(v-e)>=.1f){ext.push_back(v);dir=sg;}}
     int changes=0;for(size_t i=1;i<ext.size();i++)if(fabsf(ext[i]-ext[i-1])>=.1f&&min(ext[i],ext[i-1])<.8f)changes++;return changes/2;};
    {vector<float> strobe;for(int fr=0;fr<60;fr++)strobe.push_back((fr/3)%2?1.f:.05f);require(flashes(strobe)>=9);} // the counter itself: a 10 Hz strobe is caught
    int worst=0,worstKind=0;float d=unit(),swing=0;
    for(int kind=FX_SAW;kind<=FX_FRACTURE;kind++)for(int var=0;var<2;var++){
     vector<array<float,5>> L;Fx f{kind,X(36)+d/2,Y(36)+d/2,0,0,0,900};f.ax=-140;f.ay=140;f.tone=kind%2?eyeRed:eyeBlue;f.variant=var;
     for(int fr=0;fr*1000/60<1000;fr++){f.at=now()-fr*1000/60;fxs[0]=f;
      G::Bitmap buf(1260,810,PixelFormat32bppPARGB);{G::Graphics canvas(&buf);canvas.DrawImage(&base,0,0);g=&canvas;canvas.SetSmoothingMode(G::SmoothingModeAntiAlias);drawFx();g=nullptr;}
      G::BitmapData bd;G::Rect rc(0,0,1260,810);buf.LockBits(&rc,G::ImageLockModeRead,PixelFormat32bppPARGB,&bd);array<float,5> lum{};
      for(int w=0;w<5;w++){double s=0;for(int y=WY[w];y<WY[w]+256;y+=2){auto*row=(unsigned char*)bd.Scan0+y*bd.Stride;for(int x=WX[w];x<WX[w]+341;x+=2){auto*p=row+x*4;s+=.2126f*lin[p[2]]+.7152f*lin[p[1]]+.0722f*lin[p[0]];}}lum[w]=float(s/(128.*171.));}
      buf.UnlockBits(&bd);L.push_back(lum);}
     fxs[0].ms=0;
     for(int w=0;w<5;w++){vector<float> seq;float lo=9,hi=-9;for(auto&l:L){seq.push_back(l[w]);lo=min(lo,l[w]);hi=max(hi,l[w]);}swing=max(swing,hi-lo);int fl=flashes(seq);if(fl>worst){worst=fl;worstKind=kind;}}}
    require(worst<=3);animMs=keepA;reduced=keepR;
    log<<"photosensitivity: every effect kind, both variants, 60 frames a second, 5 windows: at most "<<worst<<" general flashes in a second (kind "<<worstKind<<"; limit 3), largest luminance swing in a window "<<swing<<"; a 10 Hz strobe is detected pass"<<endl;}
   // languages: every main screen, settings page, tournament tab and practice message in all 13 languages; list labels that
   // still do not fit after shrinking to the smallest size (they would be cut with an ellipsis)
   {int keepLang=lang,keepG=game;map<int,set<W>> clip;int screens=0;
    for(int L=0;L<13;L++){lang=L;clippedText.clear();
     for(int gm=0;gm<3;gm++){change(gm,1);reset(gm,1);wait(0);display(-1);screens++;change(gm,2);reset(gm,2);wait(0);for(anaTab=0;anaTab<3;anaTab++){display(-1);screens++;}
      anaTab=1;practiceKind=3;judgeLoss=123;guessLoss=123;guessBestLabel="Nf3";for(int q:{2,6,8,10,9}){quizMsg=q;display(-1);screens++;}practiceKind=0;quizMsg=0;guessLoss=-1;anaTab=0;}
     for(menu=1;menu<=6;menu++){display(-1);screens++;}menu=7;for(orgTab=0;orgTab<5;orgTab++){display(-1);screens++;}menu=0;orgTab=0;
     // quick setup (every step, every format with More about), every lesson card, the shogi promotion card
     {auto keepT=tour;bool kq=quickSetup,km=qMore;int ks=qStep;menu=7;orgTab=0;quickSetup=true;tour.started=false;for(qStep=0;qStep<4;qStep++)for(int md=0;md<4;md++)for(int mo=0;mo<2;mo++){tour.mode=md;qMore=mo;display(-1);screens++;}
      tour=keepT;quickSetup=kq;qMore=km;qStep=ks;menu=0;orgTab=0;}
     for(int i=0;i<LESSONS;i++){change(lessons[i].game,2);anaTab=1;lessonStart(i);wait(0);display(-1);screens++;}lessonAt=-1;practiceKind=0;quiz=false;
     change(2,2);reset(2,2);root="4k4/9/9/2P6/9/9/9/9/4K4 w - - 0 1";request();wait(0);pick(sq("g6",9));pick(sq("g7",9));if(choice.empty()){pick(sq("c6",9));pick(sq("c7",9));}
     if(L==0)log<<"survey promotion choices "<<choice.size()<<endl;require(choice.size()==2);display(-1);screens++;cancel();
     clip[L]=clippedText;}
    lang=keepLang;change(keepG,1);reset(keepG,1);wait(0);int total=0;
    for(auto&[L,s]:clip){total+=(int)s.size();S ex;int k=0;for(auto&t:s){if(k++==4)break;ex+=" ["+utf8(t.substr(0,40))+"]";}log<<"language "<<L<<": "<<s.size()<<" labels cut"<<ex<<endl;}
    require(total==0);lang=5;change(0,2);reset(0,2);wait(0);anaTab=1;display(201);lang=7;anaTab=0;display(202);anaTab=0;lang=keepLang;change(keepG,1);reset(keepG,1);wait(0);
    log<<"languages: "<<screens<<" screens over 13 languages, "<<total<<" label cuts in all (renders 201, 202) pass"<<endl;}
   // performance: a full frame with all eight effect slots busy at Cinematic, against the same frame with none
   {int keepA=animMs;bool keepR=reduced;animMs=180;reduced=false;reset(0,1);wait(0);float d=unit();
    const int heavy[]={FX_RAM,FX_FRACTURE,FX_WINGS,FX_VIAL,FX_SHADOW,FX_ROYAL,FX_FLAME,FX_IMPACT};
    auto run=[&](bool busy){vector<double> ms;for(int k=0;k<120;k++){if(busy)for(int i=0;i<8;i++){Fx f{heavy[i],X(i*9%64)+d/2,Y(i*9%64)+d/2,0,0,now()-(k*7+i*90)%800,900};f.ax=-120;f.ay=90;f.tone=eyeRed;f.variant=i;fxs[i]=f;}
      double t0=clockMs();display(-1);ms.push_back(clockMs()-t0);}for(auto&f:fxs)f.ms=0;return ms;};
    auto pc=[](vector<double> v,int p){sort(v.begin(),v.end());return v.empty()?0.0:v[min(v.size()-1,v.size()*p/100)];};
    auto row=[&](const char*n,const vector<double>&v){log<<n<<" ms n="<<v.size()<<" p50="<<pc(v,50)<<" p95="<<pc(v,95)<<" p99="<<pc(v,99)<<" max="<<pc(v,100)<<endl;};
    auto calm=run(false),busy=run(true);row("frame, no effects",calm);row("frame, eight Cinematic effects",busy);
    require(pc(busy,95)<50);animMs=keepA;reduced=keepR;log<<"effects frame budget: p95 under 50 ms with eight effects pass"<<endl;}
   // acceptance: a first-time organizer makes a three-player tournament through the rendered Quick setup, by clicking what is drawn
   {Tourney keepT=tour;auto keepR=R;int keepMenu=menu;tour=Tourney{};R=Resolved{};R.rev=-1;menu=7;orgTab=0;quickSetup=true;qStep=0;qMore=false;
    if(IsIconic(win)){log<<"DIAG window was minimized before quick setup"<<endl;ShowWindow(win,SW_RESTORE);}
    auto pumpMsgs=[&]{for(int k=0;k<5;k++){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(2);}};
    auto shown=[&]{sceneDirty=boardDirty=true;HDC dc=GetDC(win);RECT r;GetClientRect(win,&r);render(dc,r.right,r.bottom);ReleaseDC(win,dc);ValidateRect(win,nullptr);}; // the real window paint, dialogs included
    auto shot=[&](int id){shown();G::Bitmap b(surface.width,surface.height,surface.width*4,PixelFormat32bppPARGB,(BYTE*)surface.pixels);CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};require(b.Save((L"board"+to_wstring(id)+L".png").c_str(),&png,nullptr)==G::Ok);};
    auto press=[&](int id){shown();const Hit*h=nullptr;for(auto&b:hits)if(b.id==(edit?id:TT+id))h=&b; /* dialog buttons have their own ids */
     if(!h){log<<"DIAG no button "<<id<<" on step "<<qStep<<" edit "<<(edit!=nullptr)<<" kind "<<inputKind<<" menu "<<menu<<" orgTab "<<orgTab<<" quick "<<quickSetup<<" started "<<tour.started<<" remote "<<remoteView<<" surface "<<surface.width<<"x"<<surface.height<<" hits";for(auto&b:hits)log<<" "<<b.id;log<<endl;require(false);}
     LPARAM at=MAKELPARAM(int(ox+scale*(h->x+h->w/2)),int(oy+scale*(h->y+h->h/2)));SendMessageW(win,WM_MOUSEMOVE,0,at);SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at);SendMessageW(win,WM_LBUTTONUP,0,at);pumpMsgs();};
    auto typeName=[&](const wchar_t*n){require(edit&&inputKind==2);SetWindowTextW(edit,n);SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);pumpMsgs();};
    shot(203);press(24);require(tour.game==CHESS);press(9111);require(qStep==1);
    press(20);require(tour.mode==0);press(9120);shot(204);press(9111);require(qStep==2);
    press(50);require(edit&&inputKind==2);typeName(L"Ana");require(edit&&tour.players.size()==1&&GetWindowTextLengthW(edit)==0); // Enter adds and keeps the field open
    typeName(L"Ben");SetWindowTextW(edit,L"Cy");shot(205);press(92);require(!edit&&tour.players.size()==3); // Continue adds the typed name and closes
    for(auto&p:tour.players)require(p.here&&!p.out); // ready by default: no check-in needed
    {int before=(int)tour.players.size();press(50);SendMessageW(edit,WM_KEYDOWN,VK_ESCAPE,0);pumpMsgs();require(!edit&&(int)tour.players.size()==before);} // Escape adds nothing
    press(9111);require(qStep==3);press(9141);require(tour.tm==10);shot(206);
    require(!startInfo(tour).problem);press(56);require(tour.started&&orgTab==1); // three players start: one bye, never a game
    for(auto&g:tour.games)require(g.result<0);int real=0;for(auto&g:tour.games)real+=g.a>=0&&g.b>=0;require(real==1);shot(207);
    {int n=addList(2,L"");require(n==0);} // the list adder on nothing adds nothing
    tour=Tourney{};R=Resolved{};R.rev=-1;{int n=addList(2,L"Dee\nEli, Fay;Gus\tDee\n\n  Hal  ");require(n==5&&tour.players.size()==5&&tour.players[4].name==L"Hal");} // a pasted list, one duplicate skipped
    tour=keepT;R=keepR;R.rev=-1;menu=keepMenu;quickSetup=true;qStep=0;orgTab=0;
    log<<"quick setup: a three-player knockout made by clicking the rendered steps; Enter adds, Continue closes, Escape cancels, pasted lists split, ready by default (renders 203-207) pass"<<endl;}
   // tournaments: navigation and preservation, the loss question, readable match cards, finished state, spectator layouts,
   // and a 13-language overlap survey, all through the real window where a person would click
   {Tourney keepT=tour;auto keepR=R;int keepMenu=menu,keepG=game,keepM=mode,keepLang=lang;int keepSaved=savedRev;
    auto pumpMsgs=[&]{for(int k=0;k<5;k++){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(2);}};
    auto shown=[&]{sceneDirty=boardDirty=true;HDC dc=GetDC(win);RECT r;GetClientRect(win,&r);render(dc,r.right,r.bottom);ReleaseDC(win,dc);ValidateRect(win,nullptr);};
    auto shot=[&](int id){shown();G::Bitmap b(surface.width,surface.height,surface.width*4,PixelFormat32bppPARGB,(BYTE*)surface.pixels);CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};require(b.Save((L"board"+to_wstring(id)+L".png").c_str(),&png,nullptr)==G::Ok);};
    auto has=[&](int id){shown();for(auto&b:hits)if(b.id==id)return true;return false;};
    auto pressRaw=[&](int id){shown();const Hit*h=nullptr;for(auto&b:hits)if(b.id==id)h=&b;
     if(!h){log<<"DIAG K14 no button "<<id<<" menu "<<menu<<" orgTab "<<orgTab<<" mode "<<mode<<" confirm "<<confirmFor<<" hits";for(auto&b:hits)log<<" "<<b.id;log<<endl;require(false);}
     LPARAM at=MAKELPARAM(int(ox+scale*(h->x+h->w/2)),int(oy+scale*(h->y+h->h/2)));SendMessageW(win,WM_MOUSEMOVE,0,at);SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at);SendMessageW(win,WM_LBUTTONUP,0,at);pumpMsgs();};
    auto press=[&](int id){pressRaw(TT+id);};
    auto texts=[&]{drawnText.clear();recordText=true;shown();recordText=false;return drawnText;};
    auto shows=[&](const W&s){for(auto&t:texts())if(t.find(s)!=W::npos)return true;return false;};
    auto playAll=[&](int upto){int n=0;for(int guard=0;guard<4000&&n<upto;guard++){int gi=-1;for(int i=0;i<(int)tour.games.size();i++)if(ready(tour,tour.games[i])){gi=i;break;}if(gi<0)break;require(tourResult(gi,(gi%2)?0:2)==TR_OK);n++;}R.rev=-1;refresh();return n;};
    auto fresh=[&](int n,int md,int gm){tour=Tourney{};R=Resolved{};R.rev=-1;tour.mode=md;tour.game=gm;tour.tm=0;for(int i=0;i<n;i++)tourAdd(L"Player "+to_wstring(i+1));
     if(md==3){int t=max(2,n/3);for(int k=0;k<t;k++)teamAdd(L"Team "+W(1,wchar_t(L'A'+k)));for(int i=0;i<n;i++)tour.players[i].team=i%t;}tour.rev++;};
    auto startNow=[&]{Tourney t=tour;require(tourStartOn(t));{Resolved rr;resolve(t,rr);}assignTables(t);tour=t;R.rev=-1;refresh();tour.rev++;};
    auto firstLive=[&]{auto v=nowPlaying();require(!v.empty());return v.front();};
    menu=0;change(0,0);fresh(5,0,0);startNow();savedRev=-2;require(tourAtRisk());S before=tourText(tour);
    // 1. navigation keeps the tournament, and Resume is always one press away
    require(has(TT+0)==false&&has(430));shot(210);pressRaw(430);require(menu==7);
    press(0);require(menu==0&&mode==0&&tourText(tour)==before); // Back: the board, not the New game menu
    pressRaw(430);require(menu==7);key(VK_ESCAPE);require(menu==0&&tourText(tour)==before); // Escape: the same
    pressRaw(7);require(menu==3);pressRaw(331);pressRaw(352);require(menu==0&&mode==1&&tourText(tour)==before&&has(430)); // a new Two Players game; the tournament is untouched
    change(0,2);root="rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3";request();wait(0);require(st.end&&mode==2);
    require(has(430));pressRaw(7);require(menu==3&&mode==2); // the owner's case: New game from Analysis opens the New game menu, it does not restart Analysis
    pressRaw(330);pressRaw(352);require(menu==0&&mode==0&&!st.end);shot(211);
    change(0,2);pressRaw(430);require(menu==7);press(12);require(menu==8);key(VK_ESCAPE);require(menu==7&&tourText(tour)==before); // the spectator screen returns to the tournament
    log<<"tournament navigation: Back, Escape, New game (from Two Players and from Analysis), spectator exit keep the tournament; Resume shown in every mode pass"<<endl;
    // 2. the loss question: only replacing, opening or closing an unsaved, unfinished tournament asks
    menu=7;orgTab=0;act(TT+13);require(confirmFor==1);shot(212);
    {shown();for(auto&b:hits)require(b.id>=TT+9300&&b.id<=TT+9302);} // nothing else can be pressed
    press(9302);require(!confirmFor&&tourText(tour)==before); // Cancel
    act(TT+13);key(VK_ESCAPE);require(!confirmFor&&menu==7&&tourText(tour)==before); // Escape cancels the question only
    act(TT+13);padInput(0,padMap[P_CANCEL]);require(!confirmFor&&tourText(tour)==before); // so does a controller's Cancel
    SendMessageW(win,WM_CLOSE,0,0);pumpMsgs();require(IsWindow(win)&&confirmFor==4);shot(213);press(9302);require(!confirmFor&&IsWindow(win)); // closing asks, Cancel keeps Kralle open
    menu=8;SendMessageW(win,WM_CLOSE,0,0);pumpMsgs();require(IsWindow(win)&&confirmFor==4&&menu==7);press(9302); // from the spectator screen too
    probeDialogPath=L"k14.ktour";act(TT+13);press(9300);probeDialogPath.clear();require(!confirmFor&&tour.players.empty()); // Save and leave: saved, then the new tournament
    require(tourOpen(L"k14.ktour")&&tourText(tour)==before&&!tourAtRisk()); // the saved file is the same tournament, and an opened file is not at risk
    act(TT+13);require(!confirmFor&&tour.players.empty()); // nothing unsaved: no question
    fresh(5,0,0);startNow();savedRev=-2;act(TT+13);press(9301);require(!confirmFor&&tour.players.empty()); // Discard: gone, as asked
    fresh(4,0,0);startNow();playAll(99);require(champion()>=0&&!tourActive()&&!tourAtRisk()); // a finished tournament is not at risk
    log<<"tournament loss question: new, open and close ask only when unsaved and unfinished; Save and leave, Discard, Cancel, Escape and controller Cancel; spectator close (renders 212, 213) pass"<<endl;
    // 3. readable match cards: Win beside each name, Draw, Forfeit that asks who won
    fresh(5,0,0);startNow();savedRev=tour.rev;menu=7;orgTab=1;matchFilter=0;int gi=firstLive();shot(214);press(100000+gi*5);require(tour.games[gi].result==0&&tourFxGame==gi);matchFilter=2;shot(215);press(100000+gi*5);require(tour.games[gi].result<0); // Win, and again clears
    require(!has(TT+100000+gi*5+1)); // no Draw in a knockout
    {Tourney kt=tour;auto kr=R;fresh(4,2,0);startNow();int g2=firstLive();press(100000+g2*5+1);require(tour.games[g2].result==1);press(100000+g2*5+1);require(tour.games[g2].result<0);tour=kt;R=kr;R.rev=-1;refresh();}
    
    press(300000+gi);require(forfeitAsk==gi);shot(216);key(VK_ESCAPE);require(forfeitAsk<0&&menu==7);
    press(300000+gi);press(100000+gi*5+4);require(tour.games[gi].result==4&&forfeitAsk<0);press(300000+gi);require(tour.games[gi].result<0);
    {auto t=texts();for(auto&s:t)require(s!=L"…"&&s.find(L"1–0")==W::npos);} // no bare symbols on the operator screen
    orgTab=2;require(shows(wy(Y_WAITPREV)));{auto t=texts();for(auto&s:t)require(s!=L"…");}
    orgTab=1;matchFilter=1;require(shows(wy(Y_NORESULTS))&&!shows(wy(Y_NOGAMES)));
    playAll(99);require(champion()>=0);matchFilter=0;require(shows(wy(Y_TOUR_DONE))&&!shows(wy(Y_NOGAMES))&&shows(wy(Y_RECENT)));shot(217);
    press(9150);require(orgTab==3);shot(218);
    log<<"match cards: Win, Draw, Forfeit (asks who won), repeat clears; no bare result symbols or \"…\"; finished tournament shows the winner and Show final placings, never \"no games\" (renders 214-218) pass"<<endl;
    // 4. spectator layouts: one featured match, tiles, rows, byes, the podium
    menu=8;specRotate=0;specFormal=false;
    for(int n:{2,8,20}){fresh(n,0,n==8?2:1);startNow();specPage=0;shot(219+(n==2?0:n==8?1:2));}
    {fresh(5,0,0);startNow();specPage=0;require(shows(wy(Y_BYES)));}
    fresh(6,0,0);startNow();playAll(99);specPage=0;tourFxGame=-1;require(shows(wx(X_PLACEMENTS)));shot(222);
    menu=8;key(VK_ESCAPE);require(menu==7);menu=8;padInput(0,padMap[P_CANCEL]);require(menu==7);
    log<<"spectator: one match featured, 4 tiles, 10 rows, byes listed, podium when finished; Escape and controller Back leave (renders 219-222) pass"<<endl;
    // 5. overlap survey: the letters of two strings never touch, in every language, on every tournament screen
    {int bad=0,screens=0;auto survey=[&](const char*what){textBoxes.clear();recordBoxes=true;display(-1);recordBoxes=false;screens++;
      for(size_t i=0;i<textBoxes.size();i++)for(size_t j=i+1;j<textBoxes.size();j++){auto&a=textBoxes[i];auto&b=textBoxes[j];
       float ow=min(a.x+a.w,b.x+b.w)-max(a.x,b.x),oh=min(a.y+a.h,b.y+b.h)-max(a.y,b.y);
       if(ow>2&&oh>2){if(bad<12)log<<"DIAG overlap lang "<<lang<<" "<<what<<": ["<<utf8(a.t.substr(0,40))<<"] / ["<<utf8(b.t.substr(0,40))<<"]"<<endl;bad++;}}};
     for(int L=0;L<13;L++){lang=L;menu=7;quickSetup=true;
      for(int md=0;md<4;md++){fresh(md==3?8:7,md,md%3);orgTab=0;for(qStep=0;qStep<4;qStep++){qMore=qStep==1;survey("quick setup");}}
      for(int md=0;md<4;md++){fresh(md==3?9:7,md,md%3);startNow();playAll(3);for(orgTab=1;orgTab<4;orgTab++){for(matchFilter=0;matchFilter<3;matchFilter++){survey("tab");if(orgTab!=1)break;}}
       orgTab=1;matchFilter=0;{auto v=nowPlaying();if(!v.empty()){forfeitAsk=v.front();survey("forfeit");forfeitAsk=-1;}}}
      fresh(6,0,0);startNow();playAll(99);orgTab=1;matchFilter=0;survey("finished");
      menu=8;for(int n:{2,8,20}){fresh(n,0,1);startNow();specPage=0;survey("spectator");}fresh(6,0,0);startNow();playAll(99);specPage=0;survey("podium");
      menu=7;fresh(5,0,0);startNow();savedRev=-2;for(int f:{1,4}){confirmFor=f;survey("question");}confirmFor=0;}
     lang=keepLang;log<<"overlap survey: "<<screens<<" tournament screens over 13 languages, "<<bad<<" overlapping strings"<<endl;require(bad==0);}
    tour=keepT;R=keepR;R.rev=-1;savedRev=keepSaved;menu=keepMenu;orgTab=0;qStep=0;qMore=false;matchFilter=0;confirmFor=0;forfeitAsk=-1;change(keepG,keepM);
    DeleteFileW(L"k14.ktour");}
   // graded difficulty on fixed positions; tournament games played on this computer by people and by AI; live spectator board
   {Tourney keepT=tour;auto keepR=R;int keepMenu=menu,keepG=game,keepM=mode,keepLang=lang;int keepSaved=savedRev;
    auto pumpMsgs=[&]{for(int k=0;k<5;k++){MSG m;int c=0;while(c++<100&&PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(2);}}; // bounded: timers and AI moves never stop arriving
    auto until=[&](auto f,int ms){auto t0=GetTickCount64();while(!f()){pumpMsgs();if(GetTickCount64()-t0>(unsigned long long)ms)return false;}return true;};
    auto shown=[&]{if(IsIconic(win))ShowWindow(win,SW_SHOWNOACTIVATE); /* our own test window, if minimized by someone using the desktop: restored, without taking focus */sceneDirty=boardDirty=true;HDC dc=GetDC(win);RECT r;GetClientRect(win,&r);render(dc,r.right,r.bottom);ReleaseDC(win,dc);ValidateRect(win,nullptr);};
    auto shot=[&](int id){shown();G::Bitmap b(surface.width,surface.height,surface.width*4,PixelFormat32bppPARGB,(BYTE*)surface.pixels);CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};require(b.Save((L"board"+to_wstring(id)+L".png").c_str(),&png,nullptr)==G::Ok);};
    auto has=[&](int id){shown();for(auto&b:hits)if(b.id==id)return true;return false;};
    auto pressRaw=[&](int id){shown();const Hit*h=nullptr;for(auto&b:hits)if(b.id==id)h=&b;
     if(!h){log<<"DIAG K15 no button "<<id<<" menu "<<menu<<" orgTab "<<orgTab<<" mode "<<mode<<" local "<<localMid<<" end "<<st.end<<" hits";for(auto&b:hits)log<<" "<<b.id;log<<endl;require(false);}
     LPARAM at=MAKELPARAM(int(ox+scale*(h->x+h->w/2)),int(oy+scale*(h->y+h->h/2)));SendMessageW(win,WM_MOUSEMOVE,0,at);SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at);SendMessageW(win,WM_LBUTTONUP,0,at);pumpMsgs();};
    auto press=[&](int id){pressRaw(TT+id);};
    auto texts=[&]{drawnText.clear();recordText=true;shown();recordText=false;return drawnText;};
    auto shows=[&](const W&s){for(auto&t:texts())if(t.find(s)!=W::npos)return true;return false;};
    auto fresh=[&](int n,int md,int gm){tour=Tourney{};R=Resolved{};R.rev=-1;tour.mode=md;tour.game=gm;tour.tm=0;for(int i=0;i<n;i++)tourAdd(L"Player "+to_wstring(i+1));
     if(md==3){int t=max(2,n/3);for(int k=0;k<t;k++)teamAdd(L"Team "+W(1,wchar_t(L'A'+k)));for(int i=0;i<n;i++)tour.players[i].team=i%t;}tour.rev++;};
    auto startNow=[&]{Tourney t=tour;require(tourStartOn(t));{Resolved rr;resolve(t,rr);}assignTables(t);tour=t;R.rev=-1;refresh();tour.rev++;savedRev=tour.rev;};
    auto playable=[&]{menu=7;orgTab=1;matchFilter=0;orgPage=0;shown();for(auto&b:hits)if(b.id>=TT+500000&&b.id<TT+600000)return b.id-TT-500000;return -1;};
    auto recorded=[&]{return until([&]{return localMid<0||localEndAt>0;},20000);};
    auto firstMove=[&]{require(until([&]{return !pending;},10000));playMove(0);require(until([&]{return !pending;},10000));}; // resigning and draws are offered once a move is on the board
    // 1. difficulty: the same positions and seeds every run; agreement with Kralle's full-strength move rises with the level
    menu=0;change(0,0); // the board on chess: the worker uses no checkers search while this test does
    {Engines e;const char*gname[]={"chess","checkers","shogi"}; // no init(): a second init would point the shared checkers tables at buffers freed with this instance
     for(int gm:{CHESS,TAL,SHOGI}){int agree[5]={},samples=0;
      for(int k=0;k<10;k++){Request r;r.game=gm;State s=e.state(r);
       for(int ply=0;ply<8+k*3&&!s.end&&!s.legal.empty();ply++){r.moves.push_back(s.legal[(k*7+ply*13)%s.legal.size()].id);s=e.state(r);}
       if(s.end||s.legal.size()<2)continue;
       Request q=r;q.bot=true;q.level=4;q.budget=300;s=e.state(q);S best=e.think(q,s).best;samples++;
       for(int L=0;L<5;L++)for(unsigned seed=1;seed<=4;seed++){q.level=L;q.seed=seed;q.serial=int(seed);q.budget=L==4?150:600;s=e.state(q);auto a=e.think(q,s);require(s.find(a.best)>=0);agree[L]+=a.best==best;}}
      log<<"difficulty "<<gname[gm]<<": agreement with full strength over "<<samples*4<<" choices, levels 1-5: "<<agree[0]<<" "<<agree[1]<<" "<<agree[2]<<" "<<agree[3]<<" "<<agree[4]<<endl;
      require(samples>=8&&agree[0]<agree[2]&&agree[2]<agree[4]&&agree[1]<=agree[3]);}
     int took[5]={};for(int L=0;L<5;L++)for(unsigned seed=1;seed<=30;seed++){Request q;q.game=CHESS;q.root="4k3/8/8/3q4/8/8/3Q4/4K3 w - - 0 1";q.bot=true;q.level=L;q.seed=seed;q.serial=int(seed);q.budget=L==4?200:600;State s=e.state(q);auto a=e.think(q,s);require(s.find(a.best)>=0);took[L]+=a.best=="d2d5";}
     log<<"difficulty chess: a free queen taken, levels 1-5, of 30: "<<took[0]<<" "<<took[1]<<" "<<took[2]<<" "<<took[3]<<" "<<took[4]<<endl;
     require(took[0]<30&&took[0]<=took[3]&&took[4]==30);}
    menu=0;change(0,0);
    // 2. people on one computer: Play match, moves on the board, the result recorded once, back to the organizer
    fresh(2,0,0);startNow();int gi=playable();require(gi>=0);shot(300);press(500000+gi);
    require(menu==0&&mode==1&&localMid==gi&&game==CHESS&&player(0)==who(tour.games[gi].seat(0))&&player(1)==who(tour.games[gi].seat(1)));
    for(auto id:{"f2f3","e7e5","g2g4","d8h4"}){require(until([&]{return !pending;},5000));int k=st.find(id);require(k>=0);playMove(k);}
    require(until([&]{return st.end&&localEndAt>0;},5000)&&st.end==2);require(tour.games[gi].result==tour.games[gi].score(2));shot(301);
    {int rv=localRev;pressRaw(7);require(menu==7&&localMid<0&&champion()==tour.games[gi].seat(1));require(tourResult(gi,tour.games[gi].score(1),rv)!=TR_OK);} // a second report of the old game changes nothing
    // a knockout draw is played again; a Gauntlet draw counts
    fresh(2,0,1);startNow();gi=playable();press(500000+gi);firstMove();pressRaw(321);pressRaw(323);require(st.end==3);require(recorded());pressRaw(7);
    require(tour.games[gi].result<0&&shows(wy(Y_KODRAW))&&playable()==gi);
    fresh(3,2,2);startNow();gi=playable();press(500000+gi);firstMove();pressRaw(321);pressRaw(323);require(recorded());pressRaw(7);require(tour.games[gi].result==1);
    // leaving a game unfinished leaves it unplayed and the tournament whole
    fresh(2,0,0);startNow();gi=playable();S before=tourText(tour);press(500000+gi);playMove(0);pressRaw(7);require(menu==3);pressRaw(331);pressRaw(352);
    require(localMid<0&&tourText(tour)==before&&playable()==gi);
    log<<"single computer: Play match seats the right players, records the board's result once, returns; knockout draw replayed, Gauntlet draw counted, an abandoned game stays unplayed (renders 300, 301) pass"<<endl;
    // 3. every game and format, all by pressing Play match and resigning on the board
    for(int gm=0;gm<3;gm++)for(int md=0;md<4;md++){fresh(md==3?4:md==2?3:5,md,gm);startNow();int played=0;
     for(int guard=0;guard<40&&champion()<0;guard++){int g=playable();
      if(g<0){matchFilter=2;bool decided=false;for(int b=0;b<(int)tour.bouts.size()&&!decided;b++)if(has(TT+40000+b*2)){press(40000+b*2);decided=true;}require(decided);continue;}
      press(500000+g);require(localMid==g&&player(0)==who(tour.games[g].seat(0)));firstMove();pressRaw(320);pressRaw(323);require(recorded());pressRaw(7);
      require(tour.games[g].result==tour.games[g].score(st.end));played++;}
     require(champion()>=0);log<<"local tournament game "<<gm<<" format "<<md<<": "<<played<<" games played here, champion found"<<endl;}
    // 4. AI participants: added in quick setup, saved, a person against an AI
    fresh(1,0,0);menu=7;orgTab=0;quickSetup=true;qStep=2;aiAddLevel=1;press(9162);press(9160);press(9161);press(9160);
    require(tour.players.size()==3&&tour.players[1].ai==2&&tour.players[2].ai==1&&who(1).find(fillIn(wy(Y_AILEVEL),{{L"{n}",2}}))!=W::npos);shot(302);
    require(tourSave(L"k15.ktour"));{S t=tourText(tour);require(tourOpen(L"k15.ktour")&&tourText(tour)==t&&tour.players[1].ai==2);}DeleteFileW(L"k15.ktour");
    tour.players.pop_back();tour.rev++;startNow();gi=playable();press(500000+gi);int human=tour.players[tour.games[gi].seat(0)].ai?1:0;
    require(until([&]{return st.end||(!pending&&st.stm==human);},20000));int aiPlies=0;
    for(int t=0;t<5&&!st.end;t++){require(until([&]{return st.end||(!pending&&st.stm==human);},20000));if(st.end)break;playMove(int(t*7%st.legal.size()));aiPlies++;}
    require(until([&]{return st.end||(!pending&&st.stm==human);},20000));
    if(!st.end){pressRaw(320);pressRaw(323);}require(recorded());pressRaw(7);require(tour.games[gi].result>=0&&(int)pathTo(cur).size()>=2*aiPlies);
    log<<"person against AI: the AI answered each move; result recorded"<<endl;
    // 5. AI against AI: run, pause, resume, complete tournaments in each game
    for(int gm=0;gm<3;gm++){int md=gm==0?0:gm==1?2:1;tour=Tourney{};R=Resolved{};R.rev=-1;tour.mode=md;tour.game=gm;tour.tm=0;
     const int lv[3]={4,1,2};for(int i=0;i<3;i++){tourAdd(L"Kralle "+to_wstring(i+1));tour.players[i].ai=lv[i];}tour.rev++;startNow();
     auto t0=GetTickCount64();aiPace=gm==1?40:450;menu=7;orgTab=1;matchFilter=0;press(9170);require(aiRun); // the paced run is watched; the others are quick
     if(gm==0){if(!until([&]{return localMid>=0&&pathTo(cur).size()>=4;},20000)){log<<"DIAG start: local "<<localMid<<" plies "<<pathTo(cur).size()<<" end "<<st.end<<" pending "<<pending<<" menu "<<menu<<" run "<<aiRun<<" champ "<<champion()<<" mode "<<mode<<" game "<<game<<" live";for(int x:nowPlaying())log<<" "<<x<<"/"<<tour.games[x].result<<"/"<<tour.games[x].a<<"v"<<tour.games[x].b;log<<endl;require(false);}press(9170);require(!aiRun);
      require(until([&]{return aiHeld||st.end;},5000));size_t at=pathTo(cur).size();Sleep(800);pumpMsgs();require(pathTo(cur).size()==at);shot(303);press(9170);require(until([&]{return pathTo(cur).size()>at||st.end;},5000));aiPace=40;} // resumed: the next move comes
     if(gm==2){require(until([&]{return localMid>=0;},5000));menu=8;specPage=0;require(until([&]{return localMid>=0&&pathTo(cur).size()>=2;},20000));require(shows(wy(Y_INPROGRESS)));shot(304);menu=7;aiPace=40;}
     {unsigned long long tick_=GetTickCount64();require(until([&]{if(GetTickCount64()-tick_>30000){tick_=GetTickCount64();log<<"DIAG ai run: game "<<localMid<<" plies "<<pathTo(cur).size()<<" end "<<st.end<<" pending "<<pending<<" held "<<aiHeld<<" menu "<<menu<<" run "<<aiRun<<endl;}return champion()>=0;},600000));}aiRun=false;int games=0;for(auto&g:tour.games)games+=g.result>=0;
     log<<"AI tournament game "<<gm<<" format "<<md<<": "<<games<<" games played move by move, champion "<<utf8(who(champion()))<<", "<<(GetTickCount64()-t0)/1000<<" s"<<endl;}
    log<<"AI matches: run, pause holds the board, resume, all three games to a champion pass"<<endl;
    // 6. bracket scale and the new text in every language
    fresh(4,0,0);startNow();menu=7;orgTab=2;shot(305);menu=8;specPage=1;shot(306);
    {int bad=0,screens=0;auto survey=[&](const char*what){textBoxes.clear();recordBoxes=true;display(-1);recordBoxes=false;screens++;
      for(size_t i=0;i<textBoxes.size();i++)for(size_t j=i+1;j<textBoxes.size();j++){auto&a=textBoxes[i];auto&b=textBoxes[j];
       float ow=min(a.x+a.w,b.x+b.w)-max(a.x,b.x),oh=min(a.y+a.h,b.y+b.h)-max(a.y,b.y);
       if(ow>2&&oh>2){if(bad<12)log<<"DIAG overlap lang "<<lang<<" "<<what<<": ["<<utf8(a.t.substr(0,40))<<"] / ["<<utf8(b.t.substr(0,40))<<"]"<<endl;bad++;}}};
     for(int L=0;L<13;L++){lang=L;
      fresh(5,0,0);tour.players[3].ai=3;tour.players[4].ai=5;menu=7;orgTab=0;quickSetup=true;qStep=2;survey("quick setup");
      startNow();orgTab=1;matchFilter=0;survey("matches");koDrawAt=now();survey("knockout draw");koDrawAt=0;
      gi=playable();localBegin(gi,false);menu=7;orgTab=1;survey("playing");menu=8;specPage=0;survey("live board");orgTab=2;menu=7;survey("bracket");reset(game,1);}
     lang=keepLang;log<<"overlap survey "<<screens<<" screens over 13 languages, "<<bad<<" overlapping strings"<<endl;require(bad==0);}
    tour=keepT;R=keepR;R.rev=-1;savedRev=keepSaved;menu=keepMenu;orgTab=0;qStep=0;qMore=false;matchFilter=0;aiRun=false;localMid=-1;change(keepG,keepM);}
   // premove cancellation in Two Players, through real mouse and key messages, checked on the rendered board
   {bool keepPre=premoves;int keepTM=timeMode;premoves=true;timeMode=3;change(0,1);reset(0,1);wait(0);bool keepRot=rot;rot=false;
    auto rdown=[&](int i){click(i,WM_RBUTTONDOWN);click(i,WM_RBUTTONUP);};auto tap=[&](int i){click(i,WM_LBUTTONDOWN);click(i,WM_LBUTTONUP);};
    auto blue=[&](int i){G::Bitmap b(1260,810,PixelFormat32bppARGB);{G::Graphics c(&b);g=&c;draw();g=nullptr;}G::Color px;b.GetPixel(int(X(i)+6),int(Y(i)+6),&px);return int(px.GetB())-int(px.GetR());};
    auto E=[&](const char*s){return sq(s,8);};
    int base5=blue(E("e5")),base6=blue(E("d6"));
    long long stamp0=stamp;int cur0=cur;
    tap(E("e7"));tap(E("e5"));tap(E("e5"));tap(E("e4"));tap(E("d7"));tap(E("d6")); // black, waiting: e7-e5, then on to e4, and d7-d6
    require(queueMoves.size()==3&&cur==cur0);require(blue(E("e5"))>base5+20&&blue(E("d6"))>base6+20);
    rdown(E("e5"));require(queueMoves.size()==1&&queueMoves[0]==make_pair(E("d7"),E("d6"))); // that premove and the one that needed it go; d7-d6 stays
    require(blue(E("e5"))<=base5+5&&blue(E("d6"))>base6+20); // the blue mark goes at once, the other stays
    tap(E("d7"));tap(E("d6"));require(queueMoves.empty()&&blue(E("d6"))<=base6+5); // the same premove again takes it back
    size_t marks0=marks.size();rdown(E("e2"));require(marks.size()==marks0+1);rdown(E("e2"));require(marks.size()==marks0); // with nothing queued a right-click is an annotation again
    clearMarks(st.fen);tap(E("g8"));tap(E("f6"));click(E("b1"),WM_RBUTTONDOWN);click(E("c3"),WM_RBUTTONUP);require(queueMoves.size()==1&&marks.size()==marks0+1); // arrows still draw with a premove queued
    rdown(E("a3"));require(queueMoves.size()==1&&marks.size()==marks0); // the first right-click on an empty square clears the arrows, the premove stays
    rdown(E("a3"));require(queueMoves.empty()&&sel<0); // with no arrows left, the next one clears the premoves
    tap(E("g8"));tap(E("f6"));key(VK_ESCAPE);require(queueMoves.empty()); // Escape too
    for(int k=0;k<25;k++){tap(E("b8"));tap(E("c6"));if(k%2)rdown(E("c6"));else{tap(E("b8"));tap(E("c6"));}} // rapid add and cancel
    require(queueMoves.empty()&&cur==cur0&&st.stm==0&&stamp==stamp0); // nothing was played and the clock was not touched
    // a cancelled earlier move does not break a later independent one: it is played on Black's turn
    tap(E("e7"));tap(E("e5"));tap(E("g8"));tap(E("f6"));rdown(E("e5"));require(queueMoves.size()==1);playMove(st.find("e2e4"));wait(cur0+2);require(tree[cur].m.id=="g8f6");
    // flipped board: the same gestures land on the same squares
    reset(0,1);wait(0);rot=true;tap(E("e7"));tap(E("e5"));require(queueMoves.size()==1);rdown(E("e5"));require(queueMoves.empty());rot=false;
    // captures and promotion: a queued capture is cancelled the same way
    reset(0,1);root="4k3/8/8/8/8/8/1p6/R3K3 w - - 0 1";request();wait(0);tap(E("b2"));tap(E("a1"));require(queueMoves.size()==1);rdown(E("a1"));require(queueMoves.empty());
    // shogi: a queued drop from the hand
    change(2,1);reset(2,1);root="4k4/9/9/9/9/9/9/9/4K4[p] w - - 0 1";request();wait(0);{int h=handId('p');{act(210+h);require(sel==h);tap(sq("e5",9));require(queueMoves.size()==1);rdown(sq("e5",9));require(queueMoves.empty());}}
    // checkers: a queued move, then cancelled
    change(1,1);reset(1,1);wait(0);{int a=-1,b=-1;for(int s=0;s<64&&a<0;s++)if(owner(st.board[s])==1)for(int t=0;t<64;t++){if(st.board[t]=='.'&&abs(s/8-t/8)==1&&abs(s%8-t%8)==1){a=s;b=t;break;}}
     require(a>=0);tap(a);tap(b);require(queueMoves.size()==1);rdown(b);require(queueMoves.empty());}
    change(0,1);reset(0,1);wait(0);rot=keepRot;premoves=keepPre;timeMode=keepTM;
    log<<"premove cancel: right-click a queued square (dependents go too), repeat to toggle, Escape or a right-click on an empty square with no arrows left clears; blue marks vanish on the rendered board; annotations unchanged when nothing is queued; flipped board, capture, shogi drop, checkers; clock and moves untouched pass"<<endl;}
   // editor drag and drop through window messages: a ghost follows, the target is outlined, off-board removes, Escape cancels, clicks still place
   {reset(0,2);wait(0);act(42);require(editing);edStart();paint();
    auto at=[&](int s){int v=rot?n*n-1-s:s;float d=unit();return (LPARAM)MAKELPARAM(int(ox+scale*(BX+(v%n)*d+d/2)),int(oy+scale*(BY+(v/n)*d+d/2)));};
    auto lp=[&](float x,float y){return (LPARAM)MAKELPARAM(int(ox+scale*x),int(oy+scale*y));};
    auto drag=[&](int a,LPARAM to,bool shot=false,int id=-1){SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at(a));SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,to);require(edDragging);if(shot)display(id);SendMessageW(win,WM_LBUTTONUP,0,to);require(!edDragging);};
    int e2=sq("e2",8),e4=sq("e4",8),d2=sq("d2",8),c2=sq("c2",8),c5=sq("c5",8),h4=sq("h4",8);
    drag(e2,at(e4),true,199);require(edBoard[e4]=='P'&&edBoard[e2]=='.');
    drag(d2,lp(BX-80,BY+BW/2),true,200);require(edBoard[d2]=='.'); // dragged off: removed
    SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at(c2));SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,at(c5));require(edDragging);key(VK_ESCAPE);require(!edDragging&&edDown<0&&editing);
    SendMessageW(win,WM_LBUTTONUP,0,at(c5));require(edBoard[c2]=='P'&&edBoard[c5]=='.'); // cancelled: nothing moved
    auto pal2=palette();int qi=-1;for(int k=0;k<(int)pal2.size();k++)if(pal2[k].c=='Q'&&!pal2[k].prom)qi=k;require(qi>=0);act(T+qi);
    SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at(h4));SendMessageW(win,WM_LBUTTONUP,0,at(h4));require(edBoard[h4]=='Q'); // click to place still works
    SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,at(h4));SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,at(h4));SendMessageW(win,WM_LBUTTONUP,0,at(h4));require(edBoard[h4]=='.'); // and a second click takes it away
    bool keepRot=rot;rot=!rot;paint();drag(e4,at(sq("e5",8)));require(edBoard[sq("e5",8)]=='P'&&edBoard[e4]=='.');rot=keepRot; // flipped board
    editing=false;reset(0,2);wait(0);
    log<<"board editor drag and drop: ghost and target outline, move, off-board removal, Escape cancel, click-to-place kept, flipped board pass"<<endl;}
   reset(0,2);wait(0);act(42);require(editing);act(T+100);
   auto pal=palette();auto idx=[&](char c,bool pr){for(int k=0;k<(int)pal.size();k++)if(pal[k].c==c&&pal[k].prom==pr)return k;return -1;};
   act(T+104);require(editing&&edErr==1);
   act(T+idx('K',false));edPlace(sq("e1",8),true);act(T+idx('k',false));edPlace(sq("e8",8),true);act(T+idx('Q',false));edPlace(sq("d1",8),true);
   act(T+idx('r',false));edPlace(sq("a2",8),true);display(61);
   act(T+104);require(!editing);wait(0);require(!failed&&st.legal.size()>0&&st.board[sq("d1",8)]=='Q'&&root.find("3QK3")!=S::npos);
   log<<"chess board setup and refusal pass "<<root<<endl;
   reset(1,2);wait(0);act(42);pal=palette();act(T+100);act(T+idx('P',false));edPlace(cell(16),true);act(T+idx('k',false));edPlace(cell(5),true);
   act(T+104);require(!editing);wait(0);require(!failed&&count_if(st.board.begin(),st.board.end(),[](char c){return c!='.';})==2);
   log<<"checkers board setup pass "<<root<<endl;
   reset(2,2);wait(0);act(42);pal=palette();act(T+100);act(T+idx('K',false));edPlace(76,true);act(T+idx('k',false));edPlace(4,true);
   act(T+idx('P',true));edPlace(40,true);act(T+200+5);display(62);act(T+104);require(!editing);wait(0);
   require(!failed&&st.promoted[40]&&st.hand.find('B')!=S::npos);log<<"shogi board setup with promoted piece and hand pass "<<root<<endl;
   reset(0,2);root="4k3/8/4n3/3q4/2P5/8/8/K3R3 w - - 0 1";request();wait(0);
   auto th=findThreats(st.board);bool qd=false,pin=false;for(int s:th.loose)qd|=s==sq("d5",8);for(auto&p:th.pins)pin|=p[0]==sq("e1",8)&&p[1]==sq("e6",8)&&p[2]==sq("e8",8);
   require(qd&&pin);threats=true;display(63);threats=false;log<<"threat overlay: loose queen and pinned knight pass"<<endl;
   act(T+302);require(quiz);pump([&]{return !pending&&!suggested.empty();},9000);
   playMove(st.find("a1b1"));require(quizMsg==5);pump([&]{return judgeAt<0&&!pending&&linesAt==cur&&!suggested.empty();},12000);require(quizMsg==2&&cur==0);act(T+303);require(hintLevel==1);display(64);
   playMove(st.find("c4d5"));require(quizMsg==1&&cur!=0);act(T+302);log<<"find the best move: wrong refused, hint, right accepted pass"<<endl;
   blind=true;display(65);blind=false;
   reset(0,1);wait(0);{int ply=0;for(S u:VS{"e2e4","e7e5","g1f3"}){playMove(st.find(u));wait(++ply);}}
   saveTo(L"roundtrip.pgn");auto before=pathTo(cur).size();require(openFrom(L"roundtrip.pgn"));
   pump([&]{return importQueue().empty()&&!pending&&cur&&pathTo(cur).size()==before;},9000);require(game==CHESS&&tree[cur].m.id=="g1f3");
   reset(1,1);wait(0);playMove(0);wait(1);playMove(0);wait(2);S last=tree[cur].m.id;saveTo(L"roundtrip.pdn");require(openFrom(L"roundtrip.pdn"));
   pump([&]{return importQueue().empty()&&!pending&&pathTo(cur).size()==2;},9000);require(game==TAL&&tree[cur].m.id==last);
   reset(2,1);wait(0);playMove(0);wait(1);playMove(0);wait(2);last=tree[cur].m.id;saveTo(L"roundtrip.txt");require(openFrom(L"roundtrip.txt"));
   pump([&]{return importQueue().empty()&&!pending&&pathTo(cur).size()==2;},9000);require(game==SHOGI&&tree[cur].m.id==last);
   log<<"save and open round trip for all three games pass"<<endl;
   reset(0,1);wait(0);{int ply=0;for(S u:VS{"f2f3","e7e5","g2g4","d8h4"}){playMove(st.find(u));wait(++ply);}}
   act(6);practiceMistakes();pump([&]{return sweep.empty()&&!pending&&mode==2&&tree[1].hasEv&&tree[3].hasEv;},30000);
   practiceMistakes();require(quiz&&(cur==0||cur==2)&&studyNode>0&&tree[studyNode].parent==cur); // the coach card names the move that lost ground
display(66);quiz=false;log<<"practice my mistakes pass at node "<<cur<<endl;
  { // seven defects reproduced by an external review
   auto pump=[&](auto done,int ms){long long limit=now()+ms;while(now()<limit&&!done()){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(done());};
   // 1: the engine updates between repaint and click; the row must still play what it showed
   timeMode=0;reset(0,2);wait(0);pump([&]{return !pending&&lines.size()>=2&&linesAt==cur;},9000);display(-1);
   S shown0=rowMove[0];require(!shown0.empty());
   swap(suggested[0],suggested[1]);swap(lines[0],lines[1]); // a newer result arrives, not yet painted
   act(310);require(cur&&tree[cur].m.id==shown0);log<<"defect 1: row plays the displayed move "<<shown0<<" pass"<<endl;
   rowAt=-5;int before=cur;act(310);require(cur==before);log<<"defect 1: stale row ignored pass"<<endl;
   // 2: a wrong practice answer must not block the next one
   reset(0,2);root="4k3/8/4n3/3q4/2P5/8/8/K3R3 w - - 0 1";request();wait(0);act(T+302);pump([&]{return !pending&&!suggested.empty()&&linesAt==cur;},9000);
   pick(sq("a1",8));pick(sq("b1",8));pump([&]{return judgeAt<0&&!pending&&linesAt==cur&&!suggested.empty();},12000);require(quizMsg==2&&cur==0&&choice.empty());
   pick(sq("c4",8));pick(sq("d5",8));require(quizMsg==1&&cur!=0);act(T+302);log<<"defect 2: retry after a wrong answer pass"<<endl;
   // 3: suggestions belong to one position; moving on hides them until fresh ones arrive
   visit(0);require(linesAt!=cur);pump([&]{return !pending&&linesAt==cur&&linesFen==st.fen;},9000);
   for(auto&u:suggested)require(st.find(u)>=0);log<<"defect 3: suggestions stamped with their position pass"<<endl;
   // 4: Settings during a full-game review
   reset(0,1);wait(0);{int ply=0;for(S u:VS{"e2e4","e7e5","g1f3","b8c6"}){playMove(st.find(u));wait(++ply);}}
   act(46);require(!sweep.empty());act(18);act(18);require(!sweep.empty()||mode==2);
   pump([&]{for(int i:{0,1,2,3,4})if(!tree[i].hasEv)return false;return sweep.empty();},30000);log<<"defect 4: review survives Settings pass"<<endl;
   // 5: invalid typed positions keep the analysis
   int nodes=tree.size(),at=cur;
   openInput(true);SetWindowTextW(edit,L"P3k3/8/8/8/8/8/8/4K3 w - - 0 1");finishInput(true);
   require(editing&&edErr==2&&(int)tree.size()==nodes&&cur==at);act(T+106);log<<"defect 5: pawn on last row explained, tree kept pass"<<endl;
   openInput(true);SetWindowTextW(edit,L"4k3/8/8/8/8/8/8/4K3 w KQ - 0 1");finishInput(true);
   pump([&]{return editing&&!pending;},9000);require(edErr==5&&(int)tree.size()==nodes&&cur==at);act(T+106);
   log<<"defect 5: engine refusal restores the analysis pass"<<endl;
   // 6: branches remember the continuation last followed
   reset(0,2);wait(0);playMove(st.find("e2e4"));wait(1);playMove(st.find("e7e5"));wait(2);
   visit(1);wait(1);playMove(st.find("c7c5"));wait(3);int branch=cur;
   visit(0);wait(0);act(32);wait(1);act(32);require(cur==branch);
   act(30);act(33);require(cur==branch);log<<"defect 6: forward follows the last branch pass"<<endl;
   // 7: pressing Analysis again recalculates
   pump([&]{return !pending&&linesAt==cur;},9000);act(6);require(linesAt!=cur);pump([&]{return !pending&&linesAt==cur;},9000);
   log<<"defect 7: Analysis button refreshes pass"<<endl;
   reset(0,2);root="6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1";request();wait(0);pump([&]{return !pending&&linesAt==cur&&!lines.empty();},9000);display(67);
   reset(0,2);root="r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3";request();wait(0);pump([&]{return !pending&&linesAt==cur&&lines.size()>2;},9000);display(68);
   log<<"venom indicators rendered"<<endl;
   timeMode=TM_1_0;reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);leftMs[1]=4000;require(clockState(1)==3);leftMs[1]=12000;require(clockState(1)==2);leftMs[1]=25000;require(clockState(1)==1);leftMs[1]=50000;require(clockState(1)==0);timeMode=0;
   log<<"clock warning levels pass"<<endl;
   { // Venom Overdrive
    auto settle=[&]{pump([&]{return judgeAt<0&&!pending&&(st.end||linesAt==cur);},15000);};
    // move counter: the list's own numbering
    reset(0,2);wait(0);require(moveCounter(cur)==L"0");playMove(st.find("e2e4"));wait(1);require(moveCounter(cur)==L"1.");playMove(st.find("e7e5"));wait(2);require(moveCounter(cur)==L"1…");
    log<<"move counter pass"<<endl;
    // practice: an equally good alternative is accepted after the engine checks it; a weak move is refused
    reset(0,2);root="8/8/8/4k3/8/8/8/4K2R w - - 0 1";request();wait(0);act(T+302);settle();
    {S alt;for(auto&m:st.legal)if(find(suggested.begin(),suggested.end(),m.id)==suggested.end()&&m.id!="h1h5"&&m.id!="h1e1"&&toupper(st.board[m.a])=='K'){alt=m.id;break;}
     require(!alt.empty());playMove(st.find(alt));settle();log<<"alt "<<alt<<" msg "<<quizMsg<<" loss "<<judgeLoss<<endl;require((quizMsg==6&&cur!=0)||quizMsg==1);
     log<<"practice accepts another winning continuation "<<alt<<" pass"<<endl;}
    reset(0,2);wait(0);act(T+302);settle();playMove(st.find("g2g4"));settle();log<<"g4 msg "<<quizMsg<<" loss "<<judgeLoss<<endl;require(quizMsg==2&&cur==0);log<<"practice refuses g4 after checking it pass"<<endl;
    quiz=false;practiceKind=0;
    // guess the move on a loaded game
    reset(0,2);wait(0);for(S u:VS{"e2e4","e7e5","g1f3","b8c6"}){playMove(st.find(u));settle();}
    guessStart();settle();require(practiceKind==3&&cur==0);playMove(st.find("e2e4"));settle();require(quizMsg==7&&guessOk==1);
    // a different guess is compared with Kralle's own view of the position, not called wrong for differing from the game
    auto verdict=[&](S mv){int best=INT_MIN,mine=INT_MIN;for(size_t i=0;i<suggested.size()&&i<suggestedVals.size();i++){best=max(best,suggestedVals[i]);if(suggested[i]==mv)mine=suggestedVals[i];}
     return mine!=INT_MIN&&(mine>=best-35||(best>=400&&mine>=300))?10:8;};
    require(linesAt==cur);int want=verdict("d7d5");playMove(st.find("d7d5"));settle();require(quizMsg==want&&tree[cur].m.id=="e7e5"&&guessTried==2);
    log<<"guess d5 for e5: "<<(want==10?"rated as good as the game move":"game move shown, not called a blunder")<<endl;display(69);
    require(linesAt==cur);require(verdict("g2g4")==8);playMove(st.find("g2g4"));settle();require(quizMsg==8&&tree[cur].m.id=="g1f3"&&practiceText().find(L"Nf3")!=W::npos);
    {W t=practiceText();bool says=t.find(L"weaker than")!=W::npos,unseen=t.find(L"did not look")!=W::npos;require(says!=unseen&&(says==(guessLoss>=0))); // only what Kralle measured is claimed
     log<<"guess g4 explained: "<<utf8(t.substr(0,t.find(L"\n")))<<endl;}
    {int kg=game;int kl=lang;lang=0;game=CHESS;require(gapWords(40)==wy(Y_GAP_S1)&&gapWords(123)==wy(Y_GAP_S2)&&gapWords(400)==wy(Y_GAP_S3)&&gapWords(3).empty()&&gapWords(95000).empty()); // words, no material count
     game=SHOGI;require(gapWords(250)==wy(Y_GAP_S2));game=TAL;require(gapWords(100)==wy(Y_GAP_S2)&&gapWords(30)==wy(Y_GAP_S1));
     for(int l=0;l<13;l++){lang=l;for(int y:{Y_GAP_S1,Y_GAP_S2,Y_GAP_S3,Y_GAP_M1,Y_GAP_M2,Y_GAP_M3,Y_TRYHINT})require(wy(y).find_first_of(L"0123456789")==W::npos);}lang=0;
     {auto marks_=[](const W&t){vector<W> v;for(size_t i=0;(i=t.find(L'{',i))!=W::npos;i++){size_t j=t.find(L'}',i);if(j!=W::npos&&j-i<=3)v.push_back(t.substr(i,j-i+1));}sort(v.begin(),v.end());return v;};
      int bad=0;for(int y=0;y<Y_COUNT;y++){lang=0;auto en=marks_(wy(y));for(int l=0;l<13;l++){lang=l;W t=wy(y);if(t.empty()||marks_(t)!=en){bad++;log<<"DIAG label "<<y<<" language "<<l<<endl;}}}lang=0;require(bad==0); // every label, 13 non-empty texts, the same placeholders as English
      log<<"label table: "<<Y_COUNT<<" labels x 13 languages non-empty with matching placeholders pass"<<endl;}game=kg;lang=kl;
     log<<"gaps in plain units: chess pawns, shogi fu, checkers men; tiny gaps and mates are not given a number pass"<<endl;}
    {require(linesAt==cur);int best=INT_MIN;for(auto v:suggestedVals)best=max(best,v);S alt;for(size_t i=0;i<suggested.size();i++)if(suggested[i]!="b8c6"&&suggestedVals[i]>=best-35){alt=suggested[i];break;}
     log<<"equal alternative to Nc6: "<<(alt.empty()?S("none in Kralle's list"):alt)<<endl;
     if(!alt.empty()){int good=guessGood;playMove(st.find(alt));settle();require(quizMsg==10&&guessGood==good+1&&tree[cur].m.id=="b8c6");display(181);}}
    practiceKind=0;log<<"guess the move: exact match, equally good alternative, weaker guess shows the game move pass"<<endl;
    // every exercise position is accepted by the engines and still has a game to play
    for(int g:{0,1,2})for(int kind:{6,7}){change(g,2);auto&list=(g==CHESS?exChess:g==TAL?exTal:exShogi)[kind==7];
     for(size_t i=0;i<list.size();i++){exerciseNext(kind);settle();require(!failed&&!editing&&!st.end&&st.legal.size()>0&&root==list[(exIndex[g][kind==7]-1)%list.size()]);
      int mine=st.stm?-eval:eval;log<<"exercise "<<g<<"/"<<kind<<"/"<<i<<" Kralle eval for the side to move "<<mine<<" depth "<<depth<<endl;require(mine>=150);} // every set exercise is a win for the player, by Kralle's own search
     log<<"exercises game "<<g<<" kind "<<kind<<": "<<list.size()<<" positions pass"<<endl;}
    // learning paths: started from the rendered Lessons button and Next, every lesson a win for the player by Kralle's search;
    // the shogi tsume are a single drop that ends the game in checkmate; finished lessons are counted only after a win
    {auto pressId=[&](int id){display(-1);for(auto&h:hits)if(h.id==id){int cx=int(ox+scale*(h.x+h.w/2)),cy=int(oy+scale*(h.y+h.h/2));SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(cx,cy));SendMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(cx,cy));return;}
      log<<"DIAG no button "<<id<<" anaTab "<<anaTab<<" practiceKind "<<practiceKind<<endl;require(false);};
     for(int gm:{0,1,2}){change(gm,2);settle();anaTab=1;int n=lessonTotal();require(n>=4);
      for(int i=0;i<n;i++){pressId(T+(i?310:318));settle();require(lessonAt==lessonIndex(i)&&root==S(lessons[lessonAt].fen)&&quiz&&practiceKind==lessons[lessonAt].kind&&!exDone);
       int mine=st.stm?-eval:eval;log<<"lesson "<<gm<<"/"<<i<<" eval for the player "<<mine<<" depth "<<depth<<endl;require(mine>=150);
       require(activityName()==fillWords(wy(Y_LESSON_N),{{L"{n}",to_wstring(i+1)},{L"{k}",to_wstring(n)}}));}}
     for(int t:{Y_L_S1,Y_L_S2}){int at=-1;for(int i=0;i<LESSONS;i++)if(lessons[i].text==t)at=i;require(at>=0);change(2,2);settle();lessonStart(at);settle();
      require(!suggested.empty()&&suggested.front().find('@')!=S::npos&&exSide==st.stm);int side=st.stm;playMove(st.find(suggested.front()));settle();
      log<<"tsume "<<at<<" "<<tree[cur].m.label<<" end "<<st.end<<endl;require(st.end==1+side&&st.check&&st.legal.empty()&&exDone&&lessonDone[at]);} /* checkmate, not just no moves: a tsume move must give check */
     anaTab=1;display(209);int done=0;for(int i=0;i<LESSONS;i++)done+=lessonDone[i];require(done==2);
     change(1,2);settle();lessonStart(lessonIndex(3));settle();require(lessonAt==lessonIndex(3));change(0,2);settle();
     log<<"learning paths: 6 chess, 4 checkers, 4 shogi lessons from the rendered buttons, each winning for the player; two tsume solved by one drop; progress counts wins only pass"<<endl;}
    // an exercise states its goal, Kralle answers each correct move, ordinary analysis plays nothing by itself
    change(0,2);exIndex[0][0]=0;exerciseNext(6);settle();require(quiz&&practiceKind==6&&exSide==st.stm&&!exDone&&!suggested.empty());
    {S best=suggested.front();int side=st.stm;playMove(st.find(best));
     pump([&]{return !pending&&judgeAt<0&&cur==2&&st.stm==side;},20000);require(!replyLabel.empty()&&tree[cur].m.label==replyLabel&&practiceText().find(wy(Y_REPLY))!=W::npos);display(182);}
    log<<"endgame exercise: Kralle answered "<<replyLabel<<" and the exercise side is to move again pass"<<endl;
    quiz=false;practiceKind=0;reset(0,2);settle();playMove(st.find("e2e4"));settle();
    {size_t n=tree.size();int c=cur;long long lim=now()+2500;while(now()<lim){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(cur==c&&tree.size()==n&&activityName()==wy(Y_FREESHORT));}
    log<<"free analysis: nothing is played by itself for 2.5 s after a move pass"<<endl;
    quiz=false;practiceKind=0;change(0,2);
    // time controls: every preset, custom entry hidden unless chosen, byoyomi only in shogi
    for(int m=0;m<TM_COUNT;m++){timeMode=m;change(m>=TM_BYO&&m<=TM_BYO10?2:0,1);reset(game,1);TC c=tcOf(m);require(leftMs[0]==c.base*1000LL&&inc==c.inc*1000&&period==c.byo*1000LL);}
    timeMode=TM_5S;reset(0,1);wait(0);require(leftMs[0]==5000);menu=3;display(-1);require(findHit(350)<0);timeMode=TM_CUSTOM;customSec=7;customInc=1;display(-1);require(findHit(350)==350);
    reset(0,1);require(leftMs[0]==7000&&inc==1000);menu=0;timeMode=TM_BYO;reset(0,1);require(timeMode==TM_UNLIMITED);timeMode=0;
    log<<"time presets and custom entry pass"<<endl;
    // handicap shogi: the stronger player moves first without the removed pieces
    change(2,1);reset(2,1);root="lnsgkgsnl/7b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1";request();wait(0);require(!failed&&st.stm==1&&count(st.board.begin(),st.board.end(),'r')==0);
    log<<"rook handicap pass"<<endl;change(0,1);
    { // shogi files: KIF (UTF-8 and Shift_JIS), CSA, SFEN and USI keep capture, promotion and drop
     auto settleImport=[&]{long long lim=now()+9000;while((!importQueue().empty()||pending)&&now()<lim){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(importQueue().empty()&&!pending&&!failed);};
     change(2,2);reset(2,2);wait(0);int ply=0;for(S u:VS{"7g7f","3c3d","8h2b+","3a2b","B*4e"}){int k=st.find(fairyOf(u));require(k>=0);playMove(k);wait(++ply);}
     VS ids;for(int i:pathTo(cur))ids.push_back(tree[i].m.id);
     for(W name:{L"r.kifu",L"r.kif",L"r.csa"}){require(saveTo(name));require(openFrom(name));settleImport();VS got;for(int i:pathTo(cur))got.push_back(tree[i].m.id);require(got==ids);}
     S sf=sfenOf(st.fen);require(fenOfSfen(sf)==st.fen.substr(0,st.fen.find(' '))+" "+st.fen.substr(st.fen.find(' ')+1,1)+" - - 0 1"||fenOfSfen(sf).substr(0,40)==st.fen.substr(0,40));
     openInput(true);SetWindowTextW(edit,L"position startpos moves 7g7f 3c3d 8h2b+");finishInput(true);settleImport();require(pathTo(cur).size()==3&&tree[cur].m.id==ids[2]);
     reset(2,2);root="lnsgkgsnl/7b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1";request();wait(0);require(kifText().find("飛車落ち")!=S::npos);
     log<<"shogi KIF, KIF Shift_JIS, CSA, SFEN, USI and handicap header pass "<<sf<<endl;change(0,2);
    }
    { // tournaments: the four modes, byes, Blood Rounds reset, Duals pools and semifinals, corrections and files (synthetic entrants only)
     auto putF=[](const W&n,const S&t){ofstream f(std::filesystem::path(n),ios::binary);f.write(t.data(),t.size());};
     auto getF=[](const W&n){ifstream f(std::filesystem::path(n),ios::binary);return S((istreambuf_iterator<char>(f)),{});};
     auto fresh=[&](int mode,int n){tour=Tourney{};R=Resolved{};tour.mode=mode;for(int i=0;i<n;i++)tourAdd(L"P"+to_wstring(i+1));};
     auto go=[&]{require(tourStartOn(tour));R.rev=-1;refresh();assignTables(tour);tour.rev++;refresh();};
     auto readyGame=[&]{refresh();for(int i=0;i<(int)tour.games.size();i++)if(ready(tour,tour.games[i]))return i;return -1;};
     auto playAll=[&](std::function<int(int)> pick){for(int guard=0;guard<4000;guard++){int gi=readyGame();if(gi<0)return;require(tourResult(gi,pick(gi))==TR_OK);}require(false);};
     auto fav=[&](int gi){auto&g=tour.games[gi];return g.a<g.b?0:2;};
     auto losses=[&](int p){int n=0;for(auto&g:tour.games)if(g.bout>=0){int e=eff(tour,g);if((e==0||e==3)&&g.b==p)n++;if((e==2||e==4)&&g.a==p)n++;}return n;};
     auto played=[&]{int n=0;for(auto&g:tour.games)if(g.bout>=0&&g.result>=0)n++;return n;};
     auto noByeGames=[&]{for(auto&g:tour.games)if(g.bout>=0)require(g.a>=0&&g.b>=0&&g.result!=3&&g.result!=4&&g.result!=5);};
     // Exercise every game / mode pairing through the actual schedule, standings and file parser.
     for(int g=0;g<3;g++)for(int m=0;m<4;m++){
      fresh(m,m==3?18:8);tour.game=g;if(m==3){tour.teamSize=3;autoTeams(6);tour.pools=2;tour.advance=2;}
      if(m==2){tour.pools=2;tour.advance=2;}go();
      playAll([&](int i){auto&b=tour.games[i];return m==3?(tour.players[b.a].team<tour.players[b.b].team?0:2):fav(i);});
      require(champion()==0);Tourney copy;require(tourParse(tourText(tour),copy)&&tourText(tour)==tourText(copy));
     }
     log<<"10: 12 game/format combinations to champion and round trip, including three-board six-school duals PASS"<<endl;
     { // Crash after the fourth occurrence, before the result reaches the organizer.
      fresh(0,4);tour.game=SHOGI;go();int i=readyGame();auto&g=tour.games[i];g.digital=true;
      int first=g.a,second=g.b;W path=L"k10-repeat.ktour";require(recoveryEnable(path));
      NetMatch x;x.mid=i;x.game=SHOGI;x.player[0]=first;x.player[1]=second;
      for(int j=0;j<3;j++)for(auto s:{"e1f2","e9f8","f2e1","f8e9"})x.moves.push_back(s);
      Request r;r.game=SHOGI;r.moves=x.moves;Engines arb;x.st=arb.state(r);require(x.st.end==3&&!x.st.cause);
      x.end=3;x.rev=12;require(recovery.record(x));recoveryClose();require(tourOpen(path));
      require(tour.games[i].seat(0)==second&&tour.games[i].seat(1)==first&&!tour.games[i].digital&&tour.games[i].result<0);
      recoveryClose();require(tourOpen(path));auto&y=tour.games[i];require(y.switched&&y.score(1)==2&&y.score(2)==0);
      require(!repeatShogi(i,2,C_PERPETUAL)&&!repeatShogi(i,3,C_AGREED));
      y.digital=true;require(recoverySave(tour));require(tourResult(i,y.score(1),-1,true)==TR_OK&&tour.games[i].result==2);
      recoveryClose();log<<"10: JSA fourfold pending at crash, sides exchanged, replay result mapped to bracket PASS"<<endl;
     }
     // Knockout: five entrants, three byes that are never games; seed 1 wins; a third-place match with eight
     fresh(0,5);go();require(nowPlaying().size()==2&&onDeck().empty()); // 4 v 5, and 2 v 3 at once: their first-round byes are not games
          playAll(fav);require(champion()==0&&played()==4);noByeGames();
     fresh(0,8);tour.third=true;go();playAll(fav);require(champion()==0&&played()==8&&placements().size()==4&&placements()[2].second==2);
     log<<"Knockout: byes are not games, seeding, third place pass"<<endl;
     // Blood Rounds: everyone but the champion loses exactly twice; the reset is played only when the lower-bracket champion wins the grand final
     for(int n:{6,7,8,13}){fresh(1,n);go();playAll(fav);require(champion()==0&&played()==2*n-2&&R.out[tour.resetB]==3);for(int p=1;p<n;p++)require(losses(p)==2);noByeGames();
      fresh(1,n);go();playAll([&](int gi){auto&g=tour.games[gi];return g.bout==tour.finalB?2:fav(gi);});
      require(champion()==0&&played()==2*n-1&&losses(0)==1);for(int p=1;p<n;p++)require(losses(p)==2);}
     log<<"Blood Rounds double elimination, grand final and reset (6, 7, 8, 13 entrants) pass"<<endl;
     // Gauntlet: one group of five (a bye each round, never a game), then two groups of four with finals
     fresh(2,5);go();require(tour.bouts.size()==10);for(int p=0;p<5;p++){int k=0;for(auto&g:tour.games)k+=g.a==p||g.b==p;require(k==4);}
     {map<int,set<int>> seen;for(auto&b:tour.bouts)for(int s:{0,1}){require(!seen[b.round].count(b.e[s]));seen[b.round].insert(b.e[s]);}}
     int gi0=readyGame();require(tourResult(gi0,1)==TR_OK);require(tourResult(gi0,1)==TR_SAME);int rv=tour.games[gi0].rev;require(tourResult(gi0,0,rv-1)==TR_STALE&&tour.games[gi0].result==1);
     require(tourUndo()&&tour.games[gi0].result==-1&&tourResult(gi0,1,rv)==TR_STALE);require(tourResult(gi0,1,tour.games[gi0].rev)==TR_OK);
     require(tourWithdraw(4));playAll(fav);{auto rows=poolRows(tour,R,0);float total=0;for(auto&x:rows)total+=x.pts;require(fabsf(total-10)<.01f&&rows.size()==5&&rows.back().e==4&&R.done[0]);}
     require(champion()>=0);noByeGames();
     fresh(2,8);tour.pools=2;tour.advance=2;go();require(poolsOf(tour)==2);playAll(fav);require(champion()==0&&placements().size()>=3);
     log<<"Gauntlet groups, a repeated result, a stale result, undo, withdrawal forfeits, finals pass"<<endl;
     // Duals: six schools in two pools of three, the top two of each to the semifinals, a third-place match
     fresh(3,24);tour.teamSize=4;autoTeams(6);tour.pools=2;tour.advance=2;tour.third=true;go();
     {int pool=0,semi=0;for(auto&b:tour.bouts){pool+=b.stage==ST_POOL;semi+=b.stage==ST_MAIN&&b.round==0;}require(pool==6&&semi==2);}
     auto teamFav=[&](int gi){auto&g=tour.games[gi];return tour.players[g.a].team<tour.players[g.b].team?0:2;};
     playAll(teamFav);require(champion()==0&&placements().size()==4);for(auto&b:tour.bouts)require(b.games.size()==4);
     {auto rows=poolRows(tour,R,0);require(rows.size()==3&&rows[0].pts==4&&rows[0].bp==8);}
     // a tied knockout dual: the top board that was won decides, or the organizer does
     fresh(3,8);tour.teamSize=4;autoTeams(2);tour.pools=0;go();playAll([](int){return 0;});require(champion()==R.ent[tour.finalB][0]);
     fresh(3,8);tour.teamSize=4;autoTeams(2);tour.pools=0;tour.tieDual=1;go();playAll([](int){return 0;});require(champion()<0&&tourDecide(tour.finalB,1)&&champion()==R.ent[tour.finalB][1]);
     require(tourUndo()&&champion()<0);
     // a substitute takes a board before it has a result
     fresh(3,10);tour.teamSize=4;autoTeams(2);tour.pools=0;go();{int g=readyGame();int before=tour.games[g].a;require(tourSubstitute(g,0)&&tour.games[g].a!=before&&tour.players[tour.games[g].a].team==tour.players[before].team);}
     log<<"Duals: six schools, two pools, semifinals, third place, tied duals, substitution pass"<<endl;
     // capacity: 64 and 128 entrants, every result entered one at a time through the same checks the organizer uses
     {double t0=clockMs();fresh(0,128);go();playAll(fav);require(champion()==0&&played()==127);double k1=clockMs()-t0;
      t0=clockMs();fresh(1,128);go();playAll(fav);require(champion()==0&&played()==254);double k2=clockMs()-t0;
      t0=clockMs();fresh(2,64);tour.pools=8;tour.advance=2;go();playAll(fav);require(champion()==0);int g64=played();double k3=clockMs()-t0;
      t0=clockMs();fresh(3,128);tour.teamSize=8;autoTeams(16);tour.pools=4;tour.advance=2;go();playAll(teamFav);require(champion()==0);int g4=played();double k4=clockMs()-t0;
      S text=tourText(tour);log<<"capacity: Knockout 128 (127 games) "<<k1<<" ms, Blood Rounds 128 (254 games) "<<k2<<" ms, Gauntlet 64 in 8 groups ("<<g64<<" games) "<<k3<<" ms, Duals 128 players in 16 teams ("<<g4<<" games) "<<k4<<" ms, file "<<text.size()<<" bytes pass"<<endl;}
     // a correction never silently rewrites a later match that already has a result
     fresh(0,4);go();playAll(fav);int semi=-1,fin=tour.bouts[tour.finalB].games[0];for(auto&b:tour.bouts)if(b.round==0&&b.stage==ST_MAIN&&semi<0)semi=b.games[0]; // seed 1 against seed 4
     S before=tourText(tour);require(tourResult(semi,2)==TR_DEPENDS&&tourText(tour)==before);require(tourResult(semi,1)==TR_INVALID);
     require(tourResult(fin,-1)==TR_OK&&tourResult(semi,2)==TR_OK);playAll(fav);require(champion()!=0);
     log<<"dependent results are refused, not erased; knockout draws are refused pass"<<endl;
     // files: a full round trip, a template keeps only the setup, damaged files change nothing
     fresh(3,24);tour.teamSize=4;autoTeams(6);tour.pools=2;tour.advance=2;go();for(int i=0;i<9;i++){int g=readyGame();tourResult(g,teamFav(g));}
     S text=tourText(tour);require(tourSave(L"k09.ktour"));Tourney keep=tour;tour=Tourney{};require(tourOpen(L"k09.ktour")&&tourText(tour)==text);
     require(tourSave(L"k09.ktemplate",true));{Tourney t;require(tourParse(getF(L"k09.ktemplate"),t)&&t.players.empty()&&t.teams.size()==6&&!t.started);}
     VS bad={"","kralle-tournament 1\n","kralle-tournament 2\n",text.substr(0,text.size()/2)+"\nbout x\n","kralle-tournament 2\nsettings 9 1 0 0 4 0 0 0 1 0 0 0 0 11\n"};
     {S t=text;size_t p=t.find("\ngame ");p=t.find(' ',p+6);t.replace(p+1,0,"9");bad.push_back(t);} // a game in a bout that does not exist
     {S t=text;size_t p=t.rfind("\nbout ");t.insert(p+1,"bout 1 0 -1 999 -1 -1 -1 -1 -1 -1 0\n");bad.push_back(t);} // a source that is not earlier: a cycle
     {S t=text;size_t p=t.find(" -1 0 0 0\n",t.find("\ngame "));(void)p;S g="game 0 0 0 1 0 0 0 1 0 0\n";bad.push_back(t+g);} // a result for players who are not in that bout
     {S t="kralle-tournament 2\nsettings 0 1 0 0 4 0 0 0 1 0 0 0 0 11\n";for(int i=0;i<600;i++)t+="player -1 0 1 X\n";bad.push_back(t);}
     for(auto&b:bad){putF(L"bad09.ktour",b);require(!tourOpen(L"bad09.ktour")&&tourText(tour)==text);}
     {S big(4000001,'x');putF(L"bad09.ktour",big);require(!tourOpen(L"bad09.ktour"));}
     log<<"tournament v2 files: round trip, template, "<<bad.size()<<" damaged files refused pass"<<endl;
     // spreadsheets and printing: formulas are neutralised, markup is escaped
     tour=Tourney{};R=Resolved{};putF(L"k09.csv","name,team\n=HYPERLINK(\"x\"),Red\n\"Doe, J\",Blue\n+1,Red\n@SUM(A1),Blue\nPlain\n");require(csvImport(L"k09.csv")==5);
     require(tour.players[0].name[0]==L'\''&&tour.players[1].name==L"Doe, J"&&tour.teams.size()==2);tourAdd(L"<b>x</b>&\"");tour.mode=0;go();
     require(csvExport(L"k09out.csv"));{S c=getF(L"k09out.csv");require(c.find(",\"=")==S::npos&&c.find(",\"+")==S::npos&&c.find(",\"@")==S::npos);}
     require(printExport(L"k09.html"));{S h=getF(L"k09.html");require(h.find("<b>x")==S::npos&&h.find("&lt;b&gt;x&lt;/b&gt;&amp;&quot;")!=S::npos&&h.find("<script")==S::npos);}
     log<<"CSV import/export formula guard and printable page escaping pass"<<endl;
     // every organizer tab and spectator page draws; the public display has no controls
     fresh(1,9);go();for(int i=0;i<5;i++){int g=readyGame();tourResult(g,fav(g));}
     menu=7;for(orgTab=0;orgTab<5;orgTab++)display(120+orgTab);orgTab=0;menu=8;for(specPage=0;specPage<6;specPage++){display(130+specPage);require(hits.empty());}specPage=0;
     fresh(3,24);tour.teamSize=4;autoTeams(6);tour.pools=2;tour.advance=2;go();for(int i=0;i<6;i++){int g=readyGame();tourResult(g,teamFav(g));}for(specPage=0;specPage<6;specPage++){display(140+specPage);require(hits.empty());}specPage=0;
     menu=7;for(orgTab=0;orgTab<5;orgTab++)display(150+orgTab);{int keepLang=lang;for(int L:{7,3,8}){lang=L;for(orgTab=0;orgTab<5;orgTab+=2)display(160+L*10+orgTab);orgTab=4;display(164+L*10);}lang=keepLang;}orgTab=0;menu=0;
     tour=keep;R.rev=-1;
     log<<"organizer and spectator screens draw for every page pass"<<endl;
    }
    { // FIDE 9.6: fivefold repetition ends a game by itself; threefold only lets the player to move claim
     change(0,1);reset(0,1);wait(0);int ply=0;for(int c=0;c<4;c++)for(S u:VS{"g1f3","g8f6","f3g1","f6g8"}){int k=st.find(u);require(k>=0&&!st.end);playMove(k);wait(++ply);if(ply==8)require(claimable()&&repCount()==3);}
     require(st.end==3&&st.cause==102);reset(0,1);wait(0);root="4k3/8/8/8/8/8/3R4/4K3 w - - 149 120";request();wait(0);{int k=st.find("d2d3");require(k>=0);playMove(k);wait(1);}require(st.end==3&&st.cause==103);
     root.clear();change(0,2);log<<"fivefold and seventy-five-move automatic ends, threefold claim pass"<<endl;}
    { // Kralle Link on this computer (loopback): the real host and referee, real TLS through Schannel, synthetic players only
     struct Peer{SOCKET s=INVALID_SOCKET;kl::Tls t;deque<S> got;bool closed=false;int live=0;
      ~Peer(){if(s!=INVALID_SOCKET)closesocket(s);}
      void flush(){while(!t.out.empty()){int n=::send(s,t.out.data(),(int)t.out.size(),0);if(n>0){t.out.erase(0,n);continue;}if(WSAGetLastError()!=WSAEWOULDBLOCK)closed=true;break;}}
      void poll(){if(closed)return;char b[16384];while(t.in.size()<2*MAXFRAME){int n=recv(s,b,sizeof b,0);if(n>0){t.in.append(b,n);continue;}if(n==0||WSAGetLastError()!=WSAEWOULDBLOCK)closed=true;break;}
       if(!t.open)t.handshake();for(int rep=0;rep<64;rep++){size_t before=t.in.size();if(t.open)t.decrypt();S m;while(kl::take(t.plain,m)>0){if(m.rfind("PING ",0)==0){say("PONG "+m.substr(5));continue;}if(m.rfind("LIVE ",0)==0){live++;continue;}if(m.rfind("TOUR ",0)==0)continue;got.push_back(m);}if(t.in.empty()||t.in.size()==before||!t.open)break;}flush();}
      void say(const S&m){t.send(kl::frame(m));flush();}
     };
     auto pct=[](vector<double> v,int p){sort(v.begin(),v.end());return v.empty()?0.0:v[min(v.size()-1,v.size()*p/100)];};
     auto line=[&](const char*name,const vector<double>&v){log<<name<<" ms n="<<v.size()<<" p50="<<pct(v,50)<<" p95="<<pct(v,95)<<" p99="<<pct(v,99)<<" max="<<pct(v,100)<<endl;};
     auto field=[](const S&m,int i){VS w=split(m.substr(0,m.find('\n')));return i<(int)w.size()?w[i]:S();};
     auto mem=[]{PROCESS_MEMORY_COUNTERS_EX c{};c.cb=sizeof c;K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&c,sizeof c);return make_pair(c.WorkingSetSize/1048576.0,c.PrivateUsage/1048576.0);};
     auto pumpUI=[&]{MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);};
     CredHandle cc;require(kl::credentials(cc,false,nullptr));vector<unique_ptr<Peer>> peers;
     auto pollAll=[&](int ms){vector<WSAPOLLFD> f;for(auto&q:peers)if(!q->closed)f.push_back({q->s,POLLRDNORM,0});if(!f.empty())WSAPoll(f.data(),(ULONG)f.size(),ms);for(auto&q:peers)q->poll();pumpUI();};
     auto connectPeer=[&](int port)->Peer*{auto p=make_unique<Peer>();p->s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons((u_short)port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
      if(connect(p->s,(sockaddr*)&a,sizeof a)!=0)return nullptr;u_long nb=1;ioctlsocket(p->s,FIONBIO,&nb);BOOL nd=TRUE;setsockopt(p->s,IPPROTO_TCP,TCP_NODELAY,(char*)&nd,sizeof nd);p->t.cred=&cc;p->t.handshake();p->flush();
      peers.push_back(std::move(p));Peer*q=peers.back().get();long long lim=now()+5000;while(!q->t.open&&!q->closed&&now()<lim)pollAll(5);return q->t.open?q:nullptr;};
     auto waitMsg=[&](Peer*p,const S&prefix,int ms=5000)->S{long long lim=now()+ms;for(;;){for(auto it=p->got.begin();it!=p->got.end();++it)if(it->rfind(prefix,0)==0){S m=*it;p->got.erase(it);return m;}if(p->closed||now()>lim)return S();pollAll(2);}};
     auto waitClosed=[&](Peer*p,int ms=5000){long long lim=now()+ms;while(!p->closed&&now()<lim)pollAll(5);return p->closed;};
     auto hello=[&](Peer*p,const S&code,const S&alias){p->say("HELLO "+to_string(LINK_VERSION)+" "+code+"\n"+alias);return waitMsg(p,"WELCOME");};
     auto waitUntil=[&](std::function<bool()> f,int ms=8000){long long lim=now()+ms;while(!f()&&now()<lim)pollAll(5);return f();};
     Tourney keepT=tour;tour=Tourney{};R=Resolved{};for(int i=0;i<32;i++)tourAdd(L"P"+to_wstring(i+1));tour.tm=0;require(tourStartOn(tour));R.rev=-1;refresh();assignTables(tour);tour.rev++;refresh();
     auto m0=mem();require(!hosting()&&!linked()); // nothing listens until the organizer asks
     hostStart();menu=7;orgTab=4;display(-1);menu=0;/* drawn, not saved: the screen shows this computer's address */require(hosting());int port=host.port;S fp=host.fingerprint();S cP=host.code(R_PLAYER),cS=host.code(R_SPECTATOR),cK=host.code(R_SCORE);require(fp.size()==32&&cP!=cS&&cS!=cK);
     // the real client: verified host, encrypted, then a spectator
     require(client.setInvitation("kralle://127.0.0.1:"+to_string(port)+"/"+cS));client.alias=L"Watcher";require(client.start());require(waitUntil([&]{return client.status==2;}));
     W proto=client.proto;require(proto==L"TLS 1.3"||proto==L"TLS 1.2");require(client.role==R_SPECTATOR);client.close();
     sockaddr_in bound{};int blen=sizeof bound;require(getsockname(host.ls[0],(sockaddr*)&bound,&blen)==0&&bound.sin_addr.s_addr==htonl(INADDR_LOOPBACK));
     // a host that cannot prove the invitation's key gets nothing: not the code, not the alias
     {S bytes;require(kl::unb32(cP,bytes,32));S forged=bytes;forged[0]^=1;long long before=host.framesIn;
      require(client.setInvitation("127.0.0.1:"+to_string(port)+" "+kl::group(kl::b32(forged))));require(client.start());require(waitUntil([&]{return client.status==4;}));
      require(client.failure==2&&host.framesIn==before);client.close();
      S wrong=bytes;wrong[19]^=1;require(client.setInvitation("127.0.0.1:"+to_string(port)+" "+kl::group(kl::b32(wrong))));long long w0=now();require(client.start());bool w4=waitUntil([&]{return client.status==4;});
      if(!w4||client.failure!=2)log<<"DIAG pin status "<<client.status<<" failure "<<client.failure<<" after "<<now()-w0<<" ms, host refused "<<host.refused<<" conns "<<host.conns.size()<<endl;require(w4&&client.failure==2);client.close();}
     log<<"Kralle Link: "<<utf8(proto)<<", pinned host key, a forged host gets nothing, a wrong code is refused pass"<<endl;
     // 32 computers, 16 matches at once: the organizer's tournament assigns them by alias and starts each game
     vector<Peer*> seat(32,nullptr);vector<double> joinMs;
     for(int i=0;i<32;i++){double t0=clockMs();Peer*p=connectPeer(port);require(p&&kl::same(p->t.peerFingerprint(),fp));S welcome=hello(p,cP,"P"+to_string(i+1));require(field(welcome,1)=="0");joinMs.push_back(clockMs()-t0);
      host.post("assign "+field(welcome,2)+" "+to_string(i));seat[i]=p;}
     Peer*spec=connectPeer(port);require(spec&&field(hello(spec,cS,"Screen"),1)=="1");
     map<int,pair<Peer*,Peer*>> games;
     require(waitUntil([&]{for(int i=0;i<32;i++){S m=waitMsg(seat[i],"MATCH",0);if(m.empty())continue;int mid=stoi(field(m,1)),side=stoi(field(m,3));(side?games[mid].second:games[mid].first)=seat[i];}
      int full=0;for(auto&g:games)full+=g.second.first&&g.second.second;return full==16;},15000));
     menu=7;orgTab=4;pollAll(50);display(-1);orgTab=1;display(-1);menu=8;display(-1);require(hits.empty());menu=0;
     { // streamer check: no spectator page ever draws an invitation, a kralle:// link, an address or the port
      vector<W> secret;for(int r=0;r<3;r++){secret.push_back(wide(host.code(r)));secret.push_back(wide(host.code(r).substr(0,11)));}secret.push_back(L"kralle://");secret.push_back(L":"+to_wstring(host.port));secret.push_back(to_wstring(host.port));
      for(auto&a:kl::localAddresses())secret.push_back(wide(a));secret.push_back(L"127.0.0.1");
      menu=8;int pages=0;size_t texts=0;for(int f=0;f<2;f++){specFormal=f;for(specPage=0;specPage<6;specPage++){drawnText.clear();recordText=true;display(-1);recordText=false;texts+=drawnText.size();pages++;
       for(auto&t:drawnText)for(auto&s:secret)if(!s.empty()&&t.find(s)!=W::npos){log<<"DIAG spectator page "<<specPage<<" shows private text"<<endl;require(false);}}}
      specPage=0;specFormal=false;require(texts>40);menu=7;orgTab=4;drawnText.clear();recordText=true;display(-1);recordText=false;bool hostSees=false;for(auto&t:drawnText)if(t.find(secret[0])!=W::npos)hostSees=true;require(hostSees); // the check can see codes where they belong
      menu=0;log<<"spectator screens: "<<pages<<" pages, "<<texts<<" strings, no invitation, link, address or port while hosting 32 clients pass"<<endl;}
     spec->say("GRID 1");set<int> watched;for(int i=0;i<16;i++){S packet=waitMsg(spec,"BOARD ");require(!packet.empty());watched.insert(stoi(field(packet,1)));}require(watched.size()==16);
     for(int count:{4,8,16}){gridOpen(count);display(160+count);require(gridIds.size()==count&&hits.empty());
      vector<double> costs;for(int f=0;f<12;f++){double t=clockMs();G::Bitmap buf(1260,810,PixelFormat32bppPARGB);G::Graphics cv(&buf);g=&cv;drawGrid(1260);g=nullptr;costs.push_back(clockMs()-t);}
      log<<"All Boards "<<count<<" ";stats(log,"cached projector redraw",costs);
      gridPick(45,120);display(-1);require(gridSolo>=0&&gridIds.size()==1);gridKey(VK_ESCAPE);}
     gridOpen(0);menu=0;
     auto m1=mem();int firstMid=games.begin()->first;spec->say("WATCH "+to_string(firstMid));require(!waitMsg(spec,"STATE "+to_string(firstMid)).empty());
     VS fool={"f2f3","e7e5","g2g4","d8h4"};vector<double> rtt,specMs;
     for(int k=0;k<4;k++){map<int,double> sent;for(auto&[mid,pr]:games){Peer*mover=k%2?pr.second:pr.first;sent[mid]=clockMs();mover->say("MOVE "+to_string(mid)+" "+to_string(k)+" "+fool[k]);}
      for(auto&[mid,pr]:games){Peer*mover=k%2?pr.second:pr.first;S st=waitMsg(mover,"STATE "+to_string(mid)+" "+to_string(k+1)+" ");require(!st.empty());rtt.push_back(clockMs()-sent[mid]);
       if(mid==firstMid){require(!waitMsg(spec,"STATE "+to_string(mid)+" "+to_string(k+1)+" ").empty());specMs.push_back(clockMs()-sent[mid]);}
       if(k==3)require(field(st,3)=="2");}}
     auto done16=[&]{int n=0;for(auto&[mid,pr]:games)n+=tour.games[mid].result==2;return n==16;};
     require(waitUntil(done16));{int logged=0;for(auto&l:tour.log)logged+=l.kind==0;require(logged==16);}
     map<int,pair<Peer*,Peer*>> next;require(waitUntil([&]{for(int i=0;i<32;i++){S m=waitMsg(seat[i],"MATCH",0);if(m.empty())continue;int mid=stoi(field(m,1)),side=stoi(field(m,3));(side?next[mid].second:next[mid].first)=seat[i];}
      int full=0;for(auto&g:next)full+=g.second.first&&g.second.second;return full==8;},15000));
     auto m2=mem();
     double refMB=0,refPriv=0;{PROCESS_MEMORY_COUNTERS_EX cx{};cx.cb=sizeof cx;if(host.rules.rules.proc&&K32GetProcessMemoryInfo(host.rules.rules.proc,(PROCESS_MEMORY_COUNTERS*)&cx,sizeof cx)){refMB=cx.WorkingSetSize/1048576.0;refPriv=cx.PrivateUsage/1048576.0;}}
     line("Kralle Link join (TCP + TLS + invitation) on loopback",joinMs);line("Kralle Link move to confirmed state, 16 matches at once, loopback",rtt);line("Kralle Link move to a watching screen",specMs);
     log<<"process memory MB (whole test process: window, engines, 33 test peers and host) before host "<<m0.first<<"/"<<m0.second<<" with 16 matches "<<m1.first<<"/"<<m1.second<<" after 16 results "<<m2.first<<"/"<<m2.second<<" (working set/private); the host's referee engine process "<<refMB<<" MB working set, "<<refPriv<<" MB committed"<<endl;
     {int km=menu,kt=orgTab;menu=7;orgTab=4;display(208);menu=km;orgTab=kt;} // the waiting room with real connections
     log<<"32 synthetic clients, 16 simultaneous digital games to 16 recorded results, 8 next-round games started by themselves pass"<<endl;
     {long long df=host.deltaFrames,db=host.deltaBytes,ff=host.fullFrames,fb=host.fullBytes;require(df>0);
      {long long r0=host.resyncs;for(int k=0;k<50;k++)seat[0]->say("RESYNC");pollAll(600);long long got=host.resyncs-r0;require(got>=1&&got<=1&&!seat[0]->closed);
       log<<"RESYNC flood: 50 requests in 0.6 s gave "<<got<<" full copy pass"<<endl;}
      log<<"tournament updates to 33 computers during 16 results: "<<df<<" deltas ("<<db<<" bytes) and "<<ff<<" full snapshots ("<<fb<<" bytes)"<<endl;}
     {Tourney a;a.mode=2;a.pools=2;a.tm=0;for(int i=0;i<128;i++)a.players.push_back({L"S"+to_wstring(i+1),-1,false,true});require(tourStartOn(a));{Resolved rr;resolve(a,rr);}assignTables(a);
      S A=tourText(a,true);Tourney b=a;for(auto&g:b.games)if(g.result<0&&g.a>=0&&g.b>=0){g.result=2;g.rev++;break;}b.rev++;S B=tourText(b,true);
      S d=makeDelta(A,B),out;require(d.size()<200&&applyDelta(A,d,out)&&out==B&&fnv64(out)==fnv64(B));
      S bad=d;bad[bad.size()-3]^=1;S out2;require(!applyDelta(A,bad,out2)||fnv64(out2)!=fnv64(B)); // a damaged change never passes the hash
      require(!applyDelta(A,"5\n9\tx\n",out2)&&!applyDelta(A,"x\n",out2)); // out-of-range lines and nonsense are refused
      log<<"incremental tournament update: one result in a 128-player Gauntlet is "<<d.size()<<" bytes instead of "<<B.size()<<"; rebuilt text matches its hash pass"<<endl;}
     // a tournament larger than one frame (a 128-player Gauntlet) reaches a screen in parts and reads back whole
     {Tourney big;big.mode=2;big.pools=2;big.tm=0;for(int i=0;i<128;i++)big.players.push_back({L"S"+to_wstring(i+1),-1,false,true});require(tourStartOn(big));{Resolved rr;resolve(big,rr);}assignTables(big);S text=tourText(big,true);require(text.size()>MAXFRAME);
      int keepRev;S keepSnap;{lock_guard<mutex> l(host.m);keepSnap=host.snapshot;keepRev=host.snapRev;host.snapshot=text;host.snapRev=keepRev+1000;}
      Peer*p=connectPeer(port);require(p&&field(hello(p,cS,"Wall"),1)=="1");TourParts tp;S whole;long long r=-1,pol=0;bool done=false;int parts=0;
      for(long long lim=now()+10000;!done&&now()<lim;){S m=waitMsg(p,"TOURP ",2000);if(m.empty())break;size_t nl=m.find('\n');parts++;done=tp.add(split(m.substr(0,nl)),m.substr(nl+1),whole,r,pol);}
      require(done&&whole==text&&r==keepRev+1000);Tourney back;require(tourParse(whole,back)&&back.players.size()==128&&back.games.size()==big.games.size());
      {TourParts bad;S out;long long rr,pp;require(!bad.add(split("TOURP 5 0 1 3"),"x",out,rr,pp)&&!bad.add(split("TOURP 5 0 0 3"),"a",out,rr,pp)&&!bad.add(split("TOURP 5 0 2 3"),"c",out,rr,pp)&&bad.acc.empty());} // out of order: dropped
      {lock_guard<mutex> l(host.m);host.snapshot=keepSnap;host.snapRev=keepRev;}
      log<<"large tournament over Kralle Link: "<<text.size()<<" bytes in "<<parts<<" parts, reassembled and parsed; out-of-order parts dropped pass"<<endl;}
     // what the host refuses: replay, out of turn, illegal moves, other people's matches, results from a player
     auto&[nm,np]=*next.begin();Peer*w0=np.first,*b0=np.second;int om=-1;pair<Peer*,Peer*> op;for(auto&[mid,pr]:games)if(om<0&&pr.first!=w0&&pr.second!=w0&&pr.first!=b0&&pr.second!=b0){om=mid;op=pr;} // a match neither of them sat in
     pollAll(30);for(Peer*p:{w0,b0,op.first,spec})p->got.clear();
     w0->say("MOVE "+to_string(om)+" 0 f2f3");require(waitMsg(w0,"NOTE ")=="NOTE refused");                       // a match this computer does not sit in
     op.first->say("MOVE "+to_string(om)+" 0 f2f3");require(field(waitMsg(op.first,"STATE "+to_string(om)+" "),2)=="4"); // a replayed first move: the finished game answers, unchanged
     b0->say("MOVE "+to_string(nm)+" 0 e7e5");require(field(waitMsg(b0,"STATE "+to_string(nm)+" "),2)=="0");           // out of turn
     w0->say("MOVE "+to_string(nm)+" 0 e2e5");require(waitMsg(w0,"NOTE ")=="NOTE illegal");                        // not a legal move
     w0->say("MOVE "+to_string(nm)+" 5 e2e4");require(field(waitMsg(w0,"STATE "+to_string(nm)+" "),2)=="0");           // a future ply
     w0->say("RESULT "+to_string(nm)+" 0 0");require(waitMsg(w0,"NOTE ")=="NOTE refused");                          // players do not enter results
     spec->say("MOVE "+to_string(nm)+" 0 e2e4");require(waitMsg(spec,"NOTE ")=="NOTE refused");                     // spectators do not play
     w0->say("MOVE "+to_string(nm)+" 0 e2e4");require(field(waitMsg(w0,"STATE "+to_string(nm)+" 1 "),3)=="0");       // the right move still works
     // a scorekeeper enters a physical board's result, never a digital one, and never on a stale revision
     Peer*sk=connectPeer(port);require(sk&&field(hello(sk,cK,"Desk"),1)=="2");
     sk->say("RESULT "+to_string(nm)+" "+to_string(tour.games[nm].rev)+" 0");require(waitMsg(sk,"NOTE ")=="NOTE refused");
     {Tourney t=tour;t.games[om].digital=false;commit(t);}int rv=tour.games[om].rev;
     sk->say("RESULT "+to_string(om)+" "+to_string(rv)+" 0");require(waitMsg(sk,"NOTE ")=="NOTE refused"); // would change who reached the next round: refused, not erased
     sk->say("RESULT "+to_string(om)+" "+to_string(rv+7)+" 2");require(waitMsg(sk,"NOTE ")=="NOTE refused");
     sk->say("RESULT "+to_string(om)+" "+to_string(rv)+" 2");require(waitMsg(sk,"NOTE ")=="NOTE recorded");   // the same result again changes nothing
     log<<"host refuses other seats, replays, out-of-turn, illegal and future moves, player results, spectator moves, stale and dependent scorekeeper results pass"<<endl;
     // damaged traffic: each case closes only that connection
     {Peer*p=connectPeer(port);require(p);p->say("HELLO 2 "+cP);require(waitMsg(p,"DENY")=="DENY version"&&waitClosed(p));}
     {Peer*p=connectPeer(port);require(p);p->say("RESULT 0 0 0");require(waitMsg(p,"DENY")=="DENY refused"&&waitClosed(p));}
     {Peer*p=connectPeer(port);require(p);p->t.send(S("\x00\x01\x11\x70",4)+S(64,'x'));p->flush();require(waitClosed(p));}          // claims a 70 000-byte message
     {Peer*p=connectPeer(port);require(p);p->say(S(3000,'A'));require(waitClosed(p));}                                              // a 3000-byte command line
     {Peer*p=connectPeer(port);require(p);p->say(S("HELLO\x01",6));require(waitClosed(p));}                                        // control characters
     {Peer*p=connectPeer(port);require(p);p->t.out+=S("\x17\x03\x03\x00\x40",5)+kl::rnd(64);p->flush();require(waitClosed(p));}   // a forged encrypted record: it fails authentication
     {Peer*p=connectPeer(port);require(p);require(!field(hello(p,cS,"Flood"),1).empty());S burst;for(int i=0;i<400;i++)p->t.send(kl::frame("PING "+to_string(i)));p->flush();require(waitClosed(p));} // flooding
     spec->say("PING 7");require(waitMsg(spec,"PONG")=="PONG 7");
     log<<"version, unauthenticated, oversized, overlong, control-character, non-TLS and flooding connections closed; others unaffected pass"<<endl;
     // a dropped computer comes back to its own seat with its token; a made-up token does not
     {Peer*p=connectPeer(port);S w=hello(p,cS,"Back");S id=field(w,2),tok=field(w,3);host.post("drop "+id);require(waitClosed(p));
      Peer*q=connectPeer(port);q->say("RESUME 1 "+tok);require(field(waitMsg(q,"WELCOME"),2)==id);
      Peer*r=connectPeer(port);r->say("RESUME 1 "+kl::hex(kl::rnd(16)));require(waitMsg(r,"DENY")=="DENY expired");
      Peer*z=connectPeer(port);z->say("RESUME 1 "+tok);require(waitMsg(z,"DENY")=="DENY expired");}                 // a used token is spent
     // new codes stop the old ones; codes expire
     host.post("codes");{Peer*p=connectPeer(port);p->say("HELLO 1 "+cS);require(waitMsg(p,"DENY")=="DENY code");}
     S fresh=host.code(R_SPECTATOR);host.post("expire");{Peer*p=connectPeer(port);require(p);pollAll(20);p->say("HELLO 1 "+fresh);require(waitMsg(p,"DENY")=="DENY expired");}
     log<<"reconnection by token, made-up and spent tokens, revoked and expired codes pass"<<endl;
     // stopping: sockets closed, the temporary key deleted, nothing left listening
     hostStop();require(!hosting());waitUntil([&]{for(auto&p:peers)if(!p->closed)return false;return true;},5000);
     {SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons((u_short)port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);require(connect(s,(sockaddr*)&a,sizeof a)!=0);closesocket(s);}
     {NCRYPT_PROV_HANDLE pv=0;require(NCryptOpenStorageProvider(&pv,MS_KEY_STORAGE_PROVIDER,0)==ERROR_SUCCESS);NCryptKeyName*k=nullptr;PVOID stt=nullptr;W mine=L"Kralle-Link-"+to_wstring(GetCurrentProcessId())+L"-";int left=0;
      while(NCryptEnumKeys(pv,nullptr,&k,&stt,0)==ERROR_SUCCESS){if(k&&W(k->pszName).rfind(mine,0)==0)left++;if(k)NCryptFreeBuffer(k);k=nullptr;}if(stt)NCryptFreeBuffer(stt);NCryptFreeObject(pv);require(left==0);}
     // large-tournament study (opt-in: --exercise --scale). Synthetic names only; loopback only.
     if(W(GetCommandLineW()).find(L" --scale")!=W::npos){
      log<<"SCALE study: entrants registered | bouts | games | start ms | resolve ms | tables ms | snapshot bytes | result commit ms p50/p95 over first 150 results"<<endl;
      for(int N:{32,128,256,512,1000})for(int mode=0;mode<4;mode++){
       Tourney T;T.mode=mode;T.tm=0;for(int i=0;i<N;i++)T.players.push_back({L"S"+to_wstring(i+1),-1,false,true});
       if(mode==2){T.pools=(N+63)/64;T.advance=2;}
       if(mode==3){int teams=min(64,max(2,N/8));for(int t=0;t<teams;t++)T.teams.push_back({L"Team "+to_wstring(t+1),t%8,-1,false});for(int i=0;i<N;i++)T.players[i].team=i%teams;T.teamSize=4;T.pools=0;}
       double t0=clockMs();bool ok=tourStartOn(T);double tStart=clockMs()-t0;if(!ok){log<<"SCALE N="<<N<<" mode "<<mode<<" refused, startProblem "<<startProblem<<endl;continue;}
       Resolved r2;t0=clockMs();resolve(T,r2);double tRes=clockMs()-t0;t0=clockMs();assignTables(T);double tTab=clockMs()-t0;size_t snap=tourText(T,true).size();
       tour=T;R.rev=-1;refresh();vector<double> cost;
       for(int round=0;round<40&&cost.size()<150;round++){bool any=false;
        for(int gi=0;gi<(int)tour.games.size()&&cost.size()<150;gi++){auto&g=tour.games[gi];if(g.result>=0||g.a<0||g.b<0)continue;double c0=clockMs();int rr=tourResult(gi,gi%2?0:2);if(rr==TR_OK){cost.push_back(clockMs()-c0);any=true;}}
        if(!any)break;}
       auto P=[&](int p){return pct(cost,p);};
       log<<"SCALE N="<<N<<" mode "<<mode<<" | "<<T.bouts.size()<<" | "<<T.games.size()<<" | "<<tStart<<" | "<<tRes<<" | "<<tTab<<" | "<<snap<<(snap>=MAXFRAME-64?" (over one frame)":"")<<" | "<<P(50)<<"/"<<P(95)<<" n="<<cost.size()<<endl;}
      log<<"SCALE process memory after engine study MB "<<mem().first<<"/"<<mem().second<<endl;
      // the network at the current cap: as many synthetic players as the host admits, all paired at once
      peers.clear();tour=Tourney{};R=Resolved{};int NP=128; /* a full 128 bracket: 64 games at once, inside the 152 authenticated connections the host admits */for(int i=0;i<NP;i++)tourAdd(L"P"+to_wstring(i+1));tour.tm=0;require(tourStartOn(tour));R.rev=-1;refresh();assignTables(tour);tour.rev++;refresh();
      auto s0=mem();hostStart();require(hosting());int port2=host.port;S cP2=host.code(R_PLAYER),cS2=host.code(R_SPECTATOR);
      vector<Peer*> st2(NP,nullptr);vector<double> j2;for(int i=0;i<NP;i++){double t0=clockMs();Peer*p=connectPeer(port2);require(p);S wl=hello(p,cP2,"P"+to_string(i+1));require(field(wl,1)=="0");j2.push_back(clockMs()-t0);host.post("assign "+field(wl,2)+" "+to_string(i));st2[i]=p;}
      Peer*sp2=connectPeer(port2);require(sp2&&field(hello(sp2,cS2,"Screen"),1)=="1");sp2->say("GRID 1");
      map<int,pair<Peer*,Peer*>> g2;
      require(waitUntil([&]{for(int i=0;i<NP;i++){S m=waitMsg(st2[i],"MATCH",0);if(m.empty())continue;int mid=stoi(field(m,1)),side=stoi(field(m,3));(side?g2[mid].second:g2[mid].first)=st2[i];}
       int full=0;for(auto&g:g2)full+=g.second.first&&g.second.second;return full==NP/2;},60000)||(log<<"SCALE DIAG paired "<<g2.size()<<" playing "<<nowPlaying().size()<<" digital "<<count_if(tour.games.begin(),tour.games.end(),[](auto&g){return g.digital;})<<" host matches "<<host.matches.size()<<" conns "<<host.conns.size()<<" closed peers "<<count_if(peers.begin(),peers.end(),[](auto&p){return p->closed;})<<endl,false));
      auto s1=mem();long long live0=0;for(auto&p:peers)live0+=p->live;long long out0=host.framesOut;
      VS fool={"f2f3","e7e5","g2g4","d8h4"};vector<double> rt2;
      for(int k=0;k<4;k++){map<int,double> sent;for(auto&[mid,pr]:g2){Peer*mv=k%2?pr.second:pr.first;sent[mid]=clockMs();mv->say("MOVE "+to_string(mid)+" "+to_string(k)+" "+fool[k]);}
       for(auto&[mid,pr]:g2){Peer*mv=k%2?pr.second:pr.first;S s=waitMsg(mv,"STATE "+to_string(mid)+" "+to_string(k+1)+" ",30000);require(!s.empty());rt2.push_back(clockMs()-sent[mid]);}}
      pollAll(1500);long long live1=0;for(auto&p:peers)live1+=p->live;long long frames=host.framesOut-out0;
      line("SCALE Kralle Link join, cap-sized field",j2);
      log<<"SCALE "<<NP<<" players + 1 screen, "<<NP/2<<" simultaneous games, "<<4*NP/2<<" moves"<<endl;line("SCALE move to confirmed state",rt2);
      log<<"SCALE host frames out during moves "<<frames<<" (LIVE list updates received by all peers "<<(live1-live0)<<", "<<double(live1-live0)/(4*NP/2)<<" per move)"<<endl;
      log<<"SCALE process memory MB before host "<<s0.first<<"/"<<s0.second<<" with "<<NP/2<<" games "<<s1.first<<"/"<<s1.second<<" (whole test process including the "<<NP+1<<" synthetic peers)"<<endl;
      { // beyond the cap: 64 more synthetic clients try to join a full host; the extra ones are refused and the games already connected are untouched
       int admitted=0,refusedN=0;double o0=clockMs();for(int i=0;i<64;i++){Peer*p=connectPeer(port2);if(!p){refusedN++;continue;}S wl=hello(p,cS2,"X"+to_string(i));if(field(wl,1)=="1")admitted++;else refusedN++;}
       double oms=clockMs()-o0;pollAll(500);int dropped=0;for(int i=0;i<NP;i++)dropped+=st2[i]->closed;
       require(admitted+NP+1<=MAXCONN-8&&refusedN>0&&dropped==0&&hosting());
       log<<"SCALE overflow: "<<NP+1<<" connected, 64 more tried: "<<admitted<<" admitted up to the cap, "<<refusedN<<" refused, "<<dropped<<" existing players dropped, "<<oms<<" ms in all pass"<<endl;}
      hostStop();waitUntil([&]{for(auto&p:peers)if(!p->closed)return false;return true;},8000);peers.clear();
     }
     peers.clear();FreeCredentialsHandle(&cc);tour=keepT;R.rev=-1;orgTab=0;menu=0;
     log<<"host stop: port closed, every connection closed, temporary key deleted pass"<<endl;
    }
    { // sessions: variations, per-move clocks, evaluations, the live clock and an ended game survive saving and reopening
     auto settleAll=[&]{long long lim=now()+15000;while((pending||!importQueue().empty()||sessionLoad.armed||rescue.armed)&&now()<lim){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}require(!pending&&importQueue().empty()&&!sessionLoad.armed);};
     auto shape=[&]{S t;for(size_t i=1;i<tree.size();i++)t+=to_string(tree[i].parent)+":"+tree[i].m.id+" ";return t+"@"+to_string(cur);};
     auto play=[&](const S&u){int k=st.find(u);require(k>=0);playMove(k);settleAll();};
     auto putS=[](const W&n,const S&t){ofstream f(std::filesystem::path(n),ios::binary);f.write(t.data(),t.size());};
     // analysis tree: a main line, a variation from move one, a sub-variation, evaluations
     change(0,2);reset(0,2);settleAll();for(S u:{"e2e4","e7e5","g1f3","b8c6"})play(u);visit(1);settleAll();play("c7c5");play("g1f3");visit(5);settleAll();play("b1c3");visit(6);settleAll();
     tree[2].hasEv=true;tree[2].ev=31;tree[2].evDepth=14;S before=shape();require(tree.size()==8);
     require(saveTo(L"k09.ksession"));S text;{ifstream f("k09.ksession",ios::binary);text.assign(istreambuf_iterator<char>(f),{});}
     reset(0,2);settleAll();require(openFrom(L"k09.ksession"));settleAll();require(shape()==before&&mode==2&&tree[2].hasEv&&tree[2].ev==31&&tree[2].evDepth==14);
     // a timed two-player game: the clocks at every move and the live clock come back; the game continues
     int keepTM=timeMode;timeMode=3;change(0,1);reset(0,1);settleAll();require(activeTime);for(S u:{"d2d4","d7d5","c2c4"}){play(u);Sleep(30);}tick();
     long long ms0=leftMs[0],ms1=leftMs[1],c3=tree[3].clk[0];S tb=shape();require(saveTo(L"k09b.ksession"));
     change(0,2);reset(0,2);settleAll();require(openFrom(L"k09b.ksession"));settleAll();
     require(mode==1&&shape()==tb&&activeTime&&tree[3].clk[0]==c3&&llabs(leftMs[0]-ms0)<50&&llabs(leftMs[1]-ms1)<50&&!st.end&&st.stm==1);play("e7e6");require(tree.size()==5);
     // an ended game keeps its ending: a resignation is not in the position
     st.end=1;st.cause=106;tree[cur].snap=st;require(saveTo(L"k09c.ksession"));reset(0,1);settleAll();require(openFrom(L"k09c.ksession"));settleAll();require(st.end==1&&st.cause==106&&mode==1);
     timeMode=keepTM;
     // damaged sessions change nothing on screen
     change(0,2);reset(0,2);settleAll();play("e2e4");S keepShape=shape();
     VS bad={"kralle-session 2\n",text.substr(0,text.find("\nn\t")),text+"n\t3\te2e4\t0\t0\t0\t0\t0\t-1\n",text+"n\t99\te2e4\t0\t0\t0\t0\t0\t-1\n",text+"n\t0\te2e4\t0\t0\t0\t0\t0\t-1\n"};
     {S t=text;size_t p=t.find("\tg1f3\t");t.replace(p,6,"\tg1g5\t");bad.push_back(t);} // an illegal move inside the tree: refused during the replay
     {S t=text;size_t p=t.find("cur\t");t.replace(p,5,"cur\t9");bad.push_back(t);}
     {S t=text;t.replace(t.find("game\t0"),6,"game\t7");bad.push_back(t);}
     {S t=text;t+="n\t0\tx;del\t0\t0\t0\t0\t0\t-1\n";bad.push_back(t);}
     int refused=0;for(auto&b:bad){putS(L"bad09.ksession",b);bool took=openFrom(L"bad09.ksession");settleAll();if(took)refused+=shape()==keepShape;else refused++;require(shape()==keepShape&&game==CHESS);}
     require(refused==(int)bad.size());change(0,2);
     {auto keep=st.fen;require(!openSession(text+"cur\t0\n")&&st.fen==keep);S corrupt=text;auto ix=corrupt.find("\nend\t");require(ix!=S::npos);corrupt.replace(ix,8,"\nend\t1\t89");require(!openSession(corrupt));}
     // going back before the reply arrives drops the move's pending effects
     change(0,2);reset(0,2);settleAll();play("e2e4");{int k=st.find("e7e5");playMove(k);visit(1);require(step==0&&cur==1);settleAll();require(cur==1&&st.stm==1&&step==0&&tree.size()==3);}
     {int ar=arrows;arrows=1;reset(SHOGI,2);settleAll();linesAt=cur;linesFen=st.fen;lines.clear();suggested.clear();
      for(int j=0;j<7;j++){lines.push_back(st.legal[j].label);suggested.push_back(st.legal[j].id);}
      hover=311;anaTab=0;linePage=1;display(-1);require(rowPage==1&&rowMove[1]==suggested[4]);
      suggested.resize(3);lines.resize(3);display(-1);require(rowPage==0&&linePage==0&&rowMove[1]==suggested[1]&&frameMoves==suggested);
      auto copy=frameMoves;display(-1);require(frameMoves==copy);hover=-1;arrows=ar;change(0,2);settleAll();
      log<<"10: shogi page shrink under hover, first and second paints PASS"<<endl;}
     log<<"sessions: variations, evaluations, per-move and live clocks, ended games, "<<bad.size()<<" damaged sessions refused pass"<<endl;
    }
    // bindings: conflicts are refused, a new key works, defaults come back
    require(bindKey(K_FLIP,0,'M')==K_SOUND);require(bindKey(K_FLIP,1,'Q')<0);bool r0=rot;reset(0,2);r0=rot;key('Q');require(rot!=r0);defaultBindings();require(keyAction('Q')<0);
    require(bindPad(P_FLIP,5)==P_SELECT);log<<"binding conflicts pass"<<endl;
    // controller path: cursor, select, move; the same code real controllers use
    timeMode=0;reset(0,1);wait(0);padSq[0]=sq("e2",8);padInput(0,5);require(sel==sq("e2",8));padSq[0]=sq("e3",8);padInput(0,1);require(padSq[0]==sq("e4",8));padInput(0,5);wait(1);require(tree[cur].m.id=="e2e4");
    {vector<double> lag;for(int i=0;i<40;i++){int before=padLagN;long long t0=Pads::us();PostMessageW(win,PadMsg,0,(i%2?3:4)|(LPARAM(t0&0x3fffffff)<<8));
      MSG m;while(padLagN==before&&PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);UpdateWindow(win);lag.push_back((Pads::us()-t0)/1000.);}
     stats(log,"controller message to repaint",lag);}
    long long s0=pads.pollSpanUs;pads.pollMaxUs=0;pads.fast=true;long long p0=pads.polls;Sleep(60);s0=pads.pollSpanUs;p0=pads.polls;pads.pollMaxUs=0;Sleep(1000);long long np=pads.polls-p0,span=pads.pollSpanUs-s0;pads.fast=false;
    log<<"controller poll loop (no controller attached, forced cadence): "<<np<<" polls/s, mean gap "<<(np?span/np/1000.:0)<<" ms, worst "<<pads.pollMaxUs/1000.<<" ms; controllers seen "<<pads.count()<<endl;
    // effects stay bounded and never block input
    for(int i=0;i<30;i++)addFx(FX_SAW,500,400,0,0,320);int live=0;for(auto&x:fxs)live+=x.ms&&now()-x.at<x.ms;require(live<=8);clearFx();
    require(audioBus.ready&&audioBus.ms[10]>300&&audioBus.env[10][5]>0);log<<"bounded effects and sound envelopes pass"<<endl;
    // pictures of the new marks and screens
    reset(0,1);wait(0);sel=sq("e2",8);display(70);sel=-1;change(2,1);reset(2,1);wait(0);
    {int h=-1;for(int i=0;i<7;i++)if(st.hand.size())h=i;(void)h;}sel=sq("e7",9);display(73);sel=-1;change(0,1);
    menu=6;ctrlTab=0;display(74);ctrlTab=1;display(75);menu=3;display(76);menu=0;
    log<<"screens rendered"<<endl;
    { // frames from the middle of the chainsaw capture and the checkmate cut, for visual review
     timeMode=0;reset(0,1);wait(0);bool e=effects();float d=unit();
     addFx(FX_SAW,X(sq("e4",8))+d/2,Y(sq("e4",8))+d/2,0,0,320);fxs[(fxNext+7)%8].at=now()-140;display(77);clearFx();
     addFx(FX_MATE,X(sq("e8",8))+d/2,Y(sq("e8",8))+d/2,0,0,1100);fxs[(fxNext+7)%8].at=now()-420;surge(4);display(78);clearFx();surgeType=0;
     openErrorAt=-100000;for(int kind:{FX_VIAL,FX_WINGS,FX_RIFT,FX_CROWN,FX_DUEL}){animMs=180;addFx(kind,592,402,2,0,1000);
      fxs[(fxNext+7)%8].at=now()-370;display(180+kind);clearFx();}
     animMs=100;reduced=true;require(!effects());reduced=false;
     reset(SHOGI,2);wait(0);anaTab=1;act(T+317);wait(0);pick(81);pick(sq("d5",9));require(dropReason==3&&sel==81);
     for(int i=0;i<13;i++){lang=i;display(i==3?195:-1);}lang=0;pick(sq("b9",9));require(dropReason==4);
     pick(sq("b5",9));wait(1);require(st.board[sq("b5",9)]=='P');reset(0,1);wait(0);
     log<<"10: shogi guided drop nifu, dead rank, valid alternative, 13 languages PASS"<<endl;
     log<<"effects frames rendered (effects "<<e<<")"<<endl;
    }
    { // each defect corrected after two external reviews, reproduced and checked
     auto pump=[&](int ms){long long lim=now()+ms;while(now()<lim){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}};
     auto settle=[&]{long long lim=now()+9000;while((pending||!importQueue().empty()||rescue.armed)&&now()<lim){MSG m;while(PeekMessageW(&m,win,0,0,PM_REMOVE))DispatchMessageW(&m);drain();Sleep(5);}};
     auto put=[](const W&n,const S&t){ofstream f(std::filesystem::path(n),ios::binary);f.write(t.data(),t.size());};
     // locked pawn chains are a dead position: drawn at once, never a win on time
     timeMode=TM_5S;reset(0,1);root="4k3/8/p1p1p1p1/P1P1P1P1/1p1p1p1p/1P1P1P1P/8/4K3 w - - 0 1";request();wait(0);
     require(st.end==3&&st.dead[0]&&st.dead[1]);
     reset(0,1);root="4k3/8/8/8/3p4/3P4/8/4K3 w - - 0 1";request();wait(0);require(!st.end); // the d4 pawn can be won: alive
     reset(0,1);root="4k3/8/p1p1p1p1/P1P1P1P1/1p1p1p1p/1P1P1P1P/8/R3K3 w - - 0 1";request();wait(0);require(!st.end); // a rook: alive
     timeMode=0;log<<"dead position pass"<<endl;
     // controllers in slots 0 and 2 take the two seats; only the mover may choose a promotion
     pads.close();pump(50);bool was[4];for(int k=0;k<4;k++)was[k]=pads.on[k];pads.on[0]=true;pads.on[1]=false;pads.on[2]=true;pads.on[3]=false; // poller paused: the simulated slots stay put
     reset(0,1);wait(0);log<<"step seats "<<seatOf(0)<<seatOf(2)<<" pads "<<pads.count()<<endl;require(seatOf(0)==0&&seatOf(2)==1);
     reset(0,1);root="4k3/P7/8/8/8/8/8/4K3 w - - 0 1";request();wait(0);pick(sq("a7",8));pick(sq("a8",8));log<<"step promotion choices "<<choice.size()<<" sel "<<sel<<" menu "<<menu<<" editing "<<editing<<" edit "<<(edit!=nullptr)<<" panel "<<panelFocus<<" stm "<<st.stm<<endl;require(!choice.empty());
     keyFocus=100;for(int c:{4,2,padMap[P_SELECT],padMap[P_CANCEL]})padInput(2,c);pump(150);log<<"step after other seat "<<choice.size()<<" cur "<<cur<<endl;require(!choice.empty()&&cur==0); // the other seat is ignored
     keyFocus=100;padInput(0,padMap[P_SELECT]);wait(1);require(cur==1);
     // Two Players premoves from a seated controller run when that seat's turn comes; off means nothing queues
     premoves=true;reset(0,1);wait(0);keyFocus=100;padSq[2]=sq("e7",8);padInput(2,padMap[P_SELECT]);padSq[2]=sq("e5",8);padInput(2,padMap[P_SELECT]);require(cur==0&&!queueMoves.empty());
     playMove(st.find("e2e4"));wait(2);require(tree[cur].m.id=="e7e5");
     premoves=false;reset(0,1);wait(0);keyFocus=100;padSq[2]=sq("e7",8);padInput(2,padMap[P_SELECT]);padSq[2]=sq("e5",8);padInput(2,padMap[P_SELECT]);require(queueMoves.empty());playMove(st.find("e2e4"));wait(1);pump(200);require(cur==1);premoves=true;
     log<<"Two Players controller premove queued and played on its turn; disabled queues nothing pass"<<endl;
     premoves=true;reset(0,1);wait(0);keyFocus=100;padSq[2]=sq("e7",8);padInput(2,padMap[P_SELECT]);padSq[2]=sq("e5",8);padInput(2,padMap[P_SELECT]);require(queueMoves.size()==1);
     padInput(0,padMap[P_CANCEL]);require(queueMoves.size()==1); // White's controller cannot clear Black's premoves
     padInput(2,padMap[P_CANCEL]);require(queueMoves.empty()); // Black's own controller can
     log<<"controller Cancel clears only its own side's premoves pass"<<endl;
     // shogi drops by controller cycle through the hand
     change(2,1);reset(2,1);root="4k4/9/9/9/9/9/9/9/K8[PLN] w - - 0 1";request();wait(0);
     int first=-1,second=-1;padInput(0,padMap[P_HAND]);first=sel;padInput(0,padMap[P_HAND]);second=sel;require(first==handId('P')&&second==handId('L'));
     for(int k=0;k<4;k++)pads.on[k]=was[k];pads.stop=false;pads.start(win);change(0,1);log<<"controller seats, promotion ownership and drops pass"<<endl;
     // a shogi handicap survives the rematch
     change(2,1);handicap=3;setupMode=1;act(352);wait(0);S hand=root;require(!hand.empty());st.end=1;act(7);wait(0);require(root==hand);handicap=0;change(0,1);
     log<<"handicap rematch pass"<<endl;
     // turning premoves off clears the queue, and nothing is queued while they are off
     premoves=true;nextSide=0;timeMode=0;reset(0,0);wait(0);playMove(st.find("e2e4"));pick(sq("g1",8));pick(sq("f3",8)); // during Kralle's turn
     require(queueMoves.size()+held.size()>=1);act(371);require(!premoves&&queueMoves.empty()&&held.empty());wait(2);pump(400);require(cur==2);
     playMove(st.find("d2d4"));pick(sq("b1",8));pick(sq("c3",8));require(held.empty()&&queueMoves.empty());wait(4);pump(400);require(cur==4); // off: nothing kept
     act(371);require(premoves);nextSide=2;log<<"premoves off pass"<<endl;
     // resetting a binding cannot create a duplicate
     defaultBindings();int f0=keys[K_FLIP][0];require(bindKey(K_FLIP,0,'Q')<0&&bindKey(K_SOUND,0,f0)<0);menu=6;act(500+K_FLIP);
     int owners=0;for(int a=0;a<K_COUNT;a++)for(int s:{0,1})owners+=keys[a][s]==f0;require(owners==1&&conflictWith==K_SOUND&&keys[K_FLIP][0]=='Q');
     defaultBindings();conflictWith=-1;menu=0;log<<"binding reset pass"<<endl;
     // refused files never cost the current game; size is checked before reading
     auto three=[&]{change(0,2);reset(0,2);wait(0);int ply=0;for(S u:VS{"e2e4","e7e5","g1f3"}){int k=st.find(u);require(k>=0);playMove(k);wait(++ply);}};
     S junk;for(int i=0;i<4096;i++)junk+=char(i*37+11);
     vector<pair<W,S>> bad={{L"e.pgn",""},{L"b.pgn",junk},{L"f.pgn","[FEN \"zzz\"]\n1. e4 *"},{L"k.pgn","[FEN \"8/8/8/8/8/8/8/8 w - - 0 1\"]\n*"},
      {L"i.pgn","1. e4 e5 2. Ke3 *"},{L"p.pgn",S(5000,'(')},{L"u.pgn","[Event \"\xff\xfe\xc3\x28\"]\n1. e4 Kz9 *"},{L"d.pdn","[FEN \"Q:W99,K:B-4\"]\n1. 11-15 *"},
      {L"c.csa","V2.2\nP1 * * * * * * * * *\nP2 * * * * * * * * *\nP3 * * * * * * * * *\nP4 * * * * * * * * *\nP5 * * * * * * * * *\nP6 * * * * * * * * *\nP7 * * * * * * * * *\nP8 * * * * * * * * *\nP9 * * * * * * * * *\n+\n"},
      {L"x.csa","V2.2\nP1-XX * * * * * * * *\n+\n"},{L"i.kifu","手数----指手---------消費時間--\n   1 ５五歩(57)\n   2 １一玉(51)\n"},{L"g.kif",junk},{L"t.kifu","手数----指手--\n   1 ７六"}};
     for(auto&[name,body]:bad){three();auto before=pathTo(cur);put(name,body);openFrom(name);settle();
      if(!(game==0&&mode==2&&pathTo(cur)==before&&!failed)){log<<"file kept the game? "<<utf8(name)<<" game "<<game<<" moves "<<pathTo(cur).size()<<endl;require(false);}}
     three();{ofstream f("big.pgn",ios::binary);S chunk(1<<20,' ');for(int i=0;i<40;i++)f.write(chunk.data(),chunk.size());}
     long long t0=now();require(!openFrom(L"big.pgn"));require(now()-t0<200&&pathTo(cur).size()==3);std::filesystem::remove("big.pgn");
     three();require(saveTo(L"atomic.pgn")&&!std::filesystem::exists("atomic.pgn.kralle-tmp")&&openFrom(L"atomic.pgn"));settle();require(pathTo(cur).size()==3);
     log<<"refused files keep the game ("<<bad.size()<<" malformed cases, 40 MB file refused before reading) pass"<<endl;
     // tournament file checks, repeated results are now covered by the tournament block above
     // a player arrow belongs to the position on screen, also in history; double-click on an empty square clears
     change(0,1);timeMode=0;reset(0,1);wait(0);{int ply=0;for(S u:VS{"e2e4","e7e5","g1f3"}){playMove(st.find(u));wait(++ply);}}
     act(31);require(view>=0);marks.clear();click(sq("e2",8),WM_RBUTTONDOWN);click(sq("e4",8),WM_RBUTTONUP);
     require(marks.size()==1&&marks[0].fen==tree[view].snap.fen&&marks[0].fen!=st.fen);
     click(sq("e2",8),WM_RBUTTONDOWN);click(sq("e4",8),WM_RBUTTONUP);require(marks.empty()); // the same arrow again removes it
     click(sq("e2",8),WM_RBUTTONDOWN);click(sq("e4",8),WM_RBUTTONUP);click(sq("d5",8),WM_LBUTTONDBLCLK);click(sq("d5",8),WM_LBUTTONUP);require(marks.empty()&&sel<0);
     act(600);require(arrowPct[0]==50);arrowPct[0]=40;
     log<<"arrows on the shown position, toggle, double-click clear and opacity pass"<<endl;
     // owner report: Two Players on one mouse. White d2-d4, then during Black's turn White queues e2-e3 with the mouse.
     {auto tap=[&](int i){click(i,WM_LBUTTONDOWN);click(i,WM_LBUTTONUP);};auto dragTo=[&](int a,int b){click(a,WM_LBUTTONDOWN);click(b,WM_MOUSEMOVE);click(b,WM_LBUTTONUP);};
      auto C8=[&](const char*s){return sq(s,8);};
      premoves=true;change(0,1);timeMode=0;rot=false;reset(0,1);wait(0);marks.clear();
      tap(C8("d2"));tap(C8("d4"));wait(1);require(st.stm==1);
      tap(C8("e2"));require(sel==C8("e2")&&offSide==0&&premoveSide()==0);tap(C8("e3"));require(cur==1&&queueMoves.size()==1&&queueSide==0&&sel<0&&offSide<0);
      display(-1);tap(C8("d7"));tap(C8("d5"));wait(3);require(tree[cur].m.id=="e2e3"&&tree[tree[cur].parent].m.id=="d7d5"&&queueMoves.empty());
      log<<"owner case: Two Players mouse premove e2-e3 queued in Black's turn and played on White's pass"<<endl;
      // a capture premove by dragging, then Black's own move makes it legal
      tap(C8("e7"));tap(C8("e5"));wait(4);
      tap(C8("g8"));require(sel==C8("g8")&&offSide==1);tap(C8("f6"));require(queueMoves.size()==1&&queueSide==1);
      key(VK_ESCAPE);require(queueMoves.empty()&&cur==4); // Escape with nothing selected cancels the premoves
      dragTo(C8("e5"),C8("d4"));require(cur==4&&queueMoves.size()==1&&queueSide==1&&queueMoves[0]==make_pair(C8("e5"),C8("d4")));
      tap(C8("b1"));tap(C8("c3"));wait(6);require(tree[cur].m.id=="e5d4"&&st.stm==0);
      log<<"drag premove capture e5xd4 played on Black's turn; Escape cancels queued premoves pass"<<endl;
      // a premove that is illegal when its turn comes is dropped and nothing is played
      tap(C8("h2"));tap(C8("h5"));require(cur==6&&queueMoves.empty()); // White to move: h2-h5 is simply refused
      tap(C8("d8"));tap(C8("d1"));require(queueMoves.size()==1);tap(C8("e3"));tap(C8("d4"));wait(7);pump(150);require(cur==7&&queueMoves.empty()&&st.stm==1);
      log<<"an illegal premove (Qd8-d1 through pieces) is discarded on its turn pass"<<endl;
      // keyboard: the focus cursor queues a premove for the waiting side
      focusSq=C8("b8");key(VK_RETURN);tap(C8("f8"));tap(C8("b4"));wait(8);require(st.stm==0);
      focusSq=C8("b8");key(VK_RETURN);require(sel==C8("b8")&&offSide==1);focusSq=C8("c6");key(VK_RETURN);require(queueMoves.size()==1&&queueSide==1);
      tap(C8("g1"));tap(C8("f3"));wait(10);require(tree[cur].m.id=="b8c6");focusSq=-1;
      log<<"keyboard premove b8-c6 queued with the focus cursor pass"<<endl;
      // promotion: a queued pawn move to the last rank becomes a queen
      reset(0,1);root="4k3/P7/8/8/8/8/8/4K3 b - - 0 1";request();wait(0);
      tap(C8("a7"));tap(C8("a8"));require(queueMoves.size()==1&&queueSide==0);tap(C8("e8"));tap(C8("d7"));wait(2);require(tree[cur].m.id=="a7a8q");
      // disabled premoves: the waiting side's pieces cannot be picked up
      premoves=false;reset(0,1);wait(0);tap(C8("e2"));tap(C8("e4"));wait(1);tap(C8("d2"));require(sel<0&&offSide<0);tap(C8("d4"));require(queueMoves.empty()&&cur==1);premoves=true;
      log<<"premove promotion a7-a8=Q; premoves off refuses the waiting side's piece pass"<<endl;
      // checkers: a quiet premove is dropped when a capture becomes compulsory; the queued capture is played
      for(int pass=0;pass<2;pass++){change(1,1);reset(1,1);wait(0);
       auto C=[&](int n){return cell(n-1);};int k=-1;for(int j=0;j<(int)st.legal.size();j++)if(st.legal[j].id=="11-15")k=j;require(k>=0&&st.legal[k].a==C(11)&&st.legal[k].b==C(15));
       tap(C(11));tap(C(15));wait(1);
       if(!pass){tap(C(9));tap(C(14));}else{tap(C(15));tap(C(22));}require(queueMoves.size()==1&&queueSide==1-st.stm);
       tap(C(22));tap(C(18));wait(pass?3:2);pump(150);
       if(!pass)require(cur==2&&queueMoves.empty()&&st.stm==0&&any_of(st.legal.begin(),st.legal.end(),[](auto&m){return m.id.find('x')!=S::npos;}));
       else require(tree[cur].m.id.find('x')!=S::npos&&tree[cur].m.b==C(22));}
      log<<"checkers premoves: quiet move dropped under a compulsory capture, queued 15x22 played pass"<<endl;
      // shogi: the waiting side queues a drop from its own hand, through the hand button on screen
      change(2,1);reset(2,1);root="4k4/9/9/9/9/9/9/9/4K4[Pp] w - - 0 1";request();wait(0);require(st.stm==0);
      display(-1);require(any_of(hits.begin(),hits.end(),[](auto&h){return h.id==210+handId('p');})); // the waiting side's hand is offered
      act(210+handId('p'));require(sel==handId('p')&&premoveSide()==1);click(sq("e5",9),WM_LBUTTONDOWN);click(sq("e5",9),WM_LBUTTONUP);require(queueMoves.size()==1&&queueSide==1);
      click(sq("e1",9),WM_LBUTTONDOWN);click(sq("d1",9),WM_MOUSEMOVE);click(sq("d1",9),WM_LBUTTONUP);wait(2);require(tree[cur].m.id.find('@')!=S::npos&&tree[cur].m.b==sq("e5",9));
      log<<"shogi drop premove from the waiting side's hand pass"<<endl;
      // shogi promotion: two cards (piece before and after, Japanese name, movement); a forced promotion says why
      {auto S9=[&](const char*s){return sq(s,9);};int keepLang=lang;
       for(int L:{0,3,6}){lang=L;change(2,1);reset(2,1);root="4k4/9/9/3S5/9/9/9/9/4K4[] w - - 0 1";request();wait(0);
        tap(S9("d6"));tap(S9("d7"));require(choice.size()==2&&cur==0);openErrorAt=-100000;display(171+L);}
       lang=keepLang;int up=st.legal[choice[0]].id.back()=='+'?0:1;key('1'+up);wait(1);require(st.promoted[S9("d7")]&&tree[cur].m.id.back()=='+');
       reset(2,1);root="4k4/P8/9/9/9/9/9/9/4K4[] w - - 0 1";request();wait(0);tap(S9("a8"));tap(S9("a9"));wait(1);require(st.promoted[S9("a9")]&&now()-forcedAt<1000);display(180);
       log<<"shogi promotion cards (optional silver chosen with key 2/1; forced pawn promotion explained) in en/ja/ru pass"<<endl;}
      // spectator screen: no controls on a still screen, an exit control while the mouse moves, Esc / Back / F11 / click all leave, empty states say why
      {auto keep=tour;tour=Tourney{};menu=8;specEnteredAt=specMouseAt=0;display(184);require(hits.empty());
       specMouseAt=now();display(-1);require(hits.size()==1&&hits[0].id==299);
       click(0,WM_MOUSEMOVE);SendMessageW(win,WM_LBUTTONDOWN,0,MAKELPARAM(int(ox+scale*1100),int(oy+scale*785)));require(menu==7);
       menu=8;key(VK_ESCAPE);require(menu==7);menu=8;padInput(0,padMap[P_PANEL]);require(menu==7);
       bool fs=fullscreen;menu=8;if(!fullscreen)key(VK_F11);require(fullscreen&&menu==8);key(VK_F11);require(!fullscreen&&menu==7);if(fs)toggleFull();
       tour=keep;menu=0;paint();}
    // start validation and byes: the reason is the real one, odd fields start, byes are never games
    {Tourney keep=tour;Resolved keepR=R;
     auto fresh=[&](int n,int mode){tour=Tourney{};R=Resolved{};tour.mode=mode;tour.tm=0;for(int i=0;i<n;i++)tourAdd(L"S"+to_wstring(i+1));
      if(mode==3){int t=max(2,n/3);for(int k=0;k<t;k++)teamAdd(L"Team "+W(1,wchar_t(L'A'+k)));for(int i=0;i<n;i++)tour.players[i].team=i%t;}};
     // the owner's case: two registered players, one not checked in
     fresh(2,2);tour.players[1].here=false;{auto s=startInfo(tour);require(s.problem==1&&s.reg==2&&s.here==1&&s.eligible==1);W w=startWhy(s);require(w.find(L"1 eligible of 2 registered")!=W::npos);}
     tour.players[1].here=true;tour.pools=2;{auto s=startInfo(tour);require(s.problem==3&&s.fix==1);Tourney t=tour;require(!tourStartOn(t)&&startProblem==3);menu=7;orgTab=0;display(198);act(TT+59);require(tour.pools==1&&!startInfo(tour).problem);}
     fresh(2,3);tour.players[1].team=tour.players[0].team;require(startInfo(tour).problem==4);
     int played=0;
     for(int n:{2,3,5,7,9,15,31,64})for(int mode=0;mode<4;mode++)for(int gm=0;gm<3;gm++){fresh(n,mode);tour.game=gm;if(mode==2&&n>9)tour.pools=2; // every size, format and game: odd fields start
      auto s=startInfo(tour);if(s.problem){log<<"FAIL start n="<<n<<" mode "<<mode<<" problem "<<s.problem<<endl;require(false);}
      Tourney t=tour;require(tourStartOn(t));{Resolved rr;resolve(t,rr);}assignTables(t);tour=t;R.rev=-1;refresh();
      for(auto&g:tour.games)require(g.result<0&&(g.a<0||g.a!=g.b)); // nothing is played before it is played; nobody plays themself
      int results=0;for(int guard=0;guard<4000;guard++){int gi=-1;for(int i=0;i<(int)tour.games.size();i++){auto&g=tour.games[i];if(ready(tour,g)){gi=i;break;}}
       if(gi<0)break;int r=tourResult(gi,(gi+results)%2?0:2);require(r==TR_OK);results++;}
      for(auto&g:tour.games)require(!ready(tour,g)); // everything that could be played was
      int E=mode==3?(int)entrants(tour).size():n;
      if(mode==0)require(results==E-1); // single elimination: every game removes one player, byes remove nobody
      if(mode==1)require(results==2*E-2||results==2*E-1);
      if(mode==2&&tour.pools==1)require(results==E*(E-1)/2); // a round robin: odd fields rest, they do not play a ghost
      played+=results;}
     menu=0;tour=keep;R=keepR;R.rev=-1;
     log<<"tournament start: real reasons (registered/checked in/withdrawn, teams, groups) with a one-click group fix; 2-64 entrants in all four formats start and finish, "<<played<<" results, byes never played pass"<<endl;}
      // shared move events: the attacker chooses the capture, history navigation replays nothing, every effect ends
      {auto style=[&](int gm,char a,bool p=false,int jumps=1,int var=0){MoveFxEvent e;e.game=gm;e.attacker=a;e.wasPromoted=p;e.jumps=jumps;e.variant=var;C c;return attackStyle(e,c);};
       require(style(0,'P')==FX_VIAL&&style(0,'N')==FX_WINGS&&style(0,'B')==FX_FRACTURE&&style(0,'R')==FX_RAM&&style(0,'Q')==FX_SHADOW&&style(0,'Q',false,1,1)==FX_SHADOW&&style(0,'K')==FX_ROYAL);
       require(style(2,'P')==FX_SHIV&&style(2,'L')==FX_SPEAR&&style(2,'N')==FX_WINGS&&style(2,'S')==FX_SLASH&&style(2,'G')==FX_SEAL&&style(2,'P',true)==FX_SEAL&&style(2,'B')==FX_FRACTURE&&style(2,'B',true)==FX_SPIRIT&&style(2,'R')==FX_RAM&&style(2,'R',true)==FX_FLAME&&style(2,'K')==FX_ROYAL);
       require(style(1,'P',false,1)==FX_SHIV&&style(1,'K',false,1)==FX_ROYAL&&style(1,'P',false,2)==FX_CHAIN);
       int keepAnim=animMs;animMs=100;change(0,1);reset(0,1);wait(0);
       playMove(st.find("e2e4"));wait(1);playMove(st.find("d7d5"));wait(2);clearFx();
       playMove(st.find("e4d5"));wait(3);int live=0;for(auto&f:fxs)live+=f.ms&&now()-f.at<f.ms;require(live>=1&&any_of(begin(fxs),end(fxs),[](auto&f){return f.kind==FX_VIAL&&f.ms;}));
       clearFx();act(31);act(33);act(31);act(33);int replay=0;for(auto&f:fxs)replay+=f.ms!=0;require(replay==0&&view<0&&cur==3);
       for(int i=0;i<40;i++){MoveFxEvent e;e.game=0;e.kind=1;e.to=sq("d5",8);e.from=sq("e4",8);e.attacker="PNBRQK"[i%6];e.captured='p';e.intensity=2;e.variant=i;playEvent(e);}
       {int busy=0;for(auto&f:fxs)busy+=f.ms&&now()-f.at<f.ms;require(busy<=8);}
       Sleep(1500);require(!fxActive());
       // contact sheets for art review: two sets of effects caught mid-flight
       const int setA[]={FX_SHIV,FX_FRACTURE,FX_RAM,FX_SHADOW,FX_ROYAL,FX_SPEAR,FX_SLASH,FX_FLAME},setB[]={FX_SPIRIT,FX_CHAIN,FX_RIPPLE,FX_FLIP,FX_WINGS,FX_VIAL,FX_SEAL,FX_IMPACT};
       const char* where[]={"b6","d6","f6","h6","b3","d3","f3","h3"};
       for(int sheet=0;sheet<2;sheet++){reset(0,1);wait(0);clearFx();float d=unit();
        for(int i=0;i<8;i++){int s=sq(where[i],8);Fx f{sheet?setB[i]:setA[i],X(s)+d/2,Y(s)+d/2,0,0,now()-(i%2?260:420),800};f.ax=0;f.ay=144;f.tone=i%2?0x9a6bff:gold;f.variant=i;
         if(f.kind==FX_CHAIN){f.ax=-144;f.ay=144;f.np=2;f.px[0]=0;f.py[0]=0;f.px[1]=144;f.py[1]=-144;}fxs[i]=f;}
        display(196+sheet);}
       // sound: one family per effect, the chainsaw only with the saws on screen, every sound below -3 dBFS
       {float worst=-100;int loud=-1;for(int k=0;k<SND_COUNT;k++){if(audioBus.peakDb[k]>worst){worst=audioBus.peakDb[k];loud=k;}require(audioBus.ms[k]>0);}
        require(worst<=-3.f);log<<"audio: "<<SND_COUNT<<" sounds, loudest "<<worst<<" dBFS (sound "<<loud<<"); one sound at a time, so effects never add up"<<endl;
        auto snd=[&](int gm,char a,bool p=false,int jumps=1){MoveFxEvent e;e.game=gm;e.attacker=a;e.wasPromoted=p;e.jumps=jumps;C c;int st_=attackStyle(e,c);return eventSound(e,st_,c);};
        require(snd(0,'P')==SND_GLASS&&snd(0,'N')==SND_WINGS&&snd(0,'B')==SND_SWEEP&&snd(0,'R')==SND_THUD&&snd(0,'Q')==SND_CLASH&&snd(0,'K')==SND_ROYAL);
        require(snd(2,'P')==SND_INK&&snd(2,'L')==SND_SPEAR&&snd(2,'S')==SND_METAL&&snd(2,'G')==SND_GOLD&&snd(2,'P',true)==SND_GOLD&&snd(2,'R',true)==SND_FLAME&&snd(2,'B',true)==SND_SPIRIT&&snd(2,'B')==SND_SWEEP);
        require(snd(1,'P')==SND_CLACK&&snd(1,'P',false,3)==SND_CHAIN&&snd(1,'K')==SND_ROYAL);
        bool keepMute=mute;int keepVol=volume,keepAnim2=animMs;bool keepRed=reduced;mute=false;if(!volume)volume=50;
        reset(0,1);wait(0);
        for(int a:{0,100}){animMs=a;st.end=1;MoveFxEvent e;e.game=0;e.kind=4;e.intensity=effectIntensity();soundKind=-1;playEvent(e);require(soundKind==(a?10:SND_VICTORY));}
        animMs=100;reduced=true;st.end=1;{MoveFxEvent e;e.game=0;e.kind=4;soundKind=-1;playEvent(e);require(soundKind==SND_VICTORY);}reduced=keepRed;
        st.end=0;{MoveFxEvent e;e.game=0;e.kind=1;e.to=sq("d5",8);e.from=sq("e4",8);e.attacker='R';e.captured='q';e.intensity=1;soundKind=-1;playEvent(e);require(soundKind==SND_THUD);} // a rook takes a queen: no chainsaw
        clearFx();mute=keepMute;volume=keepVol;animMs=keepAnim2;audioBus.play(0,0);reset(0,1);wait(0);
        log<<"sound follows the effect: piece families for chess, shogi, checkers; chainsaw only when the saws are drawn; heavy captures make no extra noise pass"<<endl;}
       clearFx();animMs=keepAnim;}
      log<<"move events: attacker identities for chess, shogi (promoted kin) and checkers, no replay on navigation, pool of 8, all effects ended pass"<<endl;
      log<<"spectator screen: still screen has no controls, exit control on mouse movement, Esc, Back, F11 and click leave, empty-state text pass"<<endl;
      // clock panel: normal, warning and critical tones (rendered for review)
      {change(0,1);timeMode=TM_3_2;reset(0,1);wait(0);playMove(st.find("e2e4"));wait(1);require(activeTime&&st.stm==1);
       int want[]={3,2,1,0};long long left[]={8000,25000,50000,170000};for(int i=0;i<4;i++){leftMs[1]=left[i];stamp=now();require(clockState(1)==want[i]);display(185+i);}
       timeMode=0;reset(0,1);wait(0);log<<"clock panel: critical, low, warning and normal states pass"<<endl;}
      {RECT r;GetWindowRect(win,&r);SetWindowPos(win,nullptr,0,0,1700,760,SWP_NOMOVE|SWP_NOZORDER);pump(80);windowFrame(L"wide.png");SetWindowPos(win,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);pump(80);}
      // the queued premove is drawn electric blue; the board keeps its own layers
      change(0,1);reset(0,1);wait(0);tap(C8("e2"));tap(C8("e4"));wait(1);tap(C8("g1"));tap(C8("f3"));require(queueMoves.size()==1);openErrorAt=-100000;display(170);
      // arrows: right-click on an empty square clears, the premove stays; Escape cancels a gesture; C clears; arrows return with their position
      click(C8("b8"),WM_RBUTTONDOWN);click(C8("c6"),WM_RBUTTONUP);click(C8("e7"),WM_RBUTTONDOWN);click(C8("e5"),WM_RBUTTONUP);require(marks.size()==2);
      click(C8("d5"),WM_RBUTTONDOWN);click(C8("d5"),WM_RBUTTONUP);require(marks.empty()&&queueMoves.size()==1&&cur==1); // nothing moved, the premove is still there
      click(C8("e8"),WM_RBUTTONDOWN);click(C8("e8"),WM_RBUTTONUP);require(marks.size()==1&&marks[0].a==marks[0].b); // an occupied square still gets a ring
      click(C8("a7"),WM_RBUTTONDOWN);key(VK_ESCAPE);click(C8("a5"),WM_RBUTTONUP);require(marks.size()==1&&queueMoves.size()==1); // Escape dropped the gesture only
      key('C');require(marks.empty()&&queueMoves.size()==1);
      tap(C8("e7"));tap(C8("e5"));wait(3);require(tree[cur].m.id=="g1f3");
      click(C8("f3"),WM_RBUTTONDOWN);click(C8("g5"),WM_RBUTTONUP);S here=st.fen;require(marks.size()==1);
      tap(C8("b8"));tap(C8("c6"));wait(4);require(none_of(marks.begin(),marks.end(),[&](auto&m){return m.fen==st.fen;})); // a new position shows none of them
      act(31);require(view>=0&&tree[view].snap.fen==here);act(16);display(-1);act(16);act(33);require(view<0&&marks.size()==1); // back, flip, forward: the arrow kept its position
      // a real double-click (down, up, double-click, up) in history clears that position's arrows and stays in history
      act(31);require(view>=0);int v=view;click(C8("d4"),WM_LBUTTONDOWN);click(C8("d4"),WM_LBUTTONUP);click(C8("d4"),WM_LBUTTONDBLCLK);click(C8("d4"),WM_LBUTTONUP);
      require(marks.empty()&&view==v&&cur==4&&sel<0);act(33);
      // right-dragging over a selected piece does not move it
      tap(C8("f3"));require(sel==C8("f3"));click(C8("f3"),WM_RBUTTONDOWN);click(C8("e5"),WM_RBUTTONUP);require(cur==4&&marks.size()==1);key(VK_ESCAPE);require(sel<0&&marks.size()==1);
      {RECT r;GetWindowRect(win,&r);SetWindowPos(win,nullptr,0,0,980,700,SWP_NOMOVE|SWP_NOZORDER);pump(60);display(-1);require(marks.size()==1);SetWindowPos(win,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);pump(60);}marks.clear();
      log<<"arrows: right-click empty clears, ring on a piece, Escape cancels the gesture, C clears, history double-click, flip and resize keep arrows, gestures never move or cancel premoves pass"<<endl;}
     display(79);openErrorAt=-100000;
     {int keepLang=lang;int id=80;for(int L:{7,5,8}){lang=L;change(0,1);reset(0,1);wait(0);display(id++);st.end=1;resultShut=false;display(id++);st.end=0;change(0,2);anaTab=2;display(id++);anaTab=0;}lang=keepLang;change(0,1);reset(0,1);wait(0);menu=1;display(89);lang=7;display(90);lang=keepLang;menu=0;}
    }
   }
  }
  }
  {int keep=lang;reset(0,1);wait(0);
   auto real=[&](const wchar_t* name){paint();UpdateWindow(win);RECT c;GetClientRect(win,&c);require(surface.width==c.right&&surface.height==c.bottom);
    log<<"10: window "<<utf8(name)<<" "<<c.right<<"x"<<c.bottom<<" dpi "<<((UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"))(win)<<endl;};
   real(L"restored");ShowWindow(win,SW_MAXIMIZE);real(L"max");ShowWindow(win,SW_RESTORE);real(L"restore");
   toggleFull();require(fullscreen);real(L"fullscreen");toggleFull();require(!fullscreen);
   SetWindowPos(win,nullptr,0,0,GetSystemMetrics(SM_CXSCREEN)/2,GetSystemMetrics(SM_CYSCREEN)-72,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);real(L"half");
   menu=1;windowFrame(L"half.png");
   for(int i=0;i<13;i++){lang=i;for(int m:{1,3,6,7}){menu=m;orgTab=4;display(-1);
    for(auto&b:hits)require(b.x>=0&&b.y>=0&&b.x+b.w<=1261&&b.y+b.h<=811);
   }}
   menu=0;lang=keep;
   HDC dc=GetDC(win);for(int width:{1280,1920,2560,3440,3840}){
    int h=width==3440?1440:width*9/16;HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,width,h);
    auto prev=SelectObject(mem,bmp);paint();double start=clockMs();render(mem,width,h);require(surface.width==width&&surface.height==h);
    log<<"10: Win32 DIB "<<width<<"x"<<h<<" resize + first paint "<<clockMs()-start<<" ms"<<endl;
    SelectObject(mem,prev);DeleteObject(bmp);DeleteDC(mem);
   }ReleaseDC(win,dc);real(L"return");}
  vector<double> ms;for(int size:{920,1260,1600}){
   SetWindowPos(win,nullptr,0,0,size,int(size*.653),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
   reset(0,1);wait(0);windowFrame(size==920?L"small.png":size==1260?L"mid.png":L"large.png");
   ms.clear();for(int k=0;k<40;k++){sel=-1;auto t=clockMs();click(52,WM_LBUTTONDOWN);ms.push_back(clockMs()-t);if(sel!=52)log<<"DIAG hit "<<hit(int(ox+scale*(X(52)+20)),int(oy+scale*(Y(52)+20)))<<" menu "<<menu<<" edit "<<(edit!=nullptr)<<" choice "<<choice.size()<<" view "<<view<<" end "<<st.end<<" pend "<<pending<<" pms "<<premoveSide()<<" netMid "<<netMid<<" own "<<owner(st.board[52])<<" stm "<<st.stm<<endl;require(sel==52);click(52,WM_LBUTTONUP);}
   log<<"width "<<size<<" ";stats(log,"selection through window repaint",ms);
  }
  log<<"PASS"<<endl;return 0;
 }catch(exception&e){log<<"FAIL "<<e.what()<<" game "<<game<<" mode "<<mode<<" cur "<<cur<<" pending "<<pending<<" error "<<failed<<" lines "<<lines.size();{RECT c{};GetClientRect(win,&c);log<<" window "<<c.right<<"x"<<c.bottom<<(IsIconic(win)?" minimized":"")<<(GetForegroundWindow()==win?" foreground":" background")<<" scale "<<scale;}log<<endl;return 3;}catch(...){log<<"FAIL "<<cur<<" pending "<<pending<<" error "<<failed<<endl;return 3;}
}
