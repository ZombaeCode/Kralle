#include <exception>
#include "core.h"
#include <shellapi.h>
#include <commctrl.h>
#ifdef PROBE_BUILD
#include "test.h"
#endif
#include "art.h"
#include "text.h"
#include "text2.h"
#include "text3.h"
#include "text4.h"
#include "game.h"
#include "view.h"
#include "net.h"
float scale=1,ox=0,oy=0;
int slide=-1;bool selectedDown=false;
void setSlide(int id,int x){
 float f=clamp((x-487)/380.f,0.f,1.f);
 if(id==350){customSec=int(round(f*180))*60+customSec%60;timeMode=TM_CUSTOM;}
 if(id==356){customInc=int(round(f*60));timeMode=TM_CUSTOM;}
 if(id==357){customByo=int(round(f*60));timeMode=TM_CUSTOM;}
 if(id==396)padDead=8+int(round(f*52));if(id==397)padDelay=80+int(round(f*520));if(id==398)padRate=25+int(round(f*225));
 if(id==351){customSec=customSec/60*60+int(round(f*59));timeMode=TM_CUSTOM;}
 if(id==354){volume=int(round(f*100));mute=false;}
 if(id==355)dialogPx=18+int(round(f*14));
 if(id>=600&&id<=603)arrowPct[id-600]=10+int(round(clamp((x-opX[id-600])/opacityW,0.f,1.f)*18))*5; // 10..100 %
 paint();
}
int down=-1;bool moving=false;
HWND edit=nullptr;bool editor=false;int inputKind=0; // 0 moves, 1 position, 2 a player name
deque<S> importQ;deque<S>& importQueue(){return importQ;}
void exportLine(){
 W t;int j=0;for(int i:pathTo(cur)){if(game!=SHOGI&&j%2==0)t+=to_wstring(j/2+1)+L". ";t+=wide(tree[i].m.label)+L" ";j++;}
 if(game==SHOGI){S u="position "+(root.empty()?S("startpos"):"sfen "+sfenOf(root))+" moves";for(int i:pathTo(cur))u+=" "+usiOf(tree[i].m.id);t=wide(u);} // USI, readable by other shogi programs
 if(game!=SHOGI)t+=L"*";
 if(!OpenClipboard(win))return;
 auto h=GlobalAlloc(GMEM_MOVEABLE,(t.size()+1)*2);
 if(h){auto ptr=GlobalLock(h);if(ptr){memcpy(ptr,t.c_str(),(t.size()+1)*2);GlobalUnlock(h);EmptyClipboard();if(!SetClipboardData(CF_UNICODETEXT,h))GlobalFree(h);}else GlobalFree(h);}
 CloseClipboard();
}
bool rootOK(S s){
 if(s.empty()||s.size()>250||s.find_first_not_of(" -0123456789KQRBNPSGLkqrbnpsglwabcdefghi:/[],+W")!=S::npos)return false;
 if(game==TAL){
  if(s.find_first_not_of("BWK0123456789,:-")!=S::npos||count(s.begin(),s.end(),':')!=2)return false;
  Position p{};if(!p.set_fen(s.c_str()))return false;
  return popcount(p.pieces[0])<=12&&popcount(p.pieces[1])<=12&&!(p.men(0)&PROMO_ROW[0])&&!(p.men(1)&PROMO_ROW[1]);
 }
 auto v=split(s);if(v.size()!=6||v[1]!="w"&&v[1]!="b"||v[4].size()>3||v[5].size()>4)return false;
 if(count(v[0].begin(),v[0].end(),'K')!=1||count(v[0].begin(),v[0].end(),'k')!=1)return false;
 if(game==SHOGI&&(v[0].find('[')==S::npos||v[0].back()!=']'||v[2]!="-"||v[3]!="-"))return false;
 if(game==CHESS&&v[0].find_first_not_of("kqrbnpKQRBNP12345678/")!=S::npos)return false;
 return true;
}
void openInput(bool pos){
 editor=pos;inputKind=pos?1:0;
 edit=CreateWindowExW(0,L"EDIT",pos?wide(st.fen).c_str():L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,0,0,400,120,win,nullptr,nullptr,nullptr);
 static HFONT face=nullptr;static int faceSize=0;int px=max(14,int(19*scale));if(faceSize!=px){if(face)DeleteObject(face);face=CreateFontW(-px,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");faceSize=px;}
 { // a dark scrollbar to match the field: the system dark theme, loaded only from System32, ignored where it does not exist
  static auto theme=(HRESULT(WINAPI*)(HWND,LPCWSTR,LPCWSTR))GetProcAddress(LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"SetWindowTheme");
  if(theme)theme(edit,L"DarkMode_Explorer",nullptr);}
 SendMessageW(edit,WM_SETFONT,(WPARAM)face,TRUE);SendMessageW(edit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(int(10*scale),int(10*scale)));
 SendMessageW(edit,EM_SETLIMITTEXT,4096,0);SetFocus(edit);SendMessageW(edit,EM_SETSEL,0,-1);paint();
}
void nameEntered(int kind,const W&text);extern S lastInvite;extern W lastAlias;
constexpr UINT NameMsg=WM_APP+23; // Enter and Escape in a one-line field act like its buttons
vector<W> justAdded; // names added while the dialog is open, shown under the field
int addList(int kind,const W&text){ // a pasted list: one name per line, or separated by commas, semicolons or tabs
 int n=0;W cur;auto flush=[&]{W t=cur;cur.clear();while(!t.empty()&&iswspace(t.back()))t.pop_back();size_t a=0;while(a<t.size()&&iswspace(t[a]))a++;t=t.substr(a);if(t.empty())return;
  for(auto&p:tour.players)if(kind==2&&_wcsicmp(p.name.c_str(),t.c_str())==0)return; // the same nickname twice is almost always a double paste
  for(auto&q:tour.teams)if(kind==3&&_wcsicmp(q.name.c_str(),t.c_str())==0)return;
  size_t before=kind==2?tour.players.size():tour.teams.size();nameEntered(kind,t);if((kind==2?tour.players.size():tour.teams.size())>before){justAdded.push_back(kind==2?tour.players.back().name:tour.teams.back().name);n++;}};
 for(wchar_t c:text){if(c==L'\n'||c==L'\r'||c==L','||c==L';'||c==L'\t')flush();else cur+=c;}flush();return n;}
LRESULT CALLBACK nameField(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
 if(m==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE)){PostMessageW(win,NameMsg,w==VK_RETURN?90:91,0);return 0;}
 if(m==WM_CHAR&&(w==L'\r'||w==27))return 0; // no beep
 if(m==WM_PASTE&&(inputKind==2||inputKind==3)&&OpenClipboard(h)){W t;if(HANDLE d=GetClipboardData(CF_UNICODETEXT)){if(auto p=(const wchar_t*)GlobalLock(d)){t.assign(p,wcsnlen(p,1<<16));GlobalUnlock(d);}}CloseClipboard();
  if(t.find_first_of(L"\r\n,;\t")!=W::npos){addList(inputKind,t);SetWindowTextW(h,L"");paint();return 0;}} // a list goes straight in; one name pastes as usual
 return DefSubclassProc(h,m,w,l);}
void openName(int kind){ // 2 player, 3 team, 5 invitation, 6 alias: a one-line field
 editor=false;inputKind=kind;justAdded.clear();
 edit=CreateWindowExW(0,L"EDIT",kind==5?wide(lastInvite).c_str():kind==6?lastAlias.c_str():L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,0,0,400,30,win,nullptr,nullptr,nullptr);
 static HFONT face=nullptr;static int faceSize=0;int px=max(14,int(20*scale));if(faceSize!=px){if(face)DeleteObject(face);face=CreateFontW(-px,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");faceSize=px;}
 SendMessageW(edit,WM_SETFONT,(WPARAM)face,TRUE);SendMessageW(edit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(int(8*scale),int(8*scale)));
 SetWindowSubclass(edit,nameField,1,0);SendMessageW(edit,EM_SETLIMITTEXT,kind==5?200:40,0);SetFocus(edit);SendMessageW(edit,EM_SETSEL,0,-1);paint();}
void closeName(){DestroyWindow(edit);edit=nullptr;SetFocus(win);inputKind=0;paint();}
void finishName(int id){ // 90 add (players, teams) or confirm, 92 add and close, 91 cancel
 wchar_t b[256]={};GetWindowTextW(edit,b,256);W t=b;int k=inputKind;bool blank=t.find_first_not_of(L" \t")==W::npos;
 if(id==91){closeName();return;}
 if(k==2||k==3){if(!blank){addList(k,t);SetWindowTextW(edit,L"");}if(id==92||blank)closeName();else{SetFocus(edit);paint();}return;}
 closeName();nameEntered(k,t);paint();}
void finishInput(bool apply){
 if(inputKind>=2){finishName(apply?92:91);return;}
 wchar_t b[4100];GetWindowTextW(edit,b,4100);S s;
 for(wchar_t c:W(b)){if(c>127){if(apply)return;}s+=isspace((unsigned char)c)?' ':char(c);}
 VS usi; // shogi: SFEN, "position sfen … moves …" and "startpos" are accepted as well
 if(apply&&editor&&game==SHOGI){S t=s;while(!t.empty()&&t.back()==' ')t.pop_back();size_t mv=t.find(" moves ");if(mv!=S::npos){usi=split(t.substr(mv+7));t=t.substr(0,mv);}
  if(t.rfind("position ",0)==0)t=t.substr(9);if(t=="startpos")t=shogiStart;else{S f=fenOfSfen(t);if(!f.empty())t=f;}s=t;}
 if(apply&&editor&&!rootOK(s)){SendMessageW(edit,EM_SETSEL,0,-1);return;}
 if(apply&&editor&&game!=TAL&&loadFen(s)){int bad=edProblem(); // show the problem on the set-up board instead of losing the analysis
  if(bad){DestroyWindow(edit);edit=nullptr;SetFocus(win);cancel();editing=true;edErr=bad;edBrush=-1;paint();return;}}
 DestroyWindow(edit);edit=nullptr;SetFocus(win);
 if(apply){
  if(editor)keepForUndo(false); // a refused typed position must not cost the current analysis
  reset(game,2);
  if(editor){root=s;edApplied=true;request();for(auto&u:usi)importQ.push_back(fairyOf(u));}
  else for(auto w:split(s)){
   if(w=="*"||w=="1-0"||w=="0-1"||w=="1/2-1/2")break;
   if(w.find('.')!=S::npos)w=w.substr(w.rfind('.')+1);
   if(w.size())importQ.push_back(w);
  }
 }paint();
}
S startRoot;int startGame=-1,startMode=-1; // the match's starting position (shogi handicap), kept for the rematch
void act(int id){
 if(id>=600&&id<=603){int&p=arrowPct[id-600];p=p>=100?10:p+10;paint();return;} // keyboard and controller: each press adds 10 %
 if(edit){if(inputKind>=2&&(id==90||id==91||id==92))finishName(id);else if(id==90||id==91)finishInput(id==90);return;}
 if(id<0||sessionLoad.armed||rescue.armed)return;
 if(netMid>=0&&(id<=6||id==352||id==46||(id>=T&&id<TT)))return;
 bool keepsReview=id==46||id==15||id==16||id==17||id==18||id==48||(id>=313&&id<=315)||(id>=330&&id<1000&&id!=352)||(id>=60&&id<73)||id==T+300||id==T+301||(id>=T+320&&id<=T+334)||id==T+313||id==T+314||id>=TT;
 if(!keepsReview)sweep.clear(); // menus, settings and view toggles leave a running review alone
 if(id!=17)sound(8);importQ.clear();keyFocus=-1;
 if(id>=TT){tourAct(id-TT);return;}
 if(id>=310&&id<=312&&mode==2){ // play exactly the move this row showed, and only in the position it was shown for
  S mv=rowMove[id-310];if(!mv.empty()&&rowAt==cur&&rowPage==linePage&&anaTab==0&&rowFen==st.fen&&!pending&&st.find(mv)>=0)playMove(st.find(mv));return;}
 if(id==313||id==314||id==315){if(id==315)branchPage=(branchPage+1)%max(1,int(tree[cur].kids.size()+2)/3);else linePage+=id==313?-1:1;paint();return;}
 if(id==320||id==321){menu=id-316;paint();return;}
 if(netMid>=0&&(id==323&&menu>=4||id==324||id==325||id==321)){ // Kralle Link: resigning, draws, claims and declarations are requests to the host
  S ply=to_string(pathTo(cur).size()),m=to_string(netMid);
  if(id==323)netSend((menu==4?"RESIGN ":"DRAW ")+m+" "+ply);else if(id==321)netSend("DRAW "+m+" "+ply);else netSend((id==324?"CLAIM ":"DECLARE ")+m+" "+ply);
  menu=0;paint();return;}
 if(id==324&&claimable()){tick();if(st.end)return;int cause=drawProof();st.end=3;st.cause=cause;stamp=0;wanted=++serial;pending=false;tree[cur].snap=st;cancel();surge(4);sound(4);paint();return;} // FIDE 9.2 / 9.3
 if(id==325&&game==SHOGI&&!pending&&mode!=2&&!bot()&&!st.end&&declarable(st,st.stm)){tick();if(st.end)return;st.end=st.stm==0?1:2;st.cause=C_DECLARE;stamp=0;wanted=++serial;pending=false;tree[cur].snap=st;cancel();surge(4);sound(4);paint();return;}
 if(id==323&&menu>=4){
  tick();if(!st.end){reason=menu==4?8:9;st.end=reason==9?3:mode==0?1+seatAI:2-st.stm;
  if(reason==8&&game==CHESS&&st.dead[st.end-1])st.end=3;st.cause=reason==8?C_RESIGN:C_AGREED;tree[cur].snap=st;stamp=0;wanted=++serial;pending=false;step=0;cancel();surge(4);sound(4);}menu=0;paint();return;
 }
 if(editing&&id<T&&id!=15&&id!=16&&id!=17&&id!=18)editing=false; // leaving the set-up screen any other way closes it
 if(id>=T){
  int k=id-T;
  if(k<100){edBrush=edBrush==k?-1:k;palDrag=true;}
  else if(k==100)edClear();else if(k==101)edStart();else if(k==102||k==103)edSide=k-102;
  else if(k==104||k==105){edApply(k==105);return;}
  else if(k==106)editing=false;
  else if(k==107){editing=false;openInput(true);return;}
  else if(k>=200&&k<214){auto p=palette();edHandAdd((k-200)/7,(k-200)%7,edBrush>=0&&edBrush<(int)p.size()&&p[edBrush].c=='.'?-1:1);}
  else if(k==300)threats=!threats;else if(k==301)blind=!blind;
  else if(k==302){quiz=!quiz;hintLevel=0;quizMsg=0;judgeAt=-1;practiceKind=quiz?1:0;blind=false;anaTab=1;}
  else if(k==305)guessStart();else if(k==306)openingStart();else if(k==307)pictureStart();
  else if(k==308)exerciseNext(6);else if(k==309)exerciseNext(7);else if(k==310){if(lessonAt>=0)lessonNext();else exerciseNext(practiceKind);}else if(k==318)lessonNext();
  else if(k==311)pictureReveal();else if(k==312){editing=false;openInput(true);return;}
  else if(k==313)exportLine();else if(k==314)toggleFull();
  else if(k==316&&learning())symbols=!symbols;
  else if(k==317&&learning()){reset(SHOGI,2);anaTab=1;dropReason=0;root="4k4/9/9/9/9/9/3P5/9/4K4[PN] w - - 0 1";request();}
  else if(k>=320&&k<=322){dropReason=0;anaTab=k-320;}else if(k>=330&&k<=334)annotColor=k-330;
  else if(k==303){quiz=true;hintLevel=min(3,hintLevel+1);}
  else if(k==304)practiceMistakes();
  paint();return;
 }
 if(id>=1000){goTo(id-1000);return;}
 if(id>=330){
  if(id<=331)setupMode=id-330;
  if(id>=332&&id<=334)nextSide=id-332;
  if(id>=335&&id<=339)strength=id-335;
  if(id>=340&&id<=346){int cat=id-340;if(game!=SHOGI&&cat==5)cat=6;static const int first[]={0,TM_1_0,10,13,15,TM_BYO,TM_CUSTOM};timeMode=first[cat];}
  if(id>=400&&id<400+TM_COUNT)timeMode=id-400;
  if(id>=420&&id<=426)handicap=id-420;
  if(id==430){menu=7;paint();return;}
  if(id==440){menu=6;capturing=-1;conflictWith=-1;}
  if(id==441)toggleFull();if(id==442)rumbleOn=!rumbleOn;
  if(id==444){defaultBindings();padDelay=190;padRate=55;padDead=24;conflictWith=-1;capturing=-1;}
  if(id==445)sound(saveSettings()?3:9);
  if(id==450||id==451){ctrlTab=id-450;capturing=-1;conflictWith=-1;}
  if((id>=460&&id<460+K_COUNT*2)||(id>=520&&id<520+P_COUNT)){capturing=capturing==id?-1:id;conflictWith=-1;}
  if(id>=500&&id<500+K_COUNT){int a=id-500;conflictWith=-1;for(int s:{0,1}){if(!keyDef[a][s]){keys[a][s]=0;continue;}int c=bindKey(a,s,keyDef[a][s]);if(c>=0)conflictWith=c;}}
  if(id>=540&&id<540+P_COUNT)conflictWith=bindPad(id-540,padDef[id-540]);
  if(id==352){if(setupMode!=mode)park();reset(game,setupMode);
   static const char* handicaps[]={"","lnsgkgsn1/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1","lnsgkgsnl/1r7/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1","lnsgkgsnl/7b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1","lnsgkgsnl/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1","1nsgkgsn1/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1","2sgkgs2/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"};
   if(game==SHOGI&&handicap>0&&handicap<7){root=handicaps[handicap];request();}startRoot=root;startGame=game;startMode=mode;} // the stronger player (second) removes pieces and moves first
  if(id>=360&&id<=363)animMs=vector<int>{0,50,100,180}[id-360];
  if(id>=370&&id<=375){bool* b[]={&hints,&premoves,&contrast,&coords,&symbols,&bar};*b[id-370]=!*b[id-370];if(!premoves){queueMoves.clear();held.clear();}}
  if(id>=390&&id<=394)arrows=id-390;
  if(id==395){if(!animMs){animMs=50;reduced=false;}else reduced=!reduced;}
  if(id>=380&&id<=384){frequency=id-380;delayed=-1;nextSpeech=now()+1000;}
  paint();return;
 }
 if(id>=281&&id<=287){pick(id-200);return;}
 if(id>=291&&id<=297){if(premoveSide()<0&&sharedPre())offSide=1-st.stm;if(premoveSide()>=0){if(sel>=0&&sel!=id-210)sel=-1;pick(id-210);}return;} // the waiting side's hand: a drop premove
 if(id>=100&&id<100+(int)choice.size()){playMove(choice[id-100]);return;}
 if(id==98){cancel();return;}
 if(id<=2){if(id!=game)change(id,mode);}
 else if(id==4||id==5){if(mode!=id-4)change(game,id-4);}
 else if(id==6){if(mode!=2)visit(liveAt());else{cancel();request();if(tree[cur].has)st=tree[cur].snap;}} // pressing Analysis again recalculates
 else if(id==7&&netMid>=0){if(st.end||netSide<0){if(netSide<0)netSend("WATCH -1");netMid=-1;netSide=-1;menu=7;orgTab=4;}else{setupMode=1;menu=3;}} // after a digital match: back to the Link tab
 else if(id==7&&localMid>=0&&st.end){localReturn();} // after a tournament game, back to the tournament
 else if(id==7){if(st.end&&mode!=2){ /* in Analysis, New game always asks what to play; it never restarts Analysis */S r=startGame==game&&startMode==mode?startRoot:S();bool repeat=game==SHOGI&&st.end==3&&!st.cause;int oldSide=nextSide;bool flip=rot;if(repeat&&mode==0)nextSide=seatAI;reset(game,mode);nextSide=oldSide;if(repeat&&mode==1)rot=!flip;if(!r.empty()){root=r;request();}}else{setupMode=mode==1?1:0;menu=3;say(drawLine(0,19));}}
 else if(id==15)menu=2;
 else if(id==16)rot=!rot;
 else if(id==17){mute=!mute;if(mute)audioBus.play(0,0);else sound(8);}
 else if(id==18){
  menu=menu?0:1;say(drawLine(0,19));
 }
 else if(id>=30&&id<=33)stepHistory(id);
 else if(id==40)saveGame();
 else if(id==41)openGame();
 else if(id==42)startEditor();
 else if(id==46){if(mode!=2&&tree[cur].hasEv&&cur==0){visit(cur);return;}auto p=pathTo(cur);int j=cur;while(nextOf(j)>=0){j=nextOf(j);p.push_back(j);}p.insert(p.begin(),0);
  sweep.clear();for(int i:p)if(!tree[i].hasEv)sweep.push_back(i);if(!sweep.empty()){int f=sweep.front();sweep.pop_front();visit(f);}else if(mode!=2)visit(cur);}
 else if(id==47){setupMode=mode==1?1:0;menu=3;}
 else if(id==48)resultShut=true;
 else if(id==53)meme=!meme;
 else if(id>=60&&id<73){lang=id-60;menu=0;say(drawLine(0,19));}
 paint();
}
void key(int k){
 if(capturing>=460&&capturing<520){ // the next key becomes the binding, unless another action already uses it
  if(k==VK_ESCAPE){capturing=-1;conflictWith=-1;paint();return;}
  int a=(capturing-460)/2,s=(capturing-460)%2;conflictWith=bindKey(a,s,k);if(conflictWith<0)capturing=-1;paint();return;}
 int a=keyAction(k);
 if(confirmFor){if(k==VK_ESCAPE||a==K_CANCEL){confirmFor=0;paint();}return;} // the question is answered or cancelled, nothing else
 if(menu==8){if(a==K_FULL){if(fullscreen)spectatorExit();else{toggleFull();specEnteredAt=now();}return;}if(gridCount&&gridKey(a==K_CANCEL?VK_ESCAPE:k))return;gridOpen(0);if(k==VK_ESCAPE||a==K_CANCEL)spectatorExit();return;} // Esc, F11 (from full screen) and Back leave; nothing else reacts // the spectator screen reacts to nothing else
 if(a==K_FULL){toggleFull();return;}
 if((k==VK_ESCAPE||a==K_CANCEL)&&!menu&&!editing){ // one step at a time: the gesture, the selection, the premoves
  if(rightFrom>=0||down>=0){rightFrom=down=drag=-1;moving=false;sel=-1;offSide=-1;ReleaseCapture();repaintBoard();return;}
  if(sel>=0||!route.empty()||(!choice.empty()&&!pending)){sel=-1;offSide=-1;route.clear();choice.clear();repaintBoard();return;}
  if(!queueMoves.empty()||!held.empty()){queueMoves.clear();held.clear();repaintBoard();return;}}
 if(a==K_CLEAR&&!menu&&!editing){clearMarks(view>=0&&view<(int)tree.size()?tree[view].snap.fen:st.fen);repaintBoard();return;}
 if((k==VK_ESCAPE||a==K_CANCEL)&&editing&&(edDragging||edDown>=0||palDrag)){edCancelDrag();return;} // a drag in the editor stops; nothing is placed
 if(k==VK_ESCAPE||a==K_CANCEL){if(menu==7){if(forfeitAsk>=0){forfeitAsk=-1;paint();return;}menu=0;paint();return;}if(menu==6){menu=1;capturing=-1;paint();return;}
  if(menu)say(drawLine(0,19));menu=0;editing=false;quiz=false;practiceKind=0;blind=false;judgeAt=-1;panelFocus=false;cancel();return;}
 if(editing&&!menu){if(a==K_FLIP)act(16);return;}
 if(menu){
  auto it=find_if(hits.begin(),hits.end(),[](auto&h){return h.id==keyFocus;});
  if(k==VK_TAB&&!hits.empty()){int j=it==hits.end()?0:int(it-hits.begin())+(GetKeyState(VK_SHIFT)<0?-1:1);keyFocus=hits[(j+hits.size())%hits.size()].id;}
  if(k==VK_UP||k==VK_DOWN)keyFocus=spatial(keyFocus,k==VK_UP?1:2);
  if(k==VK_RETURN&&keyFocus>=0)act(keyFocus);
  if(k==VK_RIGHT||k==VK_LEFT){int d=k==VK_LEFT?-1:1;
   if(keyFocus==350){timeMode=TM_CUSTOM;customSec=clamp(customSec+60*d,0,180*60+59);}else if(keyFocus==351){timeMode=TM_CUSTOM;customSec=clamp(customSec+d,0,180*60+59);}
   else if(keyFocus==356){timeMode=TM_CUSTOM;customInc=clamp(customInc+d,0,60);}else if(keyFocus==357){timeMode=TM_CUSTOM;customByo=clamp(customByo+d,0,60);}
   else if(keyFocus==354)volume=clamp(volume+d,0,100);else if(keyFocus==355)dialogPx=clamp(dialogPx+d,18,32);
   else if(keyFocus==396)padDead=clamp(padDead+d,8,60);else if(keyFocus==397)padDelay=clamp(padDelay+10*d,80,600);else if(keyFocus==398)padRate=clamp(padRate+5*d,25,250);
   else keyFocus=spatial(keyFocus,k==VK_LEFT?3:4);}
  paint();return;
 }
 if(focusSq>=0&&k>=VK_LEFT&&k<=VK_DOWN){int d=k==VK_LEFT?-1:k==VK_RIGHT?1:k==VK_DOWN?n:-n;focusSq=clamp(focusSq+(rot?-d:d),0,n*n-1);repaintBoard();return;}
 if(k==VK_UP||k==VK_DOWN){focusSq=sel>=0&&sel<81?sel:n*n/2;repaintBoard();return;}
 if(a==K_SELECT&&focusSq>=0){pick(focusSq);return;}
 if(k>='1'&&k<='9'&&a<0){if(choice.size())act(100+k-'1');else if(k<='3')act(k-'1');return;}
 static const int target[K_COUNT]={16,17,7,6,5,4,18,31,32,30,33,T+300,T+303,-1,-1,-1,-1};
 if(a>=0&&target[a]>=0)act(target[a]);
}
// Controller input. Directions move this controller's own board cursor (or the button focus in menus);
// with two controllers in Two Players, each one moves only its own side's pieces.
int seatOf(int p){if(mode!=1||pads.count()<2||netMid>=0)return -1;int r=0;for(int i=0;i<p&&i<4;i++)r+=pads.on[i];return min(r,2);} // 2 = spectator controller
int padStart(int p){
 if(sel>=0&&sel<81)return sel;int side=seatOf(p)>=0?min(seatOf(p),1):mode==0?1-seatAI:st.stm;
 int best=-1;float bd=1e9;for(int i=0;i<n*n;i++)if(owner(st.board[i])==side){float dx=i%n-(n-1)/2.f,dy=i/n-(n-1)/2.f,d=dx*dx+dy*dy;if(d<bd){bd=d;best=i;}}
 return best<0?n*n/2:best;
}
void padInput(int p,int code){
 if(confirmFor){if(code==padMap[P_CANCEL]){confirmFor=0;paint();}return;} // a controller can only cancel the question
 if(code==17||code==18){if(code==18){padSq[p]=-1;if(!pads.count())panelFocus=false;}paint();return;} // hot-plug
 if(capturing>=520&&capturing<540){if(code>=5){conflictWith=bindPad(capturing-520,code);if(conflictWith<0)capturing=-1;paint();}return;}
 int action=-1;for(int a=0;a<P_COUNT;a++)if(padMap[a]==code)action=a;
 bool dir=code>=1&&code<=4;
 if(menu==8){if(action==P_CANCEL||action==P_PANEL)spectatorExit();return;} // B or Back/View leaves the spectator screen
 if(!choice.empty()&&!menu&&seatOf(p)>=0&&seatOf(p)!=st.stm)return; // only the mover chooses a promotion
 if(menu||editing||!choice.empty()||panelFocus||edit){
  if(dir){if(keyFocus<0&&!hits.empty())keyFocus=hits.front().id;else keyFocus=spatial(keyFocus,code);paint();return;}
  if(action==P_SELECT&&keyFocus>=0){int f=keyFocus;act(f);if(panelFocus)keyFocus=f;return;}
  if(action==P_CANCEL||action==P_PANEL){if(panelFocus){panelFocus=false;keyFocus=-1;paint();}else key(VK_ESCAPE);return;}
  if(action==P_SETTINGS)act(18);
  return;
 }
 int side=seatOf(p);bool mine=side<0||st.stm==side;
 if(dir){int&s=padSq[p];if(s<0){s=padStart(p);repaintBoard();return;}
  int r=rot?n-1-s/n:s/n,c=rot?n-1-s%n:s%n;if(code==1)r--;if(code==2)r++;if(code==3)c--;if(code==4)c++;
  r=clamp(r,0,n-1);c=clamp(c,0,n-1);s=rot?(n-1-r)*n+(n-1-c):r*n+c;repaintBoard();return;}
 switch(action){
  case P_SELECT:if(padSq[p]<0)padSq[p]=padStart(p);else if(mine||(premoves&&side>=0&&side<2)){pickSeat=side;pick(padSq[p]);pickSeat=-1;}break; // a seated controller may premove in the other's turn
  case P_CANCEL:if(sel>=0||!route.empty()){sel=-1;route.clear();repaintBoard();}else if(!queueMoves.empty()&&(side<0||side==queueSide)){queueMoves.clear();held.clear();repaintBoard();}break; // a seated controller clears only its own side's premoves
  case P_HAND:{ // shogi: the next piece in hand; other games: the next own piece
   int stm=mode==0?1-seatAI:st.stm;if(!mine)break;
   if(game==SHOGI){vector<int> hand;for(char c:S("PLNSGBR")){char h=stm?char(tolower(c)):c;if(st.hand.find(h)!=S::npos)hand.push_back(handId(h));}
    if(!hand.empty()){int nx=hand[0];for(size_t i=0;i<hand.size();i++)if(hand[i]==sel){nx=hand[(i+1)%hand.size()];break;}sel=-1;route.clear();act(200+nx);break;}} // handId already counts from 81
   int s=padSq[p];for(int k=1;k<=n*n;k++){int i=((s<0?0:s)+k)%(n*n);if(owner(st.board[i])==stm){padSq[p]=i;break;}}repaintBoard();break;}
  case P_FLIP:act(16);break;case P_BACK:act(31);break;case P_FORWARD:act(32);break;case P_ANALYSIS:act(6);break;
  case P_HINT:act(T+303);break;case P_SETTINGS:act(18);break;
  case P_PANEL:panelFocus=true;keyFocus=hits.empty()?-1:hits.front().id;paint();break;
 }
}
// Persistent top-down DIB. GDI+ draws in memory. A single opaque BitBlt presents it.
struct Surface{
 HDC mem=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ original=nullptr;
 bool neutral=false,overlay=false;vector<C> scene;void* pixels=nullptr;int width=0,height=0;
 void release(){
  if(mem){SelectObject(mem,original);DeleteObject(bitmap);DeleteDC(mem);}
  mem=nullptr;pixels=nullptr;
 }
 void resize(HDC dc,int w,int h){
  if(width==w&&height==h&&mem)return;
  release();scaled.clear();seams.mapped=false;width=w;height=h;
  BITMAPINFO info{};auto&b=info.bmiHeader;b.biSize=sizeof b;b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;
  bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);mem=CreateCompatibleDC(dc);
  original=SelectObject(mem,bitmap);scene.resize(size_t(w)*h);sceneDirty=true;
 }
} surface;
atomic<bool> pulsePending=false,pulseStop=false,awake=true;
constexpr UINT Pulse=WM_APP+19;
thread pacer;
void pace(){
 using namespace chrono;
 HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
 if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
 auto next=steady_clock::now();
 while(!pulseStop){
  auto t=steady_clock::now();if(next<t-milliseconds(20))next=t;
  next+=awake?nanoseconds(16666667):nanoseconds(80000000);
  LARGE_INTEGER due;due.QuadPart=-max(1LL,(long long)duration_cast<nanoseconds>(next-steady_clock::now()).count()/100);
  if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer,120);else Sleep(16);
  if(awake&&!pulseStop&&!pulsePending.exchange(true))PostMessageW(win,Pulse,0,0);
 }
 if(timer)CloseHandle(timer);
}
void render(HDC dc,int w,int h){
 if(w<=0||h<=0)return;
 scale=min(w/1260.f,h/810.f);ox=(w-1260*scale)/2;oy=(h-810*scale)/2;viewW=w;viewH=h;
 surface.resize(dc,w,h);
 auto configure=[](G::Graphics& a){
  g=&a;g->TranslateTransform(ox,oy);g->ScaleTransform(scale,scale);
  g->SetSmoothingMode(G::SmoothingModeAntiAlias);g->SetTextRenderingHint(G::TextRenderingHintAntiAliasGridFit);
 };
 // Keep the expensive position layer unchanged while a player moves the cursor or selects a piece.
 const bool clean=!menu&&!edit&&!editing&&mode!=2&&view<0&&drag<0&&rightFrom<0&&!pending&&!st.end&&
   choice.empty()&&route.empty()&&none_of(marks.begin(),marks.end(),[](auto&k){return k.fen==st.fen;})&&queueMoves.empty()&&!animAt&&fxSq<0&&game!=TAL&&sel<81;
 bool quick=!sceneDirty&&boardDirty&&clean&&surface.neutral;
 if(quick){surface.overlay=true;boardDirty=false;}
 if(sceneDirty||boardDirty){
  surface.overlay=false;surface.neutral=clean&&sel<0&&focusSq<0&&pads.count()==0;
  G::Bitmap buf(w,h,w*4,PixelFormat32bppPARGB,(BYTE*)surface.scene.data());
  G::Graphics canvas(&buf);configure(canvas);
  if(sceneDirty||menu||edit||!choice.empty()||rightFrom>=0){
   g->Clear(color(bg));draw(false);
   if(edit){
    hits.clear();box(0,0,1260,810,bg,210);
    if(inputKind>=2){ // a name, a team, an invitation or an alias: one line, clear actions
     bool many=inputKind==2||inputKind==3;slab(300,214,660,360,panel,255,14);slabEdge(300,214,660,360,mint,1.5f,14,160);
     txt(inputKind==2?wy(Y_ADDPLAYERS):inputKind==3?wx(X_ADDTEAM):inputKind==5?wx(X_PASTE):wx(X_ALIAS),326,228,608,44,22,mint,0,true);
     if(many)txt(inputKind==2?wy(Y_NICKNAME):vx(71),326,276,608,22,13,gray);
     box(322,300,616,48,0x15151d);border(322,300,616,48,mint,2);MoveWindow(edit,int(ox+330*scale),int(oy+310*scale),int(600*scale),int(30*scale),TRUE);
     if(many)txt(inputKind==2?wy(Y_ADDHINT)+L"\n"+wy(Y_NONAMEINFO):wy(Y_TEAMHINT),326,356,608,48,13,ink,0,false,true);
     if(many&&!justAdded.empty()){W t;for(size_t i=justAdded.size()>6?justAdded.size()-6:0;i<justAdded.size();i++)t+=(t.empty()?W():L" · ")+justAdded[i];
      txt(L"✓  "+wy(Y_ADDED)+L" ("+to_wstring(justAdded.size())+L"):  "+t,326,410,608,40,14,mint,0,true,true);}
     if(many){button(90,L"+  "+(inputKind==2?wy(Y_ADDPLAYER1):wx(X_ADDTEAM)),326,500,196,50,true,16);button(92,wy(Y_CONTINUE),532,500,196,50,false,16);button(91,tr(29),738,500,196,50,false,16);}
     else{button(90,wy(Y_CONTINUE),326,500,296,50,true,16);button(91,tr(29),638,500,296,50,false,16);}
    }else{
    box(300,254,660,300,panel);txt(editor?tr(35):tr(39),326,267,590,44,22,mint);
    border(322,317,616,146,mint,2);MoveWindow(edit,int(ox+325*scale),int(oy+320*scale),int(610*scale),int(140*scale),TRUE);
    button(90,tr(38),326,480,290,47,true);button(91,tr(29),644,480,290,47);}
   }
  }else{
   g->SetClip(G::RectF(BX-4,BY-4,BW+8,BW+8));shownBoard(false);
  }
  sceneDirty=boardDirty=false;g=nullptr;
 }
 int l=max(0,int(ox+BX*scale)-3),r=min(w,int(ox+(BX+BW)*scale)+4);
 int top=max(0,int(oy+BY*scale)-3),bottom=min(h,int(oy+(BY+BW)*scale)+4);
 if(quick){for(int y=top;y<bottom;y++)memcpy((C*)surface.pixels+y*w+l,surface.scene.data()+y*w+l,(r-l)*4);}
 else memcpy(surface.pixels,surface.scene.data(),size_t(w)*h*4);
 if(surface.overlay){
  G::Bitmap buf(w,h,w*4,PixelFormat32bppPARGB,(BYTE*)surface.pixels);
  G::Graphics canvas(&buf);configure(canvas);
  float d=unit();
  if(sel>=0&&sel<n*n){float x=X(sel),y=Y(sel);border(x+2,y+2,d-4,d-4,hair,4);
   for(int a:{0,1})for(int b:{0,1}){float u=x+3+a*(d-6),v=y+3+b*(d-6);ln(u,v,u+(1-2*a)*d*.28f,v,skin,3);ln(u,v,u,v+(1-2*b)*d*.28f,skin,3);}}
  if(hints&&sel>=0&&!bot())for(auto&t:st.legal)if(matching(t)){
   int i=t.b;float x=X(i)+d/2,y=Y(i)+d/2;
   if(st.board[i]=='.')kralleX(x,y,d,contrast);else fangFrame(x,y,d,contrast);
  }
  if(focusSq>=0)focusFrame(X(focusSq),Y(focusSq),d,ink);
  for(int p=0;p<4;p++)if(padSq[p]>=0&&pads.on[p])focusFrame(X(padSq[p]),Y(padSq[p]),d,p%2?eyeRed:eyeBlue);
  g=nullptr;
 }
 if(quick){BitBlt(dc,l,top,r-l,bottom-top,surface.mem,l,top,SRCCOPY);GdiFlush();return;}
 if(!menu&&!edit&&effects()&&animMs>50){
  if(!seams.mapped)seams.mapSeams(surface.scene.data(),w,h,ox,oy,scale);
  seams.flow(static_cast<C*>(surface.pixels));
 }
 if(!menu&&!edit&&(effects()||drag>=0)){
  G::Bitmap buf(w,h,w*4,PixelFormat32bppPARGB,(BYTE*)surface.pixels);
  G::Graphics canvas(&buf);configure(canvas);liveLayer();g=nullptr;
 }
 BitBlt(dc,0,0,w,h,surface.mem,0,0,SRCCOPY);GdiFlush();
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST){mx=int((GET_X_LPARAM(l)-ox)/scale);my=int((GET_Y_LPARAM(l)-oy)/scale);}
 switch(msg){
 case WM_DPICHANGED:{auto r=(RECT*)l;SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);paint();return 0;}
 case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={560,420};return 0;
 case WM_ERASEBKGND:return 1;
 case WM_CTLCOLOREDIT:{static HBRUSH field=CreateSolidBrush(RGB(0x15,0x15,0x1d));HDC d=(HDC)w;SetTextColor(d,RGB((ink>>16)&255,(ink>>8)&255,ink&255));SetBkColor(d,RGB(0x15,0x15,0x1d));return (LRESULT)field;} // Kralle's colours, not a white field
 case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);render(dc,r.right,r.bottom);EndPaint(h,&ps);return 0;}
 case NameMsg:if(edit&&inputKind>=2)act(int(w));return 0;
 case WM_APP:drain();
  if(!pending&&importQ.empty()&&sessionLoad.armed&&!sessionApply())rescueRestore(); // a session file: the replayed tree must match it exactly
  if(rescue.armed&&!pending&&importQ.empty())rescue.armed=false; // the file replayed completely
  if(!pending&&!importQ.empty()&&importQ.front()[0]=='@'){int k=atoi(importQ.front().c_str()+1);importQ.pop_front();if(k<0||k>=(int)tree.size()||failed)rescueRestore();else visit(k,true);netPump();return 0;} // a session: back to a branch point
  if(!pending&&!importQ.empty()){
   S s=csaResolve(importQ.front());importQ.pop_front();int i=0;for(auto&m:st.legal){if(sameMove(m,s))break;i++;}
   if(i==(int)st.legal.size()||st.end||failed)rescueRestore();else playMove(i); // a refused move brings the previous game back
  }netPump();return 0;
 case NetMsg:netEvents();netPump();return 0;
 case WM_MOUSEMOVE:{
  if(menu==8){bool was=now()-specMouseAt<3000;specMouseAt=now();if(!was)paint();}
  if(slide>=0){setSlide(slide,mx);return 0;}
  if(editing&&(edDown>=0||palDrag)&&(w&MK_LBUTTON)){edMx=mx;edMy=my;if(!edDragging&&hypotf(mx-edFromX,my-edFromY)>6)edDragging=true;if(edDragging){paint();return 0;}}
  int b=hit(mx,my);if(b!=hover){hover=b;hoverAt=now();paint();}
  if(!moving&&down>=0&&boardAt(mx,my)!=down&&grabSide(down)>=0&&!pending&&!choice.size()&&!(netMid>=0&&netSide<0)){moving=true;drag=down;sel=down;boardDirty=true;}
  if(drag>=0)InvalidateRect(h,nullptr,FALSE);else if(rightFrom>=0)repaintBoard();return 0;}
 case WM_LBUTTONDBLCLK:
 case WM_LBUTTONDOWN:{
  dropReason=0;
  { // a double-click on an empty square clears that position's arrows. The first click may have left history, so it goes back there.
   static long long lastAt=0;static int lastSq=-1,lastView=-1;static S lastFen;
   int s=menu||edit||editing||hit(mx,my)>=0?-1:boardAt(mx,my);const State& on=view>=0&&view<(int)tree.size()?tree[view].snap:st;
   // the same position as the first click, or the first click left history for the live game
   bool recent=s>=0&&s==lastSq&&now()-lastAt<=(long long)GetDoubleClickTime()&&(lastFen==on.fen||(lastView>=0&&view<0));
   bool empty=s>=0&&s<81&&(recent||on.board[s]=='.')&&none_of(queueMoves.begin(),queueMoves.end(),[&](auto q){return q.second==s;}); // a queued premove's square is not empty: clicking it again continues the premove
   if(empty&&sel<0&&(recent||(msg==WM_LBUTTONDBLCLK&&s!=lastSq))){S f=recent?lastFen:on.fen;int v=recent?lastView:view;lastSq=-1;clearMarks(f);
    if(v>=0&&v<(int)tree.size()&&tree[v].snap.fen==f)view=v;down=-1;repaintBoard();return 0;}
   if(s>=0&&s<81&&on.board[s]=='.'){lastSq=s;lastAt=now();lastFen=on.fen;lastView=view;}else lastSq=-1;
  }
  if(menu==8&&hit(mx,my)==299){spectatorExit();return 0;}
  if(menu==8&&gridCount){gridPick(mx,my);return 0;}
  if(editing){edFromX=edMx=mx;edFromY=edMy=my;edDragging=false;}
  int b=hit(mx,my);if(b==350||b==351||b==354||b==355||b==356||b==357||(b>=396&&b<=398)||(b>=600&&b<=603)){slide=b;SetCapture(h);setSlide(b,mx);return 0;}if(b>=0){act(b);UpdateWindow(h);return 0;}
  if(menu||edit||!choice.empty())return 0;
  if(editing){edDown=boardAt(mx,my);if(edDown>=0)SetCapture(h);return 0;}
  if(view>=0){view=-1;paint();return 0;}
  focusSq=-1;down=boardAt(mx,my);moving=false;selectedDown=false;if(down>=0){
   SetCapture(h);
   if(!st.end&&!pending&&sel!=down&&grabSide(down)>=0&&(premoveSide()<0||sel<0)&&!(netMid>=0&&netSide<0)){
    if(grabSide(down)!=st.stm)offSide=grabSide(down); // the waiting player picks up a piece: a premove
    route.clear();sel=down;selectedDown=true;repaintBoard();UpdateWindow(h);
   }
  }return 0;}
 case WM_LBUTTONUP:{
  if(editing){int i=boardAt(mx,my),a=edDown;bool dragged=edDragging;edDown=-1;edDragging=false;if(a>=0)ReleaseCapture();
   if(palDrag&&a<0&&i>=0)edPlace(i,true);else if(a>=0&&i>=0){if(i==a&&!dragged)edPlace(i,false);else if(i!=a)edMove(a,i);}
   else if(a>=0&&i<0&&dragged&&edBoard[a]!='.'){edBoard[a]='.';edProm[a]=0;edErr=0;} // a piece dragged off the board is taken off
   palDrag=false;paint();return 0;}
  int i=boardAt(mx,my),a=down;down=drag=-1;ReleaseCapture();if(moving)paint();if(a>=0&&!menu&&!edit){if(moving&&i!=a){sel=a;pick(i);}else if(pending&&i>=0&&i!=a){pick(a);pick(i);}else if(!moving&&a==i&&!selectedDown)pick(i);}return 0;}
 case WM_RBUTTONDOWN:if(editing&&!menu&&!edit){int i=boardAt(mx,my);if(i>=0){edBoard[i]='.';edProm[i]=0;edErr=0;paint();}return 0;}
  if(!menu&&!edit){rightFrom=boardAt(mx,my);SetCapture(h);}return 0;
 case WM_MOUSEWHEEL:if(!menu&&!edit&&!editing){act(GET_WHEEL_DELTA_WPARAM(w)>0?31:32);}return 0; // wheel steps through the moves
 case WM_RBUTTONUP:{
  int a=rightFrom,b=boardAt(mx,my);rightFrom=-1;ReleaseCapture();
  const State& onScreen=view>=0&&view<(int)tree.size()?tree[view].snap:st;
  if(a>=0&&a==b&&view<0&&!queueMoves.empty()&&cancelPremoveAt(a)){sel=-1;offSide=-1;repaintBoard();return 0;} // a right-click on a premove's square takes that premove back
  if(a>=0&&a==b&&view<0&&a<81&&st.board[a]=='.'&&(!queueMoves.empty()||!held.empty())&&none_of(marks.begin(),marks.end(),[](auto&m){return m.fen==st.fen;})){ // an empty square with no arrows left to clear: the premoves go
   queueMoves.clear();held.clear();sel=-1;offSide=-1;repaintBoard();return 0;}
  if(a>=0&&a==b&&a<81&&onScreen.board[a]=='.'&&!(w&(MK_SHIFT|MK_CONTROL))&&GetKeyState(VK_MENU)>=0){clearMarks(onScreen.fen);repaintBoard();return 0;} // a right-click on an empty square clears that position's arrows
  if(a>=0&&b>=0){C c=annot[(w&MK_SHIFT)?1:(w&MK_CONTROL)?2:GetKeyState(VK_MENU)<0?3:annotColor];
   const S& shownFen=view>=0&&view<(int)tree.size()?tree[view].snap.fen:st.fen; // the position on screen, history included
   auto i=find_if(marks.begin(),marks.end(),[&](auto&m){return m.a==a&&m.b==b&&m.fen==shownFen;});if(i!=marks.end())marks.erase(i);else{if(marks.size()>=600)marks.erase(marks.begin());marks.push_back({a,b,c,shownFen});}paint();}return 0;}
 case WM_CAPTURECHANGED:if(slide>=0||drag>=0||rightFrom>=0)paint();slide=-1;down=rightFrom=drag=-1;return 0;
 case WM_KEYDOWN:key((int)w);return 0;
 case WM_SYSKEYDOWN:if(w==VK_F10||w==VK_MENU)return 0;break;
 case PadMsg:{int code=int(l&255);long long t=(l>>8)&0x3fffffff;
  if(code<17&&t){long long lag=(Pads::us()&0x3fffffff)-t;if(lag<0)lag+=1LL<<30;padLagSum+=lag;padLagN++;padLagMax=max(padLagMax,(int)lag);} // software: poll to handler
  padInput((int)w,code);return 0;}
 case WM_DROPFILES:{wchar_t p[1024]={};DragQueryFileW((HDROP)w,0,p,1024);DragFinish((HDROP)w);W path(p); // a game or tournament file dropped on the window
  if(netMid>=0||sessionLoad.armed||rescue.armed)return 0;if(path.size()>6&&_wcsicmp(path.c_str()+path.size()-6,L".ktour")==0){if(tourAtRisk()){confirmFor=3;confirmPath=path;menu=7;paint();}else if(tourOpen(path))menu=7;else sound(9);}else if(!path.empty()&&!openFrom(path))openRefused();paint();return 0;}
 case Pulse:{
  pulsePending=false;if(IsIconic(h))return 0;
  if(!menu&&!edit){
   if(animAt){boardDirty=true;if(now()-animAt>=animMs)animAt=0;}
   if(fxSq>=0){boardDirty=true;if(!effects()||now()-fxAt>=520)fxSq=-1;}
   if(effects()||boardDirty)InvalidateRect(h,nullptr,FALSE);
  }return 0;
 }
 case WM_TIMER:tick();if(w==2)localPoll();if(pacedOn&&now()>=pacedAt){pacedOn=false;Answer x=std::move(paced);accept(std::move(x));}if(w==1&&(menu==7||menu==8)&&tourFxAt&&now()-tourFxAt<1300)paint(); // a short result or finish animation
  if(w==1&&menu==8&&now()-specFadeAt<650)paint();if(w==2){discovery.pulse();if(menu==8){static long long last=0;if(now()-last>220){last=now();paint();}}
  {static bool shown=false;bool on=now()-openErrorAt<4000;if(on!=shown){shown=on;paint();}} // the refused-file notice comes and goes on time
  {static bool shown=false;bool on=forcedAt&&now()-forcedAt<3200;if(on!=shown){shown=on;paint();}} // and the forced-promotion notice
  chatter();if(animAt&&now()-animAt>=animMs){animAt=0;repaintBoard();}awake=!IsIconic(h)&&!menu&&!edit&&(effects()||(animMs&&animAt&&now()-animAt<animMs+100));
  if(stamp&&activeTime&&mode!=2&&!st.end&&!menu&&!edit)paint();
 }return 0;
 case WM_CLOSE:if(tourAtRisk()){if(menu==8)spectatorExit();confirmFor=4;paint();return 0;}DestroyWindow(h);return 0; // an unsaved, unfinished tournament asks first
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
#ifdef PROBE_BUILD
#include "exercise.h"
#include "generate.h"
#endif
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int show){
 auto launchTick=chrono::steady_clock::now();
 SetDllDirectoryW(L"");SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32); // later loads come from System32 only; imports already do (--dependent-load-flag)
 auto dpi=(BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT))GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext");
 if(!dpi||!dpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))SetProcessDPIAware();SetDllDirectoryW(L"");wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);*wcsrchr(path,L'\\')=0;SetCurrentDirectoryW(path);
 G::GdiplusStartupInput input;ULONG_PTR token;G::GdiplusStartup(&token,&input,nullptr);int result=0;
 try{
  readText();readMore();readThird();readFourth();for(auto&row:additions)extras.push_back(split(row,'|'));initSpeech();defaultBindings();loadSettings();
  #ifdef PROBE_BUILD
  W cmd(args);while(!cmd.empty()&&iswspace(cmd.back()))cmd.pop_back();
  if(cmd==L"--role-fixture")result=roleProbe();else if(cmd==L"--trip")result=crashProbe();else if(cmd==L"--test"||W(GetCommandLineW()).find(L" --test")!=W::npos)result=tests();
  else if(cmd==L"--generate")result=generate();
  else
  #endif
  {
   portrait=make_unique<G::Bitmap>(L"Kralle.png");require(portrait->GetLastStatus()==G::Ok);
   // Two bounded, independent CPU tasks. Neither touches a live engine or a window.
   exception_ptr bakeFailure;
   thread furnace([&]{try{bakeEye();}catch(...){bakeFailure=current_exception();}});
   try{buildLava();}catch(...){furnace.join();throw;}
   furnace.join();if(bakeFailure)rethrow_exception(bakeFailure);
   WNDCLASSW wc{};wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));wc.lpfnWndProc=proc;wc.hInstance=instance;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"GraceVelKralle";wc.style=CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;RegisterClassW(&wc);
   RECT rect;SystemParametersInfoW(SPI_GETWORKAREA,0,&rect,0);
   int width=min(1350L,rect.right-rect.left),height=min(898L,rect.bottom-rect.top);
   win=CreateWindowW(wc.lpszClassName,L"Kralle   /   GraceVel",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,rect.left+(rect.right-rect.left-width)/2,rect.top+(rect.bottom-rect.top-height)/2,width,height,nullptr,nullptr,instance,nullptr);require(win);
 // The window and Explorer use the same embedded identity.
   audioBus.start();worker.wnd=win;worker.t=thread([]{worker.run();});reset(0,0);say(0,true);DragAcceptFiles(win,TRUE);pads.start(win);
   ShowWindow(win,show);UpdateWindow(win);
   #ifdef PROBE_BUILD
   firstFrameMs=chrono::duration<double,milli>(chrono::steady_clock::now()-launchTick).count();
   #endif
   pacer=thread(pace);SetTimer(win,1,24,nullptr);SetTimer(win,2,100,nullptr);
   #ifdef PROBE_BUILD
   if(cmd==L"--exercise"||W(GetCommandLineW()).find(L" --exercise")!=W::npos){result=exercise();DestroyWindow(win);}else
   #endif
   {MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}}
  }
 }catch(...){result=2;}
 grids.clear();linkShutdown();recoveryClose(); // listening sockets closed, temporary key deleted, codes forgotten
 pulseStop=true;if(pacer.joinable())pacer.join();pads.close();worker.shutdown();audioBus.close();surface.release();scaled.clear();chassis.reset();for(auto&im:aperture)im.reset();for(auto&im:housing)im.reset();for(auto&im:stone)im.reset();lavaArt.reset();cardArt.reset();pieceCache.clear();fontCache.clear();portrait.reset();G::GdiplusShutdown(token);return result;
}
