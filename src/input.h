#pragma once
// Keyboard, mouse and controller bindings. Preferences stay in memory unless the player presses "Save settings to file".
// Controllers: XInput is loaded at run time (xinput1_4 or xinput9_1_0, both part of Windows), so nothing new ships.
enum{K_FLIP,K_SOUND,K_NEW,K_ANALYSIS,K_TWO,K_KRALLE,K_SETTINGS,K_BACK,K_FORWARD,K_FIRST,K_LAST,K_THREATS,K_HINT,K_FULL,K_CANCEL,K_SELECT,K_CLEAR,K_COUNT};
int keyDef[K_COUNT][2]={{'F',0},{'M',0},{'R',0},{'A',0},{'L',0},{'K',0},{'S',0},{VK_PRIOR,VK_LEFT},{VK_NEXT,VK_RIGHT},{VK_HOME,0},{VK_END,0},{'T',0},{'H',0},{VK_F11,0},{VK_ESCAPE,0},{VK_RETURN,VK_SPACE},{'C',VK_DELETE}};
int keys[K_COUNT][2];
enum{P_SELECT,P_CANCEL,P_HAND,P_FLIP,P_BACK,P_FORWARD,P_ANALYSIS,P_HINT,P_SETTINGS,P_PANEL,P_COUNT};
// Button codes: 5 A, 6 B, 7 X, 8 Y, 9 LB, 10 RB, 11 LT, 12 RT, 13 Start, 14 Back/View, 15 LS, 16 RS
int padDef[P_COUNT]={5,6,7,8,9,10,11,12,13,14};int padMap[P_COUNT];
int padDelay=190,padRate=55,padDead=24; // ms, ms, percent of the stick range
bool rumbleOn=true;
int capturing=-1; // a binding cell waiting for a key or button: k*2+slot for keys, 100+action for the controller
int conflictWith=-1;
void defaultBindings(){memcpy(keys,keyDef,sizeof keys);memcpy(padMap,padDef,sizeof padMap);}
W keyName(int k){
 if(!k)return L"—";
 switch(k){case VK_PRIOR:return L"PgUp";case VK_NEXT:return L"PgDn";case VK_LEFT:return L"←";case VK_RIGHT:return L"→";case VK_UP:return L"↑";case VK_DOWN:return L"↓";
  case VK_HOME:return L"Home";case VK_END:return L"End";case VK_ESCAPE:return L"Esc";case VK_RETURN:return L"Enter";case VK_SPACE:return L"Space";case VK_TAB:return L"Tab";case VK_BACK:return L"⌫";case VK_DELETE:return L"Del";case VK_INSERT:return L"Ins";}
 if(k>=VK_F1&&k<=VK_F24)return L"F"+to_wstring(k-VK_F1+1);
 if((k>='0'&&k<='9')||(k>='A'&&k<='Z'))return W(1,wchar_t(k));
 wchar_t b[32];UINT sc=MapVirtualKeyW(k,0);if(sc&&GetKeyNameTextW(LONG(sc<<16),b,32)>0)return b;return L"#"+to_wstring(k);
}
W padName(int c){static const wchar_t* n[]={L"",L"↑",L"↓",L"←",L"→",L"A",L"B",L"X",L"Y",L"LB",L"RB",L"LT",L"RT",L"Start",L"View",L"LS",L"RS"};return c>=0&&c<17?n[c]:L"—";}
int keyAction(int k){for(int a=0;a<K_COUNT;a++)if(keys[a][0]==k||keys[a][1]==k)return a;return -1;}
// Returns the action that already uses the key (a conflict) or -1 after binding it.
int bindKey(int action,int slot,int k){
 for(int a=0;a<K_COUNT;a++)for(int s:{0,1})if(keys[a][s]==k&&!(a==action&&s==slot))return a;
 keys[action][slot]=k;return -1;
}
int bindPad(int action,int c){for(int a=0;a<P_COUNT;a++)if(padMap[a]==c&&a!=action)return a;padMap[action]=c;return -1;}

// ---------- controllers ----------
struct XPad{WORD buttons;BYTE lt,rt;SHORT lx,ly,rx,ry;};struct XState{DWORD packet;XPad pad;};struct XVibe{WORD left,right;};
typedef DWORD(WINAPI*XGetFn)(DWORD,XState*);typedef DWORD(WINAPI*XSetFn)(DWORD,XVibe*);
constexpr UINT PadMsg=WM_APP+21;
struct Pads{
 HMODULE dll=nullptr;XGetFn get=nullptr;XSetFn set=nullptr;thread t;atomic<bool> stop{false};
 atomic<bool> on[4]{};atomic<long long> rumbleEnd[4]{};atomic<int> rumbleLevel[4]{};
 atomic<int> polls{0};atomic<long long> pollSpanUs{0},pollMaxUs{0};bool fast=false; // fast: tests force the connected cadence
 static long long us(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return c.QuadPart*1000000/f.QuadPart;}
 void start(HWND w){
  dll=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!dll)dll=LoadLibraryExW(L"xinput9_1_0.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dll)return;get=(XGetFn)GetProcAddress(dll,"XInputGetState");set=(XSetFn)GetProcAddress(dll,"XInputSetState");if(!get)return;
  t=thread([this,w]{
   HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
   WORD prev[4]{};int dir[4]{};long long nextRep[4]{},lastScan[4]{},lastPoll=0;bool trig[4][2]{};
   while(!stop){
    long long t0=us();bool any=false;
    for(int p=0;p<4;p++){
     if(!on[p]&&!fast&&t0-lastScan[p]<1000000)continue; // empty slots are checked once a second (hot-plug)
     lastScan[p]=t0;XState s{};DWORD r=get(p,&s);bool now_on=r==ERROR_SUCCESS;
     if(now_on!=on[p]){on[p]=now_on;PostMessageW(w,PadMsg,p,now_on?17:18);prev[p]=0;dir[p]=0;}
     if(!now_on)continue;any=true;
     auto post=[&](int code){PostMessageW(w,PadMsg,p,code|(LPARAM(us()&0x3fffffff)<<8));};
     WORD b=s.pad.buttons;
     static const WORD bits[]={0x1000,0x2000,0x4000,0x8000,0x0100,0x0200,0,0,0x0010,0x0020,0x0040,0x0080};
     for(int k=0;k<12;k++)if(bits[k]&&(b&bits[k])&&!(prev[p]&bits[k]))post(5+k);
     for(int k=0;k<2;k++){bool d=(k?s.pad.rt:s.pad.lt)>90;if(d&&!trig[p][k])post(11+k);trig[p][k]=d;}
     int dz=int(32767*padDead/100),d=0; // d-pad first, then the left stick past the dead zone
     if(b&1)d=1;else if(b&2)d=2;else if(b&4)d=3;else if(b&8)d=4;
     else if(abs(s.pad.lx)>dz||abs(s.pad.ly)>dz){if(abs(s.pad.lx)>abs(s.pad.ly))d=s.pad.lx>0?4:3;else d=s.pad.ly>0?1:2;}
     if(d&&d!=dir[p]){post(d);nextRep[p]=t0+padDelay*1000LL;}
     else if(d&&t0>=nextRep[p]){post(d);nextRep[p]=t0+padRate*1000LL;}
     dir[p]=d;prev[p]=b;
     long long end=rumbleEnd[p];if(set&&end){XVibe v{};if(rumbleOn&&us()<end)v.left=v.right=WORD(rumbleLevel[p]);else rumbleEnd[p]=0;set(p,&v);}
    }
    long long t1=us();if(lastPoll){polls++;long long gap=t1-lastPoll;pollSpanUs+=gap;if(gap>pollMaxUs)pollMaxUs=gap;}lastPoll=t1;
    LARGE_INTEGER due;due.QuadPart=-(any||fast?40000:250000); // 4 ms (250 Hz) with a controller, 25 ms otherwise
    if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer,100);else Sleep(any?4:25);
   }
   if(set)for(int p=0;p<4;p++)if(on[p]){XVibe v{};set(p,&v);}
   if(timer)CloseHandle(timer);
  });
 }
 void rumble(int p,float level,int ms){if(!rumbleOn||!set)return;for(int i=0;i<4;i++)if(on[i]&&(p<0||p==i)){rumbleLevel[i]=int(65535*clamp(level,0.f,1.f));rumbleEnd[i]=us()+ms*1000LL;}}
 int count(){int c=0;for(auto&o:on)c+=o;return c;}
 void close(){stop=true;if(t.joinable())t.join();if(dll)FreeLibrary(dll);dll=nullptr;}
} pads;
int padSq[4]={-1,-1,-1,-1};bool panelFocus=false; // per-controller board cursor; panelFocus: the pad moves between buttons
long long padLagSum=0;int padLagN=0,padLagMax=0; // software: poll → message handled, microseconds
// Spatial focus: the nearest button in the pressed direction.
int spatial(int from,int dir){
 if(hits.empty())return -1;auto it=find_if(hits.begin(),hits.end(),[&](auto&h){return h.id==from;});
 if(it==hits.end())return hits.front().id;
 float cx=it->x+it->w/2,cy=it->y+it->h/2;int best=-1;float score=1e9;
 for(auto&h:hits){if(h.id==from)continue;float dx=h.x+h.w/2-cx,dy=h.y+h.h/2-cy;
  float along=dir==1?-dy:dir==2?dy:dir==3?-dx:dx,side=dir<=2?fabsf(dx):fabsf(dy);
  if(along<=4)continue;float s=along+side*2.2f;if(s<score){score=s;best=h.id;}}
 return best<0?from:best;
}
// Fullscreen: a borderless window over the whole monitor; the same key restores it.
WINDOWPLACEMENT placed{sizeof(WINDOWPLACEMENT)};bool fullscreen=false;
void toggleFull(){
 DWORD style=GetWindowLongW(win,GWL_STYLE);
 if(!fullscreen){MONITORINFO mi{sizeof mi};if(GetWindowPlacement(win,&placed)&&GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY),&mi)){
   SetWindowLongW(win,GWL_STYLE,style&~WS_OVERLAPPEDWINDOW);auto r=mi.rcMonitor;
   SetWindowPos(win,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOOWNERZORDER|SWP_FRAMECHANGED);fullscreen=true;}}
 else{SetWindowLongW(win,GWL_STYLE,style|WS_OVERLAPPEDWINDOW);SetWindowPlacement(win,&placed);
  SetWindowPos(win,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);fullscreen=false;}
 paint();
}
// Settings file: written only when the player asks; read back if it exists.
const wchar_t* settingsFile=L"Kralle-settings.txt";
// A second instance may read the shared preferences but cannot overwrite a newer edit.
ULONGLONG prefStamp(){
 WIN32_FILE_ATTRIBUTE_DATA a{};if(!GetFileAttributesExW(settingsFile,GetFileExInfoStandard,&a))return 0;
 return (ULONGLONG(a.ftLastWriteTime.dwHighDateTime)<<32)|a.ftLastWriteTime.dwLowDateTime;
}
ULONGLONG readStamp=0;
bool saveSettings(){
 ostringstream f;
 f<<"kralle-settings 1\n";for(int a=0;a<K_COUNT;a++)f<<"key "<<a<<" "<<keys[a][0]<<" "<<keys[a][1]<<"\n";
 for(int a=0;a<P_COUNT;a++)f<<"pad "<<a<<" "<<padMap[a]<<"\n";
 f<<"motion "<<animMs<<" "<<reduced<<"\n";f<<"stick "<<padDelay<<" "<<padRate<<" "<<padDead<<" "<<rumbleOn<<"\n";f<<"arrows "<<arrowPct[0]<<" "<<arrowPct[1]<<" "<<arrowPct[2]<<" "<<arrowPct[3]<<"\n";HANDLE h=CreateFileW((W(settingsFile)+L".kralle-lease").c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 bool ok=readStamp==prefStamp()&&commitFile(W(settingsFile),f.str(),true);
 if(ok)readStamp=prefStamp();CloseHandle(h);return ok;
}
void loadSettings(){
 readStamp=prefStamp();
 ifstream f{std::filesystem::path(settingsFile)};S w;if(!(f>>w)||w!="kralle-settings")return;int v;f>>v;
 while(f>>w){int a,b,c,d;
  if(w=="key"&&f>>a>>b>>c&&a>=0&&a<K_COUNT&&b>=0&&b<256&&c>=0&&c<256){keys[a][0]=b;keys[a][1]=c;}
  else if(w=="pad"&&f>>a>>b&&a>=0&&a<P_COUNT&&b>=1&&b<=16)padMap[a]=b;
  else if(w=="motion"&&f>>a>>b){if(a==0||a==50||a==100||a==180)animMs=a;reduced=b!=0;}
  else if(w=="stick"&&f>>a>>b>>c>>d){padDelay=clamp(a,80,600);padRate=clamp(b,25,250);padDead=clamp(c,8,60);rumbleOn=d!=0;}
  else if(w=="arrows"&&f>>a>>b>>c>>d){int v4[]={a,b,c,d};for(int k=0;k<4;k++)arrowPct[k]=clamp(v4[k],10,100);}
  else break;}
}
