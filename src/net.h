#pragma once
// Kralle Link: play across computers on a network the players already trust. No GraceVel server, no
// internet, no accounts. The organizer's computer hosts with the same executable; every computer draws its own game.
// Only moves, clocks, results and the public tournament view travel, never video.
//
// Security, using only Windows facilities (Winsock, Schannel, CNG):
//  * Everything is TLS (1.3 where Windows offers it, otherwise TLS 1.2 only). There is no plaintext mode.
//  * Each hosting session makes a fresh ECDSA P-256 key and a self-signed certificate that lives only in memory. The key
//    sits in the user's CNG key store only while hosting (Schannel needs it there) and is deleted when hosting stops;
//    leftovers from a crash are removed the next time hosting starts. Nothing is added to any certificate store.
//  * An invitation carries 128 bits of that certificate's SHA-256 fingerprint and a 128-bit random secret for one role
//    (player, spectator, scorekeeper). The client refuses any host whose certificate does not match, so a fake host
//    found by discovery or typed by mistake fails before the secret is sent. The secret is checked in constant time.
//  * Invitations expire, "New codes" revokes them, a removed computer's reconnection token dies with it.
//  * The host decides everything that matters: identities, roles, turn, legality (its own rules engine), clocks,
//    draws, results, tournament entries. Clients send requests; the host answers with state.
//  * Bounded frames (64 KB), buffers, queues and connection counts; per-address limits on failed invitations;
//    message rate limits; peers outside private, link-local and loopback ranges are refused unless the organizer
//    allows a trusted VPN.
//  * Nothing here starts until Host or Join is pressed. No firewall rule, UPnP or system setting is ever changed.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#define SECURITY_WIN32
#include <sspi.h>
#include <subauth.h>
#define SCHANNEL_USE_BLACKLISTS
#include <schannel.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include <bcrypt.h>
#include <set>
constexpr int LINK_VERSION=1,MAXFRAME=65536,MAXCONN=160,LINK_PORT=47100;
constexpr UINT NetMsg=WM_APP+40;

namespace kl{
S rnd(int n){S s(n,0);if(BCryptGenRandom(nullptr,(PUCHAR)s.data(),(ULONG)n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)throw runtime_error("CNG");return s;}
S sha256(const void*p,size_t n){S h(32,0);BCRYPT_ALG_HANDLE a=nullptr;BCRYPT_HASH_HANDLE x=nullptr;
 if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0){if(BCryptCreateHash(a,&x,nullptr,0,nullptr,0,0)==0){BCryptHashData(x,(PUCHAR)p,(ULONG)n,0);BCryptFinishHash(x,(PUCHAR)h.data(),32,0);BCryptDestroyHash(x);}BCryptCloseAlgorithmProvider(a,0);}return h;}
const char*B32="0123456789ABCDEFGHJKMNPQRSTVWXYZ";
S b32(const S&b){S o;int bits=0;unsigned v=0;for(unsigned char c:b){v=(v<<8)|c;bits+=8;while(bits>=5){o+=B32[(v>>(bits-5))&31];bits-=5;}}if(bits)o+=B32[(v<<(5-bits))&31];return o;}
bool unb32(const S&t,S&out,size_t want){out.clear();int bits=0,v=0;
 for(char c:t){if(c=='-'||c==' ')continue;c=(char)toupper((unsigned char)c);if(c=='O')c='0';if(c=='I'||c=='L')c='1';const char*p=strchr(B32,c);if(!p||!c)return false;
  v=((v<<5)|int(p-B32))&0xffff;bits+=5;if(bits>=8){out+=char((v>>(bits-8))&255);bits-=8;}if(out.size()>want)return false;}
 return out.size()==want&&bits<5&&(!bits||!(v&((1<<bits)-1)));}
bool same(const S&a,const S&b){if(a.size()!=b.size())return false;unsigned char d=0;for(size_t i=0;i<a.size();i++)d|=(unsigned char)(a[i]^b[i]);return d==0;}
S hex(const S&b){static const char*h="0123456789abcdef";S o;for(unsigned char c:b){o+=h[c>>4];o+=h[c&15];}return o;}
S group(const S&s){S o;for(size_t i=0;i<s.size();i++){if(i&&i%5==0)o+='-';o+=s[i];}return o;}
bool num(const S&s,long long lo,long long hi,long long&v){if(s.empty()||s.size()>19)return false;size_t i=s[0]=='-'?1:0;if(i==s.size())return false;for(size_t k=i;k<s.size();k++)if(!isdigit((unsigned char)s[k]))return false;v=atoll(s.c_str());return v>=lo&&v<=hi;}
S frame(const S&m){S h(4,0);uint32_t n=(uint32_t)m.size();h[0]=char(n>>24);h[1]=char(n>>16);h[2]=char(n>>8);h[3]=char(n);return h+m;}
int take(S&buf,S&msg){if(buf.size()<4)return 0;uint32_t n=(uint32_t((unsigned char)buf[0])<<24)|(uint32_t((unsigned char)buf[1])<<16)|(uint32_t((unsigned char)buf[2])<<8)|uint32_t((unsigned char)buf[3]);
 if(n>MAXFRAME)return -1;if(buf.size()<4+size_t(n))return 0;msg=buf.substr(4,n);buf.erase(0,4+n);return 1;}
// The first line of a message is a command and at most 16 short words; anything after the first newline is a body.
bool words(const S&m,VS&w,S&body){w.clear();size_t nl=m.find('\n');S head=m.substr(0,nl);body=nl==S::npos?S():m.substr(nl+1);if(head.size()>2048)return false;
 for(char c:head)if((unsigned char)c<32||(unsigned char)c>126)return false;w=split(head);if(w.empty()||w.size()>40)return false;for(auto&x:w)if(x.size()>256)return false;return true;}
bool localPeer(const sockaddr_storage&a,bool vpn){
 if(vpn)return true;
 if(a.ss_family==AF_INET){auto b=(const unsigned char*)&((const sockaddr_in&)a).sin_addr;
  return b[0]==10||b[0]==127||(b[0]==172&&(b[1]&0xf0)==16)||(b[0]==192&&b[1]==168)||(b[0]==169&&b[1]==254);}
 if(a.ss_family==AF_INET6){auto&s=((const sockaddr_in6&)a).sin6_addr;const unsigned char*b=s.s6_addr;
  bool mapped=true;for(int i=0;i<10;i++)mapped&=b[i]==0;mapped&=b[10]==0xff&&b[11]==0xff;
  if(mapped){sockaddr_storage v4{};auto&x=(sockaddr_in&)v4;x.sin_family=AF_INET;memcpy(&x.sin_addr,b+12,4);return localPeer(v4,false);}
  bool loop=true;for(int i=0;i<15;i++)loop&=b[i]==0;loop&=b[15]==1;return loop||(b[0]==0xfe&&(b[1]&0xc0)==0x80)||((b[0]&0xfe)==0xfc);}
 return false;}
S peerKey(const sockaddr_storage&a){char t[64]={};if(a.ss_family==AF_INET)inet_ntop(AF_INET,&((sockaddr_in&)a).sin_addr,t,64);else inet_ntop(AF_INET6,&((sockaddr_in6&)a).sin6_addr,t,64);return t;}
vector<S> localAddresses(){ // private IPv4 addresses of adapters that are up, for the invitation text
 vector<S> v;ULONG len=16384;vector<char> buf(len);auto p=(IP_ADAPTER_ADDRESSES*)buf.data();
 if(GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER,nullptr,p,&len)==ERROR_BUFFER_OVERFLOW){buf.resize(len);p=(IP_ADAPTER_ADDRESSES*)buf.data();if(GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER,nullptr,p,&len))return v;}
 for(auto a=p;a;a=a->Next){if(a->OperStatus!=IfOperStatusUp||a->IfType==IF_TYPE_SOFTWARE_LOOPBACK)continue;
  for(auto u=a->FirstUnicastAddress;u;u=u->Next){sockaddr_storage s{};memcpy(&s,u->Address.lpSockaddr,min<int>(u->Address.iSockaddrLength,sizeof s));if(localPeer(s,false)){S k=peerKey(s);if(k.rfind("127.",0)&&find(v.begin(),v.end(),k)==v.end())v.push_back(k);}}}
 return v;}
// ---------- TLS over one socket ----------
struct Tls{
 CredHandle*cred=nullptr;CtxtHandle ctx{};bool has=false,server=false,open=false,dead=false;S in,plain,out,pinned;SecPkgContext_StreamSizes sz{};
 ~Tls(){if(has)DeleteSecurityContext(&ctx);}
 void handshake(){
  for(int guard=0;guard<16&&!dead;guard++){
   SecBuffer ib[2]={{(ULONG)in.size(),SECBUFFER_TOKEN,in.data()},{0,SECBUFFER_EMPTY,nullptr}};SecBufferDesc id{SECBUFFER_VERSION,2,ib};
   SecBuffer ob[2]={{0,SECBUFFER_TOKEN,nullptr},{0,SECBUFFER_ALERT,nullptr}};SecBufferDesc od{SECBUFFER_VERSION,2,ob};ULONG attr=0;SECURITY_STATUS r;
   if(server){if(in.empty())return;r=AcceptSecurityContext(cred,has?&ctx:nullptr,&id,ASC_REQ_SEQUENCE_DETECT|ASC_REQ_REPLAY_DETECT|ASC_REQ_CONFIDENTIALITY|ASC_REQ_EXTENDED_ERROR|ASC_REQ_ALLOCATE_MEMORY|ASC_REQ_STREAM,0,&ctx,&od,&attr,nullptr);}
   else{if(has&&in.empty())return;r=InitializeSecurityContextW(cred,has?&ctx:nullptr,(SEC_WCHAR*)L"kralle-link",ISC_REQ_SEQUENCE_DETECT|ISC_REQ_REPLAY_DETECT|ISC_REQ_CONFIDENTIALITY|ISC_REQ_EXTENDED_ERROR|ISC_REQ_ALLOCATE_MEMORY|ISC_REQ_STREAM|ISC_REQ_MANUAL_CRED_VALIDATION,0,0,has?&id:nullptr,0,&ctx,&od,&attr,nullptr);}
   if(r==SEC_E_INCOMPLETE_MESSAGE)return;
   if(!has&&(r==SEC_E_OK||r==SEC_I_CONTINUE_NEEDED))has=true;
   for(auto&b:ob)if(b.pvBuffer){if(b.BufferType==SECBUFFER_TOKEN&&b.cbBuffer)out.append((char*)b.pvBuffer,b.cbBuffer);FreeContextBuffer(b.pvBuffer);}
   if(r!=SEC_E_OK&&r!=SEC_I_CONTINUE_NEEDED){dead=true;return;}
   if(ib[1].BufferType==SECBUFFER_EXTRA&&ib[1].cbBuffer)in=in.substr(in.size()-ib[1].cbBuffer);else in.clear();
   if(r==SEC_E_OK){
    if(protocol()==L"?"){dead=true;return;}
    if(!server){S next=peerFingerprint();if(next.size()!=32||next==S(32,0)||(!pinned.empty()&&!same(next,pinned))){dead=true;return;}pinned=next;}
    open=true;if(QueryContextAttributesW(&ctx,SECPKG_ATTR_STREAM_SIZES,&sz)!=SEC_E_OK)dead=true;return;}
   if(in.empty())return;}
 }
 void decrypt(){
  while(open&&!dead&&!in.empty()){
   if(plain.size()>4*MAXFRAME-20000)return; // the reader takes its frames first; the rest waits, the hard limit below still holds
   SecBuffer b[4]={{(ULONG)in.size(),SECBUFFER_DATA,in.data()},{0,SECBUFFER_EMPTY,nullptr},{0,SECBUFFER_EMPTY,nullptr},{0,SECBUFFER_EMPTY,nullptr}};SecBufferDesc d{SECBUFFER_VERSION,4,b};
   SECURITY_STATUS r=DecryptMessage(&ctx,&d,0,nullptr);
   if(r==SEC_E_INCOMPLETE_MESSAGE)return;
   if(r!=SEC_E_OK&&r!=SEC_I_RENEGOTIATE&&r!=SEC_I_CONTEXT_EXPIRED){dead=true;return;}
   S extra;for(auto&x:b){if(x.BufferType==SECBUFFER_DATA&&x.cbBuffer)plain.append((char*)x.pvBuffer,x.cbBuffer);if(x.BufferType==SECBUFFER_EXTRA&&x.cbBuffer)extra.assign((char*)x.pvBuffer,x.cbBuffer);}
   in=extra;if(plain.size()>4*MAXFRAME){dead=true;return;}
   if(r==SEC_I_CONTEXT_EXPIRED){dead=true;return;}
   if(r==SEC_I_RENEGOTIATE){if(server){dead=true;return;}open=false;handshake();} // TLS 1.3 session ticket for the client
  }
 }
 bool send(const S&p){
  if(!open||dead)return false;size_t off=0;
  while(off<p.size()){size_t n=min<size_t>(p.size()-off,sz.cbMaximumMessage);S buf(sz.cbHeader+n+sz.cbTrailer,0);memcpy(&buf[sz.cbHeader],p.data()+off,n);
   SecBuffer b[4]={{sz.cbHeader,SECBUFFER_STREAM_HEADER,buf.data()},{(ULONG)n,SECBUFFER_DATA,buf.data()+sz.cbHeader},{sz.cbTrailer,SECBUFFER_STREAM_TRAILER,buf.data()+sz.cbHeader+n},{0,SECBUFFER_EMPTY,nullptr}};
   SecBufferDesc d{SECBUFFER_VERSION,4,b};if(EncryptMessage(&ctx,0,&d,0)!=SEC_E_OK){dead=true;return false;}
   out.append(buf.data(),b[0].cbBuffer+b[1].cbBuffer+b[2].cbBuffer);off+=n;}
  return true;}
 S peerFingerprint(){PCCERT_CONTEXT c=nullptr;if(QueryContextAttributesW(&ctx,SECPKG_ATTR_REMOTE_CERT_CONTEXT,&c)!=SEC_E_OK||!c)return S();S f=sha256(c->pbCertEncoded,c->cbCertEncoded);CertFreeCertificateContext(c);return f;}
 W protocol(){SecPkgContext_ConnectionInfo ci{};if(QueryContextAttributesW(&ctx,SECPKG_ATTR_CONNECTION_INFO,&ci)!=SEC_E_OK)return L"?";return ci.dwProtocol&(SP_PROT_TLS1_3_CLIENT|SP_PROT_TLS1_3_SERVER)?L"TLS 1.3":ci.dwProtocol&(SP_PROT_TLS1_2_CLIENT|SP_PROT_TLS1_2_SERVER)?L"TLS 1.2":L"?";}
};
bool credentials(CredHandle&h,bool server,PCCERT_CONTEXT cert){
 TLS_PARAMETERS tp{};tp.grbitDisabledProtocols=SP_PROT_SSL2|SP_PROT_SSL3|SP_PROT_TLS1_0|SP_PROT_TLS1_1|SP_PROT_PCT1|SP_PROT_DTLS1_X;
 SCH_CREDENTIALS sc{};sc.dwVersion=SCH_CREDENTIALS_VERSION;sc.cTlsParameters=1;sc.pTlsParameters=&tp;
 sc.dwFlags=SCH_USE_STRONG_CRYPTO|(server?0:SCH_CRED_MANUAL_CRED_VALIDATION|SCH_CRED_NO_DEFAULT_CREDS);if(server){sc.cCreds=1;sc.paCred=&cert;}
 TimeStamp ts;if(AcquireCredentialsHandleW(nullptr,(LPWSTR)UNISP_NAME_W,server?SECPKG_CRED_INBOUND:SECPKG_CRED_OUTBOUND,nullptr,&sc,nullptr,nullptr,&h,&ts)==SEC_E_OK)return true;
 SCHANNEL_CRED old{};old.dwVersion=SCHANNEL_CRED_VERSION;old.grbitEnabledProtocols=server?SP_PROT_TLS1_2_SERVER:SP_PROT_TLS1_2_CLIENT; // older Windows: TLS 1.2 only
 old.dwFlags=SCH_USE_STRONG_CRYPTO|(server?0:SCH_CRED_MANUAL_CRED_VALIDATION|SCH_CRED_NO_DEFAULT_CREDS);if(server){old.cCreds=1;old.paCred=&cert;}
 return AcquireCredentialsHandleW(nullptr,(LPWSTR)UNISP_NAME_W,server?SECPKG_CRED_INBOUND:SECPKG_CRED_OUTBOUND,nullptr,&old,nullptr,nullptr,&h,&ts)==SEC_E_OK;
}
// ---------- the host's temporary identity ----------
struct Identity{
 NCRYPT_PROV_HANDLE prov=0;NCRYPT_KEY_HANDLE key=0;PCCERT_CONTEXT cert=nullptr;S fp;static inline W own;
 static bool alive(DWORD pid){HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!h)return GetLastError()==ERROR_ACCESS_DENIED;DWORD code=0;bool on=GetExitCodeProcess(h,&code)&&code==STILL_ACTIVE;CloseHandle(h);return on;}
 static void sweep(NCRYPT_PROV_HANDLE p){ // keys left behind by a crash while hosting; a Kralle that is still running keeps its own
  NCryptKeyName*k=nullptr;PVOID state=nullptr;vector<W> stale;
  while(NCryptEnumKeys(p,nullptr,&k,&state,0)==ERROR_SUCCESS){if(k){W n=k->pszName;if(n.rfind(L"Kralle-Link-",0)==0){DWORD pid=wcstoul(n.c_str()+12,nullptr,10);if(!pid||!alive(pid)||(pid==GetCurrentProcessId()&&n!=own))stale.push_back(n);}}if(k)NCryptFreeBuffer(k);k=nullptr;}
  if(state)NCryptFreeBuffer(state);
  for(auto&n:stale){NCRYPT_KEY_HANDLE h=0;if(NCryptOpenKey(p,&h,n.c_str(),0,0)==ERROR_SUCCESS)NCryptDeleteKey(h,0);}}
 bool make(){
  if(NCryptOpenStorageProvider(&prov,MS_KEY_STORAGE_PROVIDER,0)!=ERROR_SUCCESS)return false;sweep(prov);
  W name=L"Kralle-Link-"+to_wstring(GetCurrentProcessId())+L"-"+wide(hex(rnd(12)));own=name; // the running process owns it: another Kralle hosting on this computer keeps its key
  if(NCryptCreatePersistedKey(prov,&key,NCRYPT_ECDSA_P256_ALGORITHM,name.c_str(),0,0)!=ERROR_SUCCESS)return false;
  if(NCryptFinalizeKey(key,0)!=ERROR_SUCCESS)return false;
  BYTE nameBuf[256];DWORD nl=sizeof nameBuf;if(!CertStrToNameW(X509_ASN_ENCODING,L"CN=Kralle Link",CERT_X500_NAME_STR,nullptr,nameBuf,&nl,nullptr))return false;
  CERT_NAME_BLOB subject{nl,nameBuf};CRYPT_KEY_PROV_INFO kpi{};kpi.pwszContainerName=(LPWSTR)name.c_str();kpi.pwszProvName=(LPWSTR)MS_KEY_STORAGE_PROVIDER;
  CRYPT_ALGORITHM_IDENTIFIER alg{};alg.pszObjId=(LPSTR)szOID_ECDSA_SHA256;
  SYSTEMTIME a,b;FILETIME f;GetSystemTimeAsFileTime(&f);ULARGE_INTEGER u{{f.dwLowDateTime,f.dwHighDateTime}};
  auto at=[&](long long days,SYSTEMTIME&s){ULARGE_INTEGER v;v.QuadPart=u.QuadPart+days*864000000000LL;FILETIME t{v.LowPart,v.HighPart};FileTimeToSystemTime(&t,&s);};at(-1,a);at(3,b);
  cert=CertCreateSelfSignCertificate(key,&subject,0,&kpi,&alg,&a,&b,nullptr);if(!cert)return false;
  fp=sha256(cert->pbCertEncoded,cert->cbCertEncoded);return fp!=S(32,0);}
 void destroy(){if(cert)CertFreeCertificateContext(cert);cert=nullptr;if(key)NCryptDeleteKey(key,0);key=0;own.clear();if(prov)NCryptFreeObject(prov);prov=0;fp.clear();}
};
bool wsaUp=false;bool wsa(){if(!wsaUp){WSADATA d;wsaUp=WSAStartup(MAKEWORD(2,2),&d)==0;}return wsaUp;}
// Events for the window: the network threads never touch game or tournament state.
struct Event{int kind=0;long long a=0,b=0,c=0;S text;};
mutex evLock;deque<Event> events;HWND evWnd=nullptr;
void emit(Event e){{lock_guard<mutex> l(evLock);if(events.size()>4096)events.pop_front();events.push_back(std::move(e));}if(evWnd)PostMessageW(evWnd,NetMsg,0,0);}
enum{E_STATUS,E_FRAME,E_HOSTRESULT,E_SUBMIT,E_DISPUTE,E_JOINED,E_LEFT,E_CONNS,E_REFUSED};
}
// ---------- the host's referee: one digital match ----------
struct NetMatch{
 int mid=-1,game=0,player[2]={-1,-1},client[2]={0,0},end=0,cause=0,offer=-1;S root;VS moves,keys;State st;bool friendly=false,started=false;
 long long ms[2]{},inc=0,period=0,turnAt=0;bool timed=false;int rev=0;
};
#include "recovery.h"
struct Mini {
 int game=0,ply=0,side=0,end=0;long long ms[2]{},at=0;bool run=false;S board,prom,hand;
};
map<int,Mini> localBoards,remoteBoards;mutex boardLock;
Mini miniOf(NetMatch&x){
 Mini v;v.game=x.game;v.ply=(int)x.moves.size();v.side=x.st.stm;v.end=x.end;v.at=now();v.run=x.timed&&v.ply&&!v.end;
 for(int i:{0,1})v.ms[i]=x.ms[i]-(v.run&&v.side==i?v.at-x.turnAt:0);
 v.board=x.st.board;for(bool b:x.st.promoted)v.prom+=b?'1':'0';v.hand=x.st.hand;
 return v;
}
S miniText(int i,const Mini&v){
 ostringstream s;s<<"BOARD "<<i<<" "<<v.game<<" "<<v.ply<<" "<<v.side<<" "<<v.end<<" "<<v.ms[0]<<" "<<v.ms[1]<<" "<<v.run<<"\n"<<v.board<<v.prom<<v.hand;return s.str();
}
struct Conn{
 bool grid=false;
 SOCKET s=INVALID_SOCKET;kl::Tls t;int id=0,role=-1,player=-1,watch=-1;bool authed=false,kill=false;S token,peer;W alias;
 long long born=0,lastIn=0,pingAt=0,pongAt=0;int rtt=-1;double bucket=200;long long bucketAt=0;int tourRev=-1;
 S part;size_t partAt=0;int partRev=-1,partN=0,partPol=0;long long snapAt=0,resyncAt=0; // a tournament larger than one frame goes out in parts, a few at a time
};
constexpr size_t TOUR_PART=65000,TOUR_MAX=8u<<20; // bytes per part, largest tournament text sent or accepted
// Incremental tournament updates: only the lines that changed, with a hash of the whole result. The receiver rebuilds the
// full text, checks the hash and parses it exactly as a full snapshot; anything that does not match asks for a full copy.
uint64_t fnv64(const S&s){uint64_t h=1469598103934665603ull;for(unsigned char c:s){h^=c;h*=1099511628211ull;}return h;}
S hex64(uint64_t v){char b[17];snprintf(b,17,"%016llx",(unsigned long long)v);return b;}
VS textLines(const S&s){VS v;size_t a=0;for(;;){size_t b=s.find('\n',a);if(b==S::npos){v.push_back(s.substr(a));break;}v.push_back(s.substr(a,b-a));a=b+1;}return v;}
S makeDelta(const S&a,const S&b){auto A=textLines(a),B=textLines(b);S d=to_string(B.size())+"\n";for(size_t i=0;i<B.size();i++)if(i>=A.size()||A[i]!=B[i])d+=to_string(i)+"\t"+B[i]+"\n";return d;}
bool applyDelta(const S&a,const S&d,S&out){auto A=textLines(a);size_t p=d.find('\n');long long n;if(p==S::npos||!kl::num(d.substr(0,p),1,400000,n))return false;A.resize((size_t)n);
 for(size_t q=p+1;q<d.size();){size_t e=d.find('\n',q);if(e==S::npos)e=d.size();S l=d.substr(q,e-q);q=e+1;if(l.empty())continue;size_t t=l.find('\t');long long i;
  if(t==S::npos||!kl::num(l.substr(0,t),0,n-1,i))return false;A[(size_t)i]=l.substr(t+1);}
 out.clear();for(size_t i=0;i<A.size();i++){if(i)out+='\n';out+=A[i];}return out.size()<=TOUR_MAX;}
 // bytes per part, largest tournament text sent or accepted
// One part of a large tournament: "TOURP rev policy index count". Parts arrive in order on one TLS stream; anything out of order starts over.
struct TourParts{S acc;long long rev=-1;int next=0;
 bool add(const VS&w,const S&body,S&out,long long&rev_,long long&pol){long long r,i,n;if(w.size()<5||!kl::num(w[1],0,1LL<<40,r)||!kl::num(w[2],0,2,pol)||!kl::num(w[3],0,255,i)||!kl::num(w[4],1,256,n)||i>=n)return false;
  if(i==0){acc.clear();rev=r;next=0;}if(r!=rev||i!=next||acc.size()+body.size()>TOUR_MAX){acc.clear();rev=-1;next=0;return false;}
  acc+=body;next++;if(i+1<n)return false;out.swap(acc);acc.clear();rev_=r;rev=-1;next=0;return true;}};
struct Ghost{int id,role,player,watch;W alias;long long until;}; // a computer that dropped out: its seat waits for it
struct LinkInfo{int id,role,player,rtt;W alias;W proto;}; // what the organizer sees about one connection
struct Host{
 thread th;mutex m;HANDLE wake=nullptr,netEv=nullptr;atomic<bool> stop{false},running{false};SOCKET ls[2]={INVALID_SOCKET,INVALID_SOCKET};int port=0;
 kl::Identity id;CredHandle cred{};bool credOk=false;S secret[3];long long expires=0;atomic<bool> vpn{false};int failure=0;
 vector<unique_ptr<Conn>> conns;map<S,Ghost> ghosts;int nextId=1;map<S,pair<int,long long>> fails;map<S,int> handshaking;
 atomic<long long> resyncs{0};deque<pair<int,S>> hist;map<int,S> deltaCache;int deltaFor=-1;atomic<long long> deltaFrames{0},deltaBytes{0},fullFrames{0},fullBytes{0}; // recent revisions, for TDELTA
 S snapshot;int snapRev=-1;deque<S> cmds;vector<LinkInfo> info;map<int,NetMatch> matches;Engines rules;int watchPolicy=0;
 // measurement (tests and the organizer's link panel)
 atomic<long long> framesIn{0},framesOut{0},refused{0};
 S fingerprint()const{return id.fp;}
 mutable mutex codeLock;
 S code(int role)const{lock_guard<mutex> l(codeLock);return kl::group(kl::b32(id.fp.substr(0,16)+secret[role]));}
 void newCodes(){lock_guard<mutex> l(codeLock);for(auto&s:secret)s=kl::rnd(16);expires=now()+12LL*3600*1000;}
 void post(const S&c){{lock_guard<mutex> l(m);if(cmds.size()<4096)cmds.push_back(c);}if(wake)SetEvent(wake);}
 bool localOnly=true;
 bool start(){
  #ifdef PROBE_BUILD
  localOnly=true;
  #endif
  if(running)return true;if(!kl::wsa()){failure=1;return false;}
  fails.clear();watchPolicy=2;
  if(!id.make()){id.destroy();failure=2;return false;}
  if(!kl::credentials(cred,true,id.cert)){id.destroy();failure=2;return false;}credOk=true;
  newCodes();stop=false;netEv=WSACreateEvent();wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
  SOCKET s=socket(localOnly?AF_INET:AF_INET6,SOCK_STREAM,IPPROTO_TCP);
  if(s!=INVALID_SOCKET){DWORD off=0;setsockopt(s,IPPROTO_IPV6,IPV6_V6ONLY,(char*)&off,sizeof off);BOOL ex=TRUE;setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&ex,sizeof ex);
   for(int p=LINK_PORT;p<LINK_PORT+10&&!port;p++){if(localOnly){sockaddr_in v{};v.sin_family=AF_INET;v.sin_port=htons((u_short)p);v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);if(::bind(s,(sockaddr*)&v,sizeof v)==0)port=p;continue;}sockaddr_in6 a{};a.sin6_family=AF_INET6;a.sin6_port=htons((u_short)p);a.sin6_addr=in6addr_any;if(::bind(s,(sockaddr*)&a,sizeof a)==0)port=p;}
   if(!port||listen(s,64)!=0){closesocket(s);s=INVALID_SOCKET;port=0;}}
  if(s==INVALID_SOCKET){shutdownAll();failure=3;return false;}
  ls[0]=s;WSAEventSelect(s,netEv,FD_ACCEPT);running=true;th=thread([this]{run();});return true;}
 void shutdownAll(){
  {lock_guard<mutex> l(boardLock);localBoards.clear();}
  for(auto&c:conns)if(c->s!=INVALID_SOCKET)closesocket(c->s);conns.clear();for(auto&s:ls)if(s!=INVALID_SOCKET){closesocket(s);s=INVALID_SOCKET;}
  if(credOk)FreeCredentialsHandle(&cred);credOk=false;id.destroy();for(auto&x:secret)x.clear();port=0;matches.clear();ghosts.clear();rules.rules.close();
  if(netEv)WSACloseEvent(netEv);netEv=nullptr;if(wake)CloseHandle(wake);wake=nullptr;}
 void close(){if(!running)return;stop=true;if(wake)SetEvent(wake);if(th.joinable())th.join();shutdownAll();running=false;{lock_guard<mutex> l(m);info.clear();cmds.clear();snapshot.clear();snapRev=-1;}}
 void send(Conn&c,const S&msg){if(c.kill||!c.t.open)return;if(c.t.out.size()>2*1024*1024){c.kill=true;return;}c.t.send(kl::frame(msg));framesOut++;}
 void flush(Conn&c){while(!c.t.out.empty()){int n=::send(c.s,c.t.out.data(),(int)min<size_t>(c.t.out.size(),65536),0);if(n>0){c.t.out.erase(0,n);continue;}if(WSAGetLastError()!=WSAEWOULDBLOCK)c.kill=true;break;}}
 Conn*byId(int id_){for(auto&c:conns)if(c->id==id_&&c->authed&&!c->kill)return c.get();return nullptr;}
 void accept_(){
  for(;;){sockaddr_storage a{};int len=sizeof a;SOCKET s=::accept(ls[0],(sockaddr*)&a,&len);if(s==INVALID_SOCKET)return;
   S key=kl::peerKey(a);if(!kl::localPeer(a,vpn)||(!fails.count(key)&&fails.size()>=1024)){closesocket(s);continue;}auto&f=fails[key];if(now()-f.second>60000)f={0,now()};
   int sameAddr=0;for(auto&c:conns)sameAddr+=c->peer==key&&!c->authed;
   if(conns.size()>=MAXCONN||f.first>=8||sameAddr>=8){closesocket(s);refused++;continue;} // outside the local network, full, or too many failures
   auto c=make_unique<Conn>();c->s=s;c->peer=key;c->id=nextId++;c->born=c->lastIn=now();c->t.server=true;c->t.cred=&cred;BOOL nd=TRUE;setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(char*)&nd,sizeof nd);
   WSAEventSelect(s,netEv,FD_READ|FD_WRITE|FD_CLOSE);conns.push_back(std::move(c));}}
 void failAuth(Conn&c,const char*why){auto&f=fails[c.peer];if(now()-f.second>60000)f={0,now()};f.first++;refused++;send(c,S("DENY ")+why);flush(c);c.kill=true;}
 void publishInfo(){vector<LinkInfo> v;for(auto&c:conns)if(c->authed&&!c->kill)v.push_back({c->id,c->role,c->player,c->rtt,c->alias,c->t.protocol()});{lock_guard<mutex> l(m);info=v;}kl::emit({kl::E_CONNS});}
 bool mayWatch(Conn&c,NetMatch&x){if(c.player>=0&&(c.player==x.player[0]||c.player==x.player[1]))return true;if(x.friendly)return false;
  return watchPolicy==0||(watchPolicy==1&&c.role!=R_PLAYER)||c.role==R_SCORE;}
 S stateText(NetMatch&x){
  long long t=now(),w=x.ms[0],b=x.ms[1];int stm=x.st.stm;bool running_=x.timed&&!x.end&&x.moves.size()>=1;if(running_){(stm?b:w)-=t-x.turnAt;}
  S s="STATE "+to_string(x.mid)+" "+to_string(x.moves.size())+" "+to_string(x.end)+" "+to_string(x.cause)+" "+to_string(w)+" "+to_string(b)+" "+to_string(running_)+" "+to_string(x.offer)+" "+to_string(x.rev);
  s+="\n";for(auto&m:x.moves)s+=m+" ";return s;}
 void broadcastMatch(NetMatch&x){
  if(!recovery.record(x)){if(recoveryFailed()){stop=true;kl::emit({kl::E_REFUSED});}return;}
  if(x.end&&!x.friendly&&x.cause!=C_ABANDON)kl::emit({kl::E_HOSTRESULT,x.mid,x.end,x.cause});
  if(!x.friendly){
   Mini v=miniOf(x);{lock_guard<mutex> l(boardLock);if(x.end)localBoards.erase(x.mid);else localBoards[x.mid]=v;}
   S packet=miniText(x.mid,v);for(auto&c:conns)if(c->authed&&c->grid&&mayWatch(*c,x))send(*c,packet);
  }
  S st=stateText(x);
  for(auto&c:conns){if(!c->authed||c->kill)continue;bool seat=c->id==x.client[0]||c->id==x.client[1];if(seat||(c->watch==x.mid&&mayWatch(*c,x)))send(*c,st);}
  if(!x.friendly)liveDirty.insert(x.mid); // the match list hears about it at the next tick, once, however many moves were made
  if(x.end&&!x.friendly)for(int s:{0,1})if(auto c=byId(x.client[s]))liveAll(*c);} // a player back from a game gets the whole list again
 // LIVE lines go to the connections that may show the match list: not to players seated in a running game, who get their own STATE.
 set<int> liveDirty;long long liveAt=0;
 void liveAll(Conn&c){for(auto&[i,x]:matches)if(!x.friendly&&!x.end&&mayWatch(c,x)){S state=stateText(x);send(c,"LIVE "+state.substr(6,state.find('\n')-6));}}
 void liveFlush(){if(liveDirty.empty()||now()-liveAt<250)return;liveAt=now();set<int> seated;for(auto&[i,x]:matches)if(!x.end)for(int s:{0,1})seated.insert(x.client[s]);
  for(int mid:liveDirty){auto it=matches.find(mid);if(it==matches.end())continue;auto&x=it->second;S st=stateText(x);S live="LIVE "+st.substr(0,st.find('\n')).substr(6);
   for(auto&c:conns)if(c->authed&&!c->kill&&!seated.count(c->id)&&c->watch!=mid&&mayWatch(*c,x))send(*c,live);}
  liveDirty.clear();}
 bool referee(NetMatch&x){ // the host's own rules engine computes the position; nothing a client says about it is trusted
  try{Request r;r.game=x.game;r.root=x.root;r.moves=x.moves;x.st=rules.state(r);}catch(...){rules.rules.close();rules.last=-1;return false;}
  if(x.game==CHESS){x.keys.push_back(posKey(x.st.fen));if(!x.st.end){int rep=(int)count(x.keys.begin(),x.keys.end(),x.keys.back());int hm=halfmoves(x.st.fen);
   if(rep>=5){x.st.end=3;x.cause=C_REP5;}else if(hm>=150){x.st.end=3;x.cause=C_RULE75;}}} // FIDE 9.6: these end the game without a claim
  if(x.st.end&&!x.end){x.end=x.st.end;if(!x.cause)x.cause=x.st.cause;}
  return true;}
 void finish(NetMatch&x,int end,int cause){if(x.end)return;x.end=end;x.cause=cause;x.rev++;}
 void startMatch(const VS&w){ // match mid game clientW clientB playerW playerB base inc byo friendly root
  long long v[10];for(int i=0;i<10;i++)if(!kl::num(w[i+1],-1,1LL<<40,v[i]))return;
  NetMatch x;x.mid=(int)v[0];x.game=(int)clamp(v[1],0LL,2LL);x.client[0]=(int)v[2];x.client[1]=(int)v[3];x.player[0]=(int)v[4];x.player[1]=(int)v[5];
  x.ms[0]=x.ms[1]=v[6]*1000;x.inc=v[7]*1000;x.period=v[8]*1000;x.timed=v[6]>0||v[8]>0;x.friendly=v[9];x.root=w.size()>11&&w[11]!="-"?w[11]:S();
  if(matches.count(x.mid)&&!matches[x.mid].end)return; // already running: a repeated command changes nothing
  if(!x.friendly&&!recovery.resume(x)){x.keys.clear();if(!referee(x))return;}
  else if(x.friendly&&!referee(x))return;x.started=true;x.turnAt=now();matches[x.mid]=x;auto&m=matches[x.mid];
  for(int s:{0,1})if(auto c=byId(m.client[s])){sendSnapshot(*c);send(*c,"MATCH "+to_string(m.mid)+" "+to_string(m.game)+" "+to_string(s)+" "+to_string(v[6])+" "+to_string(v[7])+" "+to_string(v[8])+" "+to_string(m.friendly)+" "+(m.root.empty()?S("-"):m.root));}
  broadcastMatch(m);}
 void clocks(){ // flags fall here, on the host's clock
  for(auto&[k,x]:matches){if(x.end||!x.timed||x.moves.empty())continue;int stm=x.st.stm;long long left=x.ms[stm]-(now()-x.turnAt);
   if(left<=-x.period){x.ms[stm]=0;finish(x,x.st.dead[1-stm]?3:2-stm,x.st.dead[1-stm]?C_DEADTIME:C_TIME);broadcastMatch(x);}}}
 long long nextDeadline(){long long best=1000;for(auto&[k,x]:matches){if(x.end||!x.timed||x.moves.empty())continue;long long left=x.ms[x.st.stm]+x.period-(now()-x.turnAt);best=min(best,max(1LL,left+1));}return best;}
 void onMatchMessage(Conn&c,const VS&w){
  long long mid,ply;if(w.size()<3||!kl::num(w[1],0,1LL<<30,mid)||!kl::num(w[2],0,100000,ply))return;auto it=matches.find((int)mid);if(it==matches.end())return;auto&x=it->second;
  int side=c.id==x.client[0]?0:c.id==x.client[1]?1:-1;if(side<0){send(c,"NOTE refused");return;} // only the two seats act in a match
  if(x.end||ply!=(long long)x.moves.size()){send(c,stateText(x));return;} // stale or repeated: the current state answers it
  const S&cmd=w[0];
  int stm=x.st.stm;
  if(x.timed&&!x.moves.empty()&&now()-x.turnAt>=x.ms[stm]+x.period){clocks();return;}
  if(cmd=="MOVE"){if(w.size()<4||side!=x.st.stm){send(c,stateText(x));return;}int k=x.st.find(w[3]);if(k<0){send(c,"NOTE illegal");send(c,stateText(x));return;}
   long long t=now(),oldMs=x.ms[side];int oldOffer=x.offer;
   if(x.moves.size()>=4000){send(c,"NOTE refused");return;}
   if(x.timed){if(!x.moves.empty())x.ms[side]-=t-x.turnAt;if(x.ms[side]<=-x.period){x.ms[side]=0;finish(x,x.st.dead[1-side]?3:2-side,x.st.dead[1-side]?C_DEADTIME:C_TIME);broadcastMatch(x);return;}x.ms[side]=max(x.ms[side],0LL)+x.inc;}
   x.moves.push_back(x.st.legal[k].id);x.offer=-1;x.rev++;if(!referee(x)){x.moves.pop_back();x.ms[side]=oldMs;x.offer=oldOffer;x.rev--;send(c,"NOTE illegal");return;}x.turnAt=t;
   broadcastMatch(x);}
  else if(cmd=="RESIGN"){finish(x,x.game==CHESS&&x.st.dead[1-side]?3:2-side,C_RESIGN);broadcastMatch(x);}
  else if(cmd=="DRAW"){if(x.offer==side){send(c,stateText(x));return;}if(x.offer==1-side){finish(x,3,C_AGREED);}else{x.offer=side;x.rev++;}broadcastMatch(x);}
  else if(cmd=="CLAIM"){if(x.game==SHOGI||side!=x.st.stm){send(c,"NOTE refused");return;}int rep=x.keys.empty()?0:(int)count(x.keys.begin(),x.keys.end(),x.keys.back());int hm=halfmoves(x.st.fen);
   if(rep>=3)finish(x,3,C_REP3);else if(hm>=100)finish(x,3,C_RULE50);else if(x.st.drawCause)finish(x,3,x.st.drawCause);else{send(c,"NOTE refused");return;}broadcastMatch(x);}
  else if(cmd=="DECLARE"){if(x.game!=SHOGI||side!=x.st.stm||!declarable(x.st,side)){send(c,"NOTE refused");return;}finish(x,side==0?1:2,C_DECLARE);broadcastMatch(x);}
 }
 void onFrame(Conn&c,const S&m){
  framesIn++;VS w;S body;if(!kl::words(m,w,body)){c.kill=true;return;}const S&cmd=w[0];
  long long t=now();c.bucket=min(200.0,c.bucket+(t-c.bucketAt)*0.1);c.bucketAt=t;if((c.bucket-=1)<0){c.kill=true;return;} // at most about 100 messages a second, sustained
  if(!c.authed){
   if(cmd=="HELLO"&&w.size()>=3){long long v;if(!kl::num(w[1],0,1000,v)||v!=LINK_VERSION){failAuth(c,"version");return;}
    S bytes;if(!kl::unb32(w[2],bytes,32)||!kl::same(bytes.substr(0,16),id.fp.substr(0,16))){failAuth(c,"code");return;}
    if(now()>expires){failAuth(c,"expired");return;}
    int role=-1;for(int r=0;r<3;r++)if(kl::same(bytes.substr(16),secret[r]))role=r;if(role<0){failAuth(c,"code");return;}
    int authedCount=0;for(auto&o:conns)authedCount+=o->authed&&!o->kill;if(authedCount>=MAXCONN-8){failAuth(c,"full");return;}
    c.role=role;c.alias=L"";{W a=wide(body.substr(0,160));for(wchar_t ch:a)if(ch>=32&&ch!=127&&!(ch>=0x202a&&ch<=0x202e)&&!(ch>=0x2066&&ch<=0x2069))c.alias+=ch;c.alias=c.alias.substr(0,24);}
    if(c.alias.empty())c.alias=L"#"+to_wstring(c.id);c.token=kl::rnd(16);c.authed=true;
    send(c,"WELCOME "+to_string(role)+" "+to_string(c.id)+" "+kl::hex(c.token));kl::emit({kl::E_JOINED,c.id,role,0,utf8(c.alias)});publishInfo();sendSnapshot(c);
    liveAll(c);return;}
   if(cmd=="RESUME"&&w.size()==3&&w[1]==to_string(LINK_VERSION)&&w[2].size()==32){
    for(auto it=ghosts.begin();it!=ghosts.end();++it)if(kl::same(it->first,w[2])&&it->second.until>now()){auto g=it->second;ghosts.erase(it); // back after a drop
     c.role=g.role;c.id=g.id;c.alias=g.alias;c.player=g.player;c.watch=g.watch;c.token=kl::rnd(16);c.authed=true;resumed(c);return;}
    for(auto&o:conns)if(o.get()!=&c&&!o->kill&&o->authed&&kl::same(kl::hex(o->token),w[2])){ // the same computer coming back: it takes its old seat
     c.role=o->role;c.id=o->id;c.alias=o->alias;c.player=o->player;c.token=kl::rnd(16);c.watch=o->watch;c.authed=true;o->kill=true;o->authed=false;o->token.clear();resumed(c);return;}
    failAuth(c,"expired");return;}
   failAuth(c,"refused");return;}
  c.lastIn=t;
  if(cmd=="PONG"&&w.size()>=2){long long v;if(kl::num(w[1],0,1LL<<62,v)&&v==c.pingAt){c.rtt=int((Pads::us()-v)/1000);c.pongAt=t;}return;}
  if(cmd=="PING"&&w.size()>=2){send(c,"PONG "+w[1]);return;}
  if(cmd=="MOVE"||cmd=="RESIGN"||cmd=="DRAW"||cmd=="CLAIM"||cmd=="DECLARE"){onMatchMessage(c,w);return;}
  if(cmd=="RESYNC"&&w.size()==1){if(now()-c.resyncAt<2000)return;c.resyncAt=now();c.tourRev=-1;c.snapAt=0;resyncs++;return;} // at most one full copy every 2 s per connection, so asking cannot make the host flood // a client that could not apply a change gets the whole tournament again
  if(cmd=="GRID"&&w.size()==2){
   if(c.role!=R_SPECTATOR||watchPolicy==2){send(c,"NOTE refused");return;}
   if(w[1]=="0"){c.grid=false;return;}
   if(w[1]=="1"&&!c.grid){c.grid=true;for(auto&[i,x]:matches)if(!x.friendly&&!x.end&&mayWatch(c,x))send(c,miniText(i,miniOf(x)));}
   return;}
  if(cmd=="WATCH"&&w.size()>=2){long long mid;if(!kl::num(w[1],-1,1LL<<30,mid))return;c.watch=(int)mid;auto it=matches.find((int)mid);if(it!=matches.end()&&mayWatch(c,it->second))send(c,stateText(it->second));else if(mid>=0)send(c,"NOTE refused");return;}
  if(cmd=="RESULT"&&w.size()>=4){long long g,rv,res;if(c.role!=R_SCORE||!kl::num(w[1],0,40000,g)||!kl::num(w[2],0,1LL<<30,rv)||!kl::num(w[3],-1,4,res)){send(c,"NOTE refused");return;}kl::emit({kl::E_SUBMIT,c.id,g,rv*16+res+1});return;}
  if(cmd=="DISPUTE"&&w.size()>=2){long long g;if(!kl::num(w[1],0,40000,g))return;kl::emit({kl::E_DISPUTE,c.id,g,c.player});return;}
  if(cmd=="BYE"){c.kill=true;return;}
  send(c,"NOTE unknown");
 }
 void resumed(Conn&c){
  send(c,"WELCOME "+to_string(c.role)+" "+to_string(c.id)+" "+kl::hex(c.token));if(c.player>=0)send(c,"YOU "+to_string(c.player));c.tourRev=-1;sendSnapshot(c);
  for(auto&[k,x]:matches)if(!x.end&&(x.client[0]==c.id||x.client[1]==c.id)){int s=x.client[0]==c.id?0:1;
   send(c,"MATCH "+to_string(x.mid)+" "+to_string(x.game)+" "+to_string(s)+" "+to_string(x.ms[0]/1000)+" "+to_string(x.inc/1000)+" "+to_string(x.period/1000)+" "+to_string(x.friendly)+" "+(x.root.empty()?S("-"):x.root)+" resume");send(c,stateText(x));}
  if(c.watch>=0){auto it=matches.find(c.watch);if(it!=matches.end()&&mayWatch(c,it->second))send(c,stateText(it->second));}
  publishInfo();}
 void sendSnapshot(Conn&c){if(!c.part.empty())return;S s;int r;{lock_guard<mutex> l(m);s=snapshot;r=snapRev;}if(r<0||c.tourRev==r)return;
  if(c.tourRev>=0&&now()-c.snapAt<500)return; // a burst of results sends the latest state, not every step
  if(c.tourRev>=0)for(auto&[hr,ht]:hist)if(hr==c.tourRev){ // the connection has an earlier revision: send what changed
   if(deltaFor!=r){deltaCache.clear();deltaFor=r;}auto it=deltaCache.find(hr);if(it==deltaCache.end())it=deltaCache.emplace(hr,makeDelta(ht,s)).first;
   const S&d=it->second;if(d.size()*2<s.size()&&d.size()<MAXFRAME-160){c.snapAt=now();c.tourRev=r;send(c,"TDELTA "+to_string(hr)+" "+to_string(r)+" "+to_string(watchPolicy)+" "+hex64(fnv64(s))+"\n"+d);deltaFrames++;deltaBytes+=d.size();return;}
   break;}
  fullFrames++;fullBytes+=s.size();
  c.snapAt=now();c.tourRev=r;if(s.size()<MAXFRAME-64){send(c,"TOUR "+to_string(r)+" "+to_string(watchPolicy)+"\n"+s);return;}
  if(s.size()>TOUR_MAX)return;c.part=std::move(s);c.partAt=0;c.partRev=r;c.partPol=watchPolicy;c.partN=int((c.part.size()+TOUR_PART-1)/TOUR_PART);pumpParts(c);}
 void pumpParts(Conn&c){while(!c.part.empty()&&!c.kill&&c.t.out.size()<2*TOUR_PART){int i=int(c.partAt/TOUR_PART);
   send(c,"TOURP "+to_string(c.partRev)+" "+to_string(c.partPol)+" "+to_string(i)+" "+to_string(c.partN)+"\n"+c.part.substr(c.partAt,TOUR_PART));c.partAt+=TOUR_PART;flush(c);
   if(c.partAt>=c.part.size()){c.part.clear();c.part.shrink_to_fit();}}}
 void command(const S&line){VS w=split(line);if(w.empty())return;long long a,b;
  if(w[0]=="assign"&&w.size()>=3&&kl::num(w[1],0,1LL<<30,a)&&kl::num(w[2],-1,511,b)){for(auto&c:conns)if(c->id==a&&c->authed&&c->role==R_PLAYER){
    for(auto&o:conns)if(b>=0&&o->authed&&o->player==b)return;
    for(auto&[i,x]:matches)if(!x.end&&(x.client[0]==a||x.client[1]==a))return;
    for(auto&[t,h]:ghosts)if(b>=0&&h.player==b)return;
    c->player=(int)b;send(*c,"YOU "+to_string(b));}publishInfo();}
  else if(w[0]=="match"&&w.size()>=11)startMatch(w);
  else if(w[0]=="abort"&&w.size()>=2&&kl::num(w[1],0,1LL<<30,a)){auto it=matches.find((int)a);if(it!=matches.end()){finish(it->second,3,C_ABANDON);broadcastMatch(it->second);matches.erase(it);}}
  else if(w[0]=="kick"&&w.size()>=2&&kl::num(w[1],0,1LL<<30,a)){for(auto&c:conns)if(c->id==a){send(*c,"DENY removed");flush(*c);c->kill=true;c->token.clear();}for(auto it=ghosts.begin();it!=ghosts.end();)if(it->second.id==a)it=ghosts.erase(it);else ++it;}
  else if(w[0]=="codes")newCodes();
#ifdef PROBE_BUILD
  else if(w[0]=="drop"&&w.size()>=2&&kl::num(w[1],0,1LL<<30,a)){for(auto&c:conns)if(c->id==a)c->kill=true;} // tests only: a lost connection, as if a cable came out
  else if(w[0]=="expire")expires=now()-1; // tests only: the twelve hours have passed
#endif
  else if(w[0]=="note"&&w.size()>=3&&kl::num(w[1],0,1LL<<30,a)){if(auto c=byId((int)a))send(*c,"NOTE "+w[2]);}
  else if(w[0]=="policy"&&w.size()>=2&&kl::num(w[1],0,2,a)){watchPolicy=(int)a;for(auto&c:conns)if(watchPolicy==2)c->grid=false;}}
 void run(){
  long long lastPing=now();
  try{Request r;rules.state(r);}catch(...){rules.rules.close();rules.last=-1;} // the referee starts with the session, not in the middle of the first game
  while(!stop){
   HANDLE hs[2]={netEv,wake};DWORD r=WaitForMultipleObjects(2,hs,FALSE,(DWORD)min(nextDeadline(),1000LL));(void)r;if(stop)break;WSAResetEvent(netEv);
   deque<S> todo;S snap;int srev;{lock_guard<mutex> l(m);swap(todo,cmds);snap=snapshot;srev=snapRev;}
   if(srev>=0&&(hist.empty()||hist.back().first!=srev)){hist.push_back({srev,snap});if(hist.size()>8)hist.pop_front();}
   for(auto&c:todo)command(c);
   accept_();
   vector<WSAPOLLFD> fds;for(auto&c:conns)fds.push_back({c->s,POLLRDNORM,0});
   if(!fds.empty())WSAPoll(fds.data(),(ULONG)fds.size(),0);
   for(size_t i=0;i<conns.size();i++){auto&c=*conns[i];
    if(i<fds.size()&&(fds[i].revents&(POLLRDNORM|POLLHUP|POLLERR))){
     char buf[16384];for(int k=0;k<16;k++){int n=recv(c.s,buf,sizeof buf,0);if(n>0){c.t.in.append(buf,n);if(c.t.in.size()>4*MAXFRAME){c.kill=true;break;}continue;}
      if(n==0||WSAGetLastError()!=WSAEWOULDBLOCK)c.kill=true;break;}
     if(!c.t.open)c.t.handshake();if(c.t.open)c.t.decrypt();if(c.t.dead)c.kill=true;
     S msg;int got=0;while(!c.kill&&!stop&&(got=kl::take(c.t.plain,msg))>0)onFrame(c,msg);if(got<0)c.kill=true;}
    if(!c.authed&&now()-c.born>15000)c.kill=true; // a handshake and invitation must arrive within 15 seconds
    if(c.authed&&now()-c.lastIn>45000)c.kill=true;
    if(c.authed&&!c.kill&&!c.part.empty())pumpParts(c);
    if(c.authed&&!c.kill&&srev>=0&&c.tourRev!=srev)sendSnapshot(c);
    flush(c);}
   if(now()-lastPing>5000){lastPing=now();for(auto&c:conns)if(c->authed&&!c->kill){c->pingAt=Pads::us();send(*c,"PING "+to_string(c->pingAt));flush(*c);}}
   for(auto it=fails.begin();it!=fails.end();)if(now()-it->second.second>60000)it=fails.erase(it);else ++it;
   clocks();liveFlush();for(auto&c:conns)if(c->authed&&!c->kill)flush(*c);
   for(auto it=ghosts.begin();it!=ghosts.end();)if(it->second.until<now())it=ghosts.erase(it);else ++it;
   bool changed=false;for(size_t i=0;i<conns.size();){if(conns[i]->kill){auto&k=*conns[i];if(k.authed){kl::emit({kl::E_LEFT,k.id});if(!k.token.empty()&&ghosts.size()<512)ghosts[kl::hex(k.token)]={k.id,k.role,k.player,k.watch,k.alias,now()+600000};}closesocket(conns[i]->s);conns.erase(conns.begin()+i);changed=true;}else i++;}
   if(changed)publishInfo();}
 }
} host;
// ---------- the client ----------
struct Client{
 thread th;mutex m;HANDLE wake=nullptr;atomic<bool> stop{false},running{false};atomic<int> status{0},failure{0}; // status: 0 off, 1 connecting, 2 connected, 3 reconnecting, 4 failed
 atomic<bool> denied{false};S addr,code,fp,token;W alias,proto;int port=LINK_PORT,role=-1,id=0;deque<S> out;atomic<int> rtt{-1};
 bool setInvitation(const S&text){ // "kralle://address:port/CODE", "address CODE" or just the code (with an address from discovery)
  S t=text;for(char&c:t)if(c=='\r'||c=='\n'||c=='\t')c=' ';if(t.rfind("kralle://",0)==0)t=t.substr(9);size_t sl=t.find('/');S a,c;
  if(sl!=S::npos){a=t.substr(0,sl);c=t.substr(sl+1);}else{auto v=split(t);if(v.size()>=2){a=v[0];c=v[1];}else if(v.size()==1)c=v[0];}
  while(!c.empty()&&c.back()==' ')c.pop_back();S bytes;if(!kl::unb32(c,bytes,32))return false;
  if(!a.empty()){size_t colon=a.rfind(':');if(colon!=S::npos&&a.find(']')==S::npos?a.find(':')==colon:a.find(']')<colon){long long p;if(!kl::num(a.substr(colon+1),1,65535,p))return false;port=(int)p;a=a.substr(0,colon);}
   if(!a.empty()&&a.front()=='['&&a.back()==']')a=a.substr(1,a.size()-2);if(a.size()>64||a.find_first_not_of("0123456789abcdefABCDEF.:%")!=S::npos)return false;addr=a;}
  code=c;fp=bytes.substr(0,16);return !addr.empty();}
 void post(const S&msg){{lock_guard<mutex> l(m);if(out.size()<512)out.push_back(msg);}if(wake)SetEvent(wake);}
 bool start(){if(running)return true;if(!kl::wsa())return false;stop=false;status=1;failure=0;denied=false;token.clear();wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);running=true;th=thread([this]{run();});return true;}
 void close(){if(!running)return;post("BYE");stop=true;SetEvent(wake);if(th.joinable())th.join();CloseHandle(wake);wake=nullptr;running=false;status=0;token.clear();lock_guard<mutex> l(m);out.clear();}
 // one connection: returns true if it was ever accepted (so reconnecting makes sense)
 bool session(CredHandle&cred){
  addrinfo hints{},*res=nullptr;hints.ai_socktype=SOCK_STREAM;hints.ai_flags=AI_NUMERICHOST;
  if(getaddrinfo(addr.c_str(),to_string(port).c_str(),&hints,&res)!=0||!res){failure=1;return false;}
  SOCKET s=socket(res->ai_family,SOCK_STREAM,IPPROTO_TCP);if(s==INVALID_SOCKET){freeaddrinfo(res);failure=1;return false;}
  sockaddr_storage peer{};memcpy(&peer,res->ai_addr,min<size_t>(res->ai_addrlen,sizeof peer));freeaddrinfo(res);
  u_long nb=1;ioctlsocket(s,FIONBIO,&nb);BOOL nd=TRUE;setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(char*)&nd,sizeof nd);
  connect(s,(sockaddr*)&peer,sizeof peer);
  {fd_set wr,ex;FD_ZERO(&wr);FD_ZERO(&ex);FD_SET(s,&wr);FD_SET(s,&ex);timeval tv{5,0};if(select(0,nullptr,&wr,&ex,&tv)<=0||FD_ISSET(s,&ex)){closesocket(s);failure=1;return false;}}
  HANDLE ev=WSACreateEvent();WSAEventSelect(s,ev,FD_READ|FD_WRITE|FD_CLOSE);
  kl::Tls t;t.cred=&cred;t.handshake();bool verified=false,accepted=false;long long started=now(),lastPing=now(),lastIn=now();
  auto flush=[&]{while(!t.out.empty()){int n=::send(s,t.out.data(),(int)min<size_t>(t.out.size(),65536),0);if(n>0){t.out.erase(0,n);continue;}if(WSAGetLastError()!=WSAEWOULDBLOCK)t.dead=true;break;}};
  flush();
  while(!stop&&!t.dead){
   HANDLE hs[2]={ev,wake};WaitForMultipleObjects(2,hs,FALSE,1000);WSAResetEvent(ev);
   char buf[16384];for(int k=0;k<16&&t.in.size()<2*MAXFRAME;k++){int n=recv(s,buf,sizeof buf,0);if(n>0){t.in.append(buf,n);lastIn=now(); /* reads pause while a large tournament is still being decrypted */if(t.in.size()>4*MAXFRAME){t.dead=true;break;}continue;}if(n==0||WSAGetLastError()!=WSAEWOULDBLOCK)t.dead=true;break;}
   if(!t.open)t.handshake();
   if(t.open&&!verified){ // the host must hold the key named by the invitation; otherwise nothing is sent
    S f=t.peerFingerprint();if(f.size()!=32||!kl::same(f.substr(0,16),fp)){failure=2;t.dead=true;break;}verified=true;proto=t.protocol();
    t.send(kl::frame(token.empty()?"HELLO "+to_string(LINK_VERSION)+" "+code+"\n"+utf8(alias):"RESUME "+to_string(LINK_VERSION)+" "+token));}
   if(t.open)t.decrypt();
   if(!verified&&now()-started>10000){failure=1;t.dead=true;break;}
   S msg;int got;while((got=kl::take(t.plain,msg))>0){
    VS w;S body;if(!kl::words(msg,w,body)){t.dead=true;break;}
    if(!accepted&&w[0]=="WELCOME"&&w.size()>=4){long long r,i;if(kl::num(w[1],0,2,r)&&kl::num(w[2],0,1LL<<30,i)&&w[3].size()==32){role=(int)r;id=(int)i;token=w[3];accepted=true;status=2;failure=0;kl::emit({kl::E_STATUS,2});}continue;}
    if(w[0]=="DENY"){denied=true;failure=w.size()>1&&w[1]=="expired"?3:w.size()>1&&w[1]=="full"?4:w.size()>1&&w[1]=="version"?5:w.size()>1&&w[1]=="removed"?6:2;token.clear();t.dead=true;break;}
    if(!accepted){t.dead=true;break;}
    if(w[0]=="PING"&&w.size()>=2){t.send(kl::frame("PONG "+w[1]));continue;}
    if(w[0]=="PONG"&&w.size()>=2){long long v;if(kl::num(w[1],0,1LL<<62,v))rtt=int((Pads::us()-v)/1000);continue;}
    kl::emit({kl::E_FRAME,0,0,0,msg});}
   if(got<0)t.dead=true;
   {deque<S> q;{lock_guard<mutex> l(m);if(t.open&&verified)swap(q,out);}for(auto&x:q)t.send(kl::frame(x));}
   if(t.open&&verified&&now()-lastPing>5000){lastPing=now();t.send(kl::frame("PING "+to_string(Pads::us())));}
   if(now()-lastIn>30000)t.dead=true; // the host went quiet
   flush();}
  if(stop&&t.open){t.send(kl::frame("BYE"));flush();}
  WSACloseEvent(ev);closesocket(s);return accepted;}
 void run(){
  CredHandle cred;if(!kl::credentials(cred,false,nullptr)){status=4;failure=1;kl::emit({kl::E_STATUS,4});running=true;return;}
  long long lostAt=0;int delay=500;
  while(!stop){bool ok=session(cred);if(stop)break;
   if(failure>=2||(!ok&&token.empty())){status=4;kl::emit({kl::E_STATUS,4,failure});break;} // wrong host, refused or never accepted: stop
   if(!lostAt)lostAt=now();if(now()-lostAt>120000){status=4;failure=1;kl::emit({kl::E_STATUS,4,1});break;}
   status=3;kl::emit({kl::E_STATUS,3});WaitForSingleObject(wake,delay);delay=min(delay*2,8000);
   if(ok){lostAt=now();delay=500;}}
  FreeCredentialsHandle(&cred);}
} client;
// Explicit, short-lived IPv4 discovery. A beacon never carries a DNS name, alias or secret.
// Its address is an untrusted hint. TLS still checks the invitation before sending any application data.
struct Discovery{
 SOCKET tx=INVALID_SOCKET,rx=INVALID_SOCKET;
 bool on=false,browsing=false;long long until=0,next=0;S beacon;
 mutex m;vector<pair<W,S>> found;
 bool announce(int port){
  if(on)return true;if(host.localOnly||!kl::wsa())return false;
  tx=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(tx==INVALID_SOCKET)return false;
  BOOL yes=TRUE;u_long nb=1;
  if(setsockopt(tx,SOL_SOCKET,SO_BROADCAST,(char*)&yes,sizeof yes)||ioctlsocket(tx,FIONBIO,&nb)){withdraw();return false;}
  beacon="KL10 "+kl::hex(kl::rnd(4))+" "+to_string(port);on=true;next=0;return true;
 }
 void withdraw(){if(tx!=INVALID_SOCKET)closesocket(tx);tx=INVALID_SOCKET;on=false;beacon.clear();}
 void stopLook(){if(rx!=INVALID_SOCKET)closesocket(rx);rx=INVALID_SOCKET;browsing=false;}
 void look(){
  stopLook();found.clear();if(!kl::wsa()||hosting()||linked())return;
  rx=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(rx==INVALID_SOCKET)return;
  sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(LINK_PORT-1);u_long nb=1;
  if(ioctlsocket(rx,FIONBIO,&nb)||::bind(rx,(sockaddr*)&a,sizeof a)){stopLook();return;}
  browsing=true;until=now()+8000;
 }
 void pulse(){
  if(on&&now()>=next){next=now()+1800;sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(LINK_PORT-1);a.sin_addr.s_addr=INADDR_BROADCAST;
   sendto(tx,beacon.data(),(int)beacon.size(),0,(sockaddr*)&a,sizeof a);}
  if(!browsing)return;
  if(now()>=until||menu!=7||orgTab!=4||hosting()||linked()){stopLook();paint();return;}
  for(int i=0;i<8;i++){
   char b[48];sockaddr_storage p{};int n=sizeof p;int len=recvfrom(rx,b,sizeof b,0,(sockaddr*)&p,&n);
   if(len<=0)break;if(!kl::localPeer(p,false))continue;
   auto w=split(S(b,len));long long port;
   if(w.size()!=3||w[0]!="KL10"||w[1].size()!=8||w[1].find_first_not_of("0123456789abcdef")!=S::npos||!kl::num(w[2],LINK_PORT,LINK_PORT+9,port))continue;
   S at=kl::peerKey(p)+":"+w[2];if(found.size()<8&&none_of(found.begin(),found.end(),[&](auto&v){return v.second==at;})){
    found.emplace_back(L"Kralle "+wide(w[1]),at);paint();}
  }
 }
} discovery;
void linkShutdown(){discovery.withdraw();discovery.stopLook();client.close();host.close();if(kl::wsaUp){WSACleanup();kl::wsaUp=false;}}
// ===================== the window's side (UI thread only) =====================
int lastNetRevision=-1;int netOffer=-1,netEnd=0,netCause=0,myPlayer=-1;bool remoteView=false;W netNames[2];deque<S> netQ;Tourney localTour;
struct Live{long long ply=0,end=0,w=0,b=0,running=0,at=0;};map<int,Live> liveInfo;
int linkMsg=-1;long long linkMsgAt=0;int linkPage=0,livePage=0,friendlyPick[2]={-1,-1};W lastAlias;S lastInvite;
bool hosting(){return host.running;}
bool linked(){return client.running;}
int viewerRole(){return hosting()?R_HOST:linked()?client.role:-1;}
void linkNote(int k){linkMsg=k;linkMsgAt=now();paint();}
void clip(const W&t){if(!OpenClipboard(win))return;auto h=GlobalAlloc(GMEM_MOVEABLE,(t.size()+1)*2);
 if(h){auto p=GlobalLock(h);if(p){memcpy(p,t.c_str(),(t.size()+1)*2);GlobalUnlock(h);EmptyClipboard();if(!SetClipboardData(CF_UNICODETEXT,h))GlobalFree(h);}else GlobalFree(h);}CloseClipboard();}
S inviteText(int role){auto a=kl::localAddresses();S at=host.localOnly||a.empty()?S("127.0.0.1"):a[0];return "kralle://"+at+":"+to_string(host.port)+"/"+host.code(role);}
vector<LinkInfo> linkInfo(){lock_guard<mutex> l(host.m);return host.info;}
int clientOf(int player){if(player<0)return 0;for(auto&c:linkInfo())if(c.role==R_PLAYER&&c.player==player)return c.id;return 0;}
// The host turns a tournament game into a digital match when both of its players are connected and Kralle Link is on.
set<int> resumeQueue;
void netSchedule(){
 if(!hosting()||!tour.started||!tour.link)return;refresh();bool changed=false;
 for(int gi:nowPlaying()){auto&g=tour.games[gi];if(g.digital&&!resumeQueue.count(gi))continue;int a=clientOf(g.seat(0)),b=clientOf(g.seat(1));if(!a||!b||a==b)continue;
  TC c=tcOf(tour.tm);g.digital=true;resumeQueue.erase(gi);changed=true;if(!recoverySave(tour))return;
  host.post("match "+to_string(gi)+" "+to_string(tour.game)+" "+to_string(a)+" "+to_string(b)+" "+to_string(g.seat(0))+" "+to_string(g.seat(1))+" "+to_string(c.base)+" "+to_string(c.inc)+" "+to_string(c.byo)+" 0 -");}
 if(changed){tour.rev++;R.rev=-1;refresh();if(recoverySave(tour))netPublish();}
}
void netPublish(){
 if(!hosting())return;S snap=tourText(tour,true);{lock_guard<mutex> l(host.m);if(host.snapRev!=tour.rev||host.snapshot!=snap){host.snapshot=snap;host.snapRev=tour.rev;}}
 host.post("policy "+to_string(tour.watch));netSchedule();
}
void hostStart(){
 if(linked()||hosting()||recoveryFailed())return;discovery.stopLook();resumeQueue.clear();for(int i=0;i<(int)tour.games.size();i++)if(tour.games[i].digital)resumeQueue.insert(i);
 if(!host.start()){linkNote(X_BLOCKED);return;}kl::evWnd=win;tour.rev++;netPublish();orgTab=4;paint();
}
void netLeave();void netEvents();
void hostStop(){discovery.withdraw();host.close();if(linked())netLeave();netEvents();if(autosavePath.empty())for(auto&g:tour.games)g.digital=false;host.vpn=false;tour.rev++;R.rev=-1;paint();}
void netSend(const S&m){if(linked())client.post(m);}
void joinWith(const S&invite){
 if(linked()||(!hosting()&&!autosavePath.empty())||hosting()&&invite.empty())return;discovery.stopLook();if(!client.setInvitation(invite)){linkNote(X_UNVERIFIED);return;}
 lastInvite=invite;client.alias=lastAlias;kl::evWnd=win;if(!client.start()){linkNote(X_UNREACHABLE);return;}orgTab=4;menu=7;paint();
}
void netLeave(){client.close();lastInvite.clear();client.code.clear();client.fp.clear();client.addr.clear();client.port=LINK_PORT;netQ.clear();netMid=-1;netSide=-1;myPlayer=-1;gridCount=0;remoteBoards.clear();liveInfo.clear();if(remoteView){tour=localTour;localTour=Tourney{};remoteView=false;tour.rev+=5;R.rev=-1;}paint();}
// ----- a digital match on this computer -----
void netBegin(int mid,int g,int side,int base,int incS,int byo,const S&rootFen){
 tick();if(menu&&menu!=7)menu=0;park();int ns=nextSide;nextSide=0;reset(g,1);nextSide=ns;
 if(!rootFen.empty()&&rootFen!="-"){root=rootFen;request();}
 activeTime=base>0||byo>0;leftMs[0]=leftMs[1]=base*1000LL;inc=incS*1000;period=byo*1000LL;stamp=0;
 tree[0].clk[0]=leftMs[0];tree[0].clk[1]=leftMs[1];matchTime=activeTime?secs(base)+(incS?L" + "+to_wstring(incS):L"")+(byo?L" + "+to_wstring(byo)+L"″":L""):tr(21);
 lastNetRevision=-1;netMid=mid;netSide=side;netOffer=-1;netEnd=0;netCause=0;netQ.clear();rot=(game==TAL)^(side==1);
 bool t=mid<(int)tour.games.size()&&mid>=0&&mid<100000;netNames[0]=t?who(tour.games[mid].seat(0)):wx(X_PLAYER)+L" 1";netNames[1]=t?who(tour.games[mid].seat(1)):wx(X_PLAYER)+L" 2";
 if(menu==7)menu=0;sound(5);paint();
}
VS pathMoves(){VS v;for(int i:pathTo(cur))v.push_back(tree[i].m.id);return v;}
void netResync(const VS&moves){int ns=nextSide;nextSide=0;S r=root;auto keep=make_tuple(activeTime,leftMs[0],leftMs[1],inc,period,matchTime,rot);reset(game,1);nextSide=ns;
 tie(activeTime,leftMs[0],leftMs[1],inc,period,matchTime,rot)=keep;if(!r.empty()){root=r;request();}netQ.assign(moves.begin(),moves.end());}
void netPump(){ // host-confirmed moves are played here, one per finished position query
 while(netMid>=0&&!pending&&!netQ.empty()){S id=netQ.front();netQ.pop_front();int i=st.find(id);if(i<0||st.end){VS all=pathMoves();all.push_back(id);for(auto&x:netQ)all.push_back(x);netResync(all);return;}
  netApplying=true;playMove(i);netApplying=false;}
 if(netMid>=0&&!pending&&netQ.empty()&&netEnd&&!st.end){st.end=netEnd;st.cause=netCause;stamp=0;cancel();surge(4);sound(4);moveEvent(4,-1,'.',0);paint();}
}
void netState(const VS&w,const S&body){ // STATE mid ply end cause msW msB running offer rev
 long long v[9];if(w.size()<10)return;for(int i=0;i<9;i++)if(!kl::num(w[i+1],-(1LL<<40),1LL<<40,v[i]))return;
 if(v[0]!=netMid||v[8]<lastNetRevision||v[8]>1000000000||v[2]<0||v[2]>3||v[3]<0||
   (v[3]&&v[3]!=6&&v[3]!=7&&(v[3]<100||v[3]>C_ABANDON))||v[7]<-1||v[7]>1)return;VS moves=split(body);if(moves.size()>4000||(long long)moves.size()!=v[1])return;
 lastNetRevision=(int)v[8];VS mine=pathMoves();bool prefix=mine.size()<=moves.size()&&equal(mine.begin(),mine.end(),moves.begin());
 if(!prefix){netResync(moves);}else{netQ.clear();for(size_t i=mine.size();i<moves.size();i++)netQ.push_back(moves[i]);}
 leftMs[0]=v[4];leftMs[1]=v[5];stamp=v[6]?now():0;netOffer=(int)v[7];netEnd=(int)v[2];netCause=(int)v[3]; // the host's clock is the clock
 netPump();paint();
}
// ----- events from the network threads -----
S tourLast;long long tourLastRev=-1; // the last tournament text this client applied, for TDELTA
void netEvents(){
 deque<kl::Event> items;{lock_guard<mutex> l(kl::evLock);swap(items,kl::events);}
 for(auto&e:items){
  if(e.kind==kl::E_REFUSED){hostStop();linkNote(X_BADFILE);return;}
  if(e.kind==kl::E_STATUS){if(e.a==2&&client.role==R_SPECTATOR)netSend("GRID 1");
   if(e.a==4){int f=client.failure;linkNote(f==2?(client.denied?X_REFUSED:X_UNVERIFIED):f==3?X_EXPIRED:f==4?X_FULL:f==5?X_VERSION:f==6?X_REFUSED:X_UNREACHABLE);}paint();}
  else if(e.kind==kl::E_FRAME){if(!linked())continue;VS w;S body;if(!kl::words(e.text,w,body))continue;const S&c=w[0];
   if(c=="TOURP"){static TourParts parts;S whole;long long r,pol;if(hosting()||!parts.add(w,body,whole,r,pol))continue;body.swap(whole);w.resize(3);w[0]="TOUR";w[1]=to_string(r);w[2]=to_string(pol);}
   if(c=="TDELTA"&&w.size()>=5){long long from,to,pol;S whole;if(hosting()||!kl::num(w[1],0,1LL<<40,from)||!kl::num(w[2],0,1LL<<40,to)||!kl::num(w[3],0,2,pol))continue;
    if(from!=tourLastRev||!applyDelta(tourLast,body,whole)||hex64(fnv64(whole))!=w[4]){tourLastRev=-1;netSend("RESYNC");continue;} // out of step: ask for the whole tournament
    body.swap(whole);w.resize(3);w[0]="TOUR";w[1]=to_string(to);w[2]=to_string(pol);}
   if(c=="TOUR"&&w.size()>=3){if(hosting())continue;Tourney t;if(!tourParse(body,t))continue;{long long r;if(kl::num(w[1],0,1LL<<40,r)){tourLast=body;tourLastRev=r;}}long long pol;if(kl::num(w[2],0,2,pol))t.watch=(int)pol;
    if(t.watch==2||t.watch==1&&client.role==R_PLAYER){remoteBoards.clear();liveInfo.clear();gridCount=0;
     if(netMid>=0&&netSide<0){netMid=-1;menu=7;orgTab=4;reset(tour.game,1);menu=7;}}
    else if(tour.watch==2&&client.role==R_SPECTATOR)netSend("GRID 1");
    if(!remoteView){localTour=tour;remoteView=true;}t.rev=tour.rev+2;tour=std::move(t);R.rev=-1;refresh();paint();}
   else if(c=="YOU"&&w.size()>=2){long long p;if(kl::num(w[1],-1,511,p)){myPlayer=(int)p;paint();}}
   else if(c=="MATCH"&&w.size()>=9){long long v[7];bool ok=true;for(int i=0;i<7;i++)ok&=kl::num(w[i+1],0,1LL<<40,v[i]);if(!ok||v[0]>1000000000||v[1]>2||v[2]>1||v[3]>86400||v[4]>3600||v[5]>3600||client.role!=R_PLAYER)continue;
    S r=w[8];if(r!="-"&&!rootOK(r))continue;if(netMid==v[0]&&w.size()>=10)continue; // a reconnection repeats the match: keep the board
    netBegin((int)v[0],(int)v[1],(int)v[2],(int)v[3],(int)v[4],(int)v[5],r);}
   else if(c=="BOARD"&&w.size()==9&&client.role==R_SPECTATOR&&tour.watch!=2){
    long long v[8];bool ok=true;for(int j=0;j<8;j++)ok&=kl::num(w[j+1],-(1LL<<40),1LL<<40,v[j]);
    if(!ok||v[0]<0||v[0]>=40000||v[1]<0||v[1]>2||v[2]<0||v[2]>4000||v[3]<0||v[3]>1||body.size()<162||body.size()>240)continue;
    Mini b;b.game=v[1];b.ply=v[2];b.side=v[3];b.end=v[4];b.ms[0]=v[5];b.ms[1]=v[6];b.at=now();b.run=v[7];
    b.board=body.substr(0,81);b.prom=body.substr(81,81);b.hand=body.substr(162);
    if(b.board.find_first_not_of(".PRNBQKLSGprnbqklsg")!=S::npos)continue;
    if(b.end)remoteBoards.erase(v[0]);else if(remoteBoards.size()<160||remoteBoards.count(v[0]))remoteBoards[v[0]]=std::move(b);
   }
   else if(c=="STATE")netState(w,body);
   else if(c=="LIVE"&&w.size()>=10){long long v[9];bool ok=true;for(int i=0;i<9&&i+1<(int)w.size();i++)ok&=kl::num(w[i+1],-(1LL<<40),1LL<<40,v[i]);if(!ok)continue;
    auto&L=liveInfo[(int)v[0]];L.ply=v[1];L.end=v[2];L.w=v[4];L.b=v[5];L.running=v[6];L.at=now();if(liveInfo.size()>512)liveInfo.erase(liveInfo.begin());paint();}
   else if(c=="NOTE"&&w.size()>=2){linkNote(w[1]=="illegal"?X_REFUSED:X_REFUSED);}}
  else if(e.kind==kl::E_HOSTRESULT){ // a digital match ended on the host's own referee
   int gi=(int)e.a;if(gi<0||gi>=(int)tour.games.size()||gi>=100000)continue;if(repeatShogi(gi,(int)e.b,(int)e.c))continue;auto&g=tour.games[gi];int res=g.score((int)e.b);
   if(g.result>=0&&g.result!=res){Tourney next=tour;next.games[gi].dispute=true;commit(next);continue;} // a different manual entry exists: flag it, do not overwrite
   int r=tourResult(gi,res,-1,true);if(r==TR_INVALID&&res==1){Tourney next=tour;next.games[gi].digital=false;commit(next);} // a knockout draw: the board is replayed
  }
  else if(e.kind==kl::E_SUBMIT){int gi=(int)e.b,res=int(e.c%16)-1;long long rev=e.c/16;bool ok=gi<(int)tour.games.size()&&!tour.games[gi].digital;
   int r=ok?tourResult(gi,res,(int)rev):TR_INVALID;host.post("note "+to_string(e.a)+" "+(r==TR_OK||r==TR_SAME?"recorded":"refused"));}
  else if(e.kind==kl::E_DISPUTE){int gi=(int)e.b;if(gi<(int)tour.games.size()&&e.c>=0&&(tour.games[gi].a==e.c||tour.games[gi].b==e.c)){Tourney next=tour;next.games[gi].dispute=true;commit(next);}}
  else if(e.kind==kl::E_JOINED){paint();} // an alias alone never grants a seat
  else if(e.kind==kl::E_LEFT||e.kind==kl::E_CONNS){netSchedule();paint();}
 }
}
// ----- the Link tab -----
W roleName(int r){return wx(r==R_PLAYER?X_PLAYER:r==R_SPECTATOR?X_SPECTATOR:r==R_SCORE?X_SCOREKEEPER:X_ORGANIZER);}
W clockShort(long long ms){if(ms<0)ms=0;wchar_t t[32];swprintf(t,32,L"%d:%02d",int(ms/60000),int(ms/1000%60));return t;}
int duelLevel(){
 if(netMid<0||netMid>=(int)tour.games.size())return 0;
 int b=tour.games[netMid].bout;if(b<0)return 0;
 if(b==tour.finalB||b==tour.resetB)return 2;
 if(tour.finalB>=0)for(int s:tour.bouts[tour.finalB].src)if(s>=0&&s/2==b)return 1;
 return 0;
}
#include "boards.h"
void liveBoard(int gi,float x,float y,float w,float h){ // the board, clocks, players and status of the game played on this computer
 float K=specK;txt(tr(1+tour.game)+L"   ·   "+boutLabel(tour.games[gi].bout),x,y+4,w,34,20*K,gold,1,true);
 Mini m;m.game=game;m.board=st.board;for(bool b:st.promoted)m.prom+=b?'1':'0';m.hand=st.hand;
 int side=int(min(h-60,w*.56f));float bx=x,by=y+48;slabEdge(bx-4,by-4,side+8,side+8,accent(),1.5f,6);miniBoard(9900,m,bx,by,side);
 float nx=bx+side+28,nw=w-side-28;
 for(int s:{1,0}){float ny=s?by+10:by+side-120;bool move=!st.end&&st.stm==s;
  txt(netNames[s],nx,ny,nw,44,26*K,move?ink:gray,0,true);txt(sideName(s),nx,ny+44,nw*.5f,28,15*K,gray);
  txt(activeTime?clockShort(leftMs[s]):L"∞",nx+nw*.5f,ny+40,nw*.5f,40,24*K,move?gold:gray,2,true);}
 W status=st.end?resultText():wy(Y_INPROGRESS);
 txt(status,nx,by+side/2-22,nw,44,22*K,st.end?gold:mint,0,true);
}
void linkTab(){
 float x=36,y=80;
 if(now()-linkMsgAt<9000&&linkMsg>=0){slab(36,700,1188,44,0x2a0e10,245,8);txt(L"⚠  "+wx(linkMsg),46,700,1170,44,12,ink,0,false,true);}
 if(!hosting()&&!linked()){
  txt(wx(X_LINK),x,y,600,40,24,mint,0,true);y+=56;
  orgButton(400018,host.localOnly?L"127.0.0.1":L"LAN",x+900,y,230,64,!host.localOnly,18);
  orgButton(400000,L"⚡  "+wx(X_HOST),x,y,280,64,true,18);orgButton(400001,L"⇄  "+wx(X_JOIN),x+300,y,280,64,false,18);orgButton(400002,L"◉  "+wx(X_SPECTATE),x+600,y,280,64,false,18);
  y+=90;txt(wx(X_LINKNOTE),x,y,1180,90,13,gray,0,false,true);y+=110;
  txt(wx(X_NEARBY),x,y,400,30,16,gold,0,true);orgButton(400013,L"⟳",x+410,y,40,30,discovery.browsing,14);y+=38;
  {lock_guard<mutex> l(discovery.m);for(size_t i=0;i<discovery.found.size()&&i<8;i++){orgButton(400020+(int)i,discovery.found[i].first+L"   "+wide(discovery.found[i].second),x,y,500,32,false,13);y+=36;}}
  return;}
 if(hosting()){
  txt(L"⚡  "+wx(X_HOSTINGON)+L"  "+[]{if(host.localOnly)return W(L"127.0.0.1  ");W s;for(auto&a:kl::localAddresses())s+=wide(a)+L"   ";return s;}()+L"·  "+to_wstring(host.port),x,y-4,900,30,15,mint,0,true);
  orgButton(400003,wx(X_STOPHOST),1060,y-4,164,32,false,12);y+=34;
  const int roles[]={X_INVPLAYERS,X_INVSPECT,X_INVSCORE};
  for(int r=0;r<3;r++){txt(wx(roles[r]),x,y,230,32,13,gray);txt(wide(host.code(r)),x+232,y,580,32,13,ink,0,true);orgButton(400010+r,wx(X_COPY),x+822,y,100,30,false,12);y+=36;}
  orgButton(400005,wx(X_NEWCODES),x,y,250,32,false,11);orgButton(400006,(discovery.on?L"✓  ":L"○  ")+wx(X_DISCOVER),x+258,y,250,32,discovery.on,11);
  orgButton(400007,(host.vpn?L"✓  ":L"○  ")+wx(X_VPN),x+516,y,250,32,host.vpn,11);orgButton(400008,L"♟  "+wx(X_PLAYHERE),x+774,y,250,32,linked(),11);y+=46;
  gridButtons();auto info=linkInfo();txt(wx(X_CONNECTIONS)+L"  ("+to_wstring(info.size())+L")",x,y,400,30,16,gold,0,true);
  orgButton(400009,L"⚔  "+wx(X_FRIENDLY),x+420,y,220,30,friendlyPick[0]>0&&friendlyPick[1]>0,12);y+=36;
  int per=10,pages=max(1,int(info.size()+per-1)/per);linkPage=min(linkPage,pages-1);
  for(int k=linkPage*per;k<(int)info.size()&&k<(linkPage+1)*per;k++){auto&c=info[k];int base=400100+k*4;
   bool picked=c.id==friendlyPick[0]||c.id==friendlyPick[1];
   orgButton(base+2,picked?L"✓":L"·",x,y,30,28,picked,12);txt(c.alias,x+38,y,200,28,14,ink);txt(roleName(c.role)+L"  ·  "+c.proto+(c.rtt>=0?L"  ·  "+to_wstring(c.rtt)+L" ms":L""),x+240,y,260,28,11,gray);
   if(c.role==R_PLAYER)orgButton(base,c.player>=0?who(c.player):wx(X_ASSIGN),x+510,y,230,28,c.player>=0,12);
   orgButton(base+1,L"×",x+748,y,34,28,false,14);y+=32;}
  if(pages>1){orgButton(400014,L"‹",x+700,y,34,28,false,15);orgButton(400015,L"›",x+740,y,34,28,false,15);}
  // the waiting room: who is connected, who is missing, their teams, then what is coming and what is on
  float mx_=840,yy=268;{std::set<int> here;for(auto&c:info)if(c.role==R_PLAYER&&c.player>=0)here.insert(c.player);
   int N=(int)tour.players.size(),k=0;for(int p=0;p<N;p++)k+=here.count(p)&&!tour.players[p].out;int act=0;for(auto&p:tour.players)act+=!p.out;
   txt(wy(Y_WR_TITLE),mx_,yy,380,28,16,gold,0,true);yy+=28;txt(fillWords(wy(Y_WR_COUNT),{{L"{k}",to_wstring(k)},{L"{n}",to_wstring(act)}}),mx_,yy,380,24,13,k==act&&act?mint:ink);yy+=28;
   vector<int> order;for(int p=0;p<N;p++)if(!tour.players[p].out&&!here.count(p))order.push_back(p);for(int p=0;p<N;p++)if(!tour.players[p].out&&here.count(p))order.push_back(p); // the missing first: they are who the organizer looks for
   int shown=0;for(int p:order){if(shown==7){txt(L"…  +"+to_wstring(order.size()-7),mx_,yy,380,22,12,gray);yy+=24;break;}bool h=here.count(p);
    dot(mx_+8,yy+12,5,h?mint:0x55555f);txt(tour.players[p].name+(tour.players[p].team>=0?L"  ·  "+teamName(tour.players[p].team):W()),mx_+22,yy,250,24,13,h?ink:gray);
    txt(wy(h?Y_WR_HERE:Y_WR_MISSING),mx_+276,yy,108,24,11,h?mint:gray,2);yy+=26;shown++;}
   if(info.empty()||any_of(info.begin(),info.end(),[](auto&c){return c.role==R_PLAYER&&c.player<0;})){txt(L"ⓘ  "+wy(Y_WR_ASSIGNHINT),mx_,yy+2,384,48,11,gray,0,false,true);yy+=52;}
   yy+=6;auto deck=onDeck();if(!deck.empty()){txt(wx(X_ONDECK),mx_,yy,380,26,15,gold,0,true);yy+=28;
    for(size_t d=0;d<deck.size()&&d<3;d++){auto&g=tour.games[deck[d]];txt(who(g.a)+L" — "+who(g.b),mx_,yy,384,24,12,ink);yy+=25;}yy+=6;}}
  vector<int> live;for(int gi=0;gi<(int)tour.games.size();gi++){auto&g=tour.games[gi];if(g.digital&&g.bout>=0&&eff(tour,g)<0)live.push_back(gi);}
  int lper=max(1,int((640-yy-34)/29)),lpages=max(1,int(live.size()+lper-1)/lper);livePage=clamp(livePage,0,lpages-1);
  txt(wx(X_NOW)+L"  ("+to_wstring(live.size())+L")",mx_,yy,380,30,16,gold,0,true);yy+=34;
  for(int k=livePage*lper;k<(int)live.size()&&k<(livePage+1)*lper;k++){int gi=live[k];auto&g=tour.games[gi];
   txt(L"⚡ "+who(g.a)+L" — "+who(g.b),mx_,yy,300,26,12,ink);orgButton(401000+gi,L"×",mx_+310,yy,34,24,false,12);yy+=29;}
  if(lpages>1){orgButton(400016,L"‹",mx_+250,646,44,30,false,14);orgButton(400017,L"›",mx_+300,646,44,30,false,14);txt(to_wstring(livePage+1)+L"/"+to_wstring(lpages),mx_+180,646,60,30,12,gray,1);}
  return;}
 // this computer joined someone else's session
 int st_=client.status;const int sk[]={X_LINK,X_CONNECTING,X_CONNECTED,X_RECONNECTING,X_LOST};
 txt(L"⚡  "+wx(sk[clamp(st_,0,4)])+(st_==2?L"  ·  "+roleName(client.role)+L"  ·  "+client.proto+(client.rtt>=0?L"  ·  "+to_wstring(client.rtt.load())+L" ms":L""):L""),x,y-4,900,30,15,st_==2?mint:gold,0,true);
 orgButton(400004,wx(X_LEAVE),1060,y-4,164,32,false,12);y+=40;
 if(client.role==R_SPECTATOR&&tour.watch!=2)gridButtons();
 if(client.role==R_PLAYER){ // the player's own dashboard: no need to leave the match to see it
  txt(wx(X_YOURMATCH),x,y,560,30,17,gold,0,true);y+=34;
  if(myPlayer<0||myPlayer>=(int)tour.players.size()){txt(wx(X_WAITHOST),x,y,560,30,14,gray);y+=34;}
  else{auto&me=tour.players[myPlayer];txt(me.name+(me.team>=0?L"  ·  "+teamName(me.team):L""),x,y,560,30,16,ink,0,true);y+=34;
   bool any=false;for(int gi:nowPlaying()){auto&g=tour.games[gi];if(g.a!=myPlayer&&g.b!=myPlayer)continue;any=true;
    txt(vx(29)+L" "+to_wstring(g.table)+L"  ·  "+wx(X_OPPONENT)+L": "+who(g.a==myPlayer?g.b:g.a)+L"  ·  "+boutLabel(g.bout)+(g.digital?L"  ⚡":L""),x,y,560,28,14,mint);y+=30;}
   if(!any){for(int gi:onDeck()){auto&g=tour.games[gi];if(g.a!=myPlayer&&g.b!=myPlayer)continue;txt(wx(X_ONDECK)+L": "+who(g.a==myPlayer?g.b:g.a)+L"  ·  "+boutLabel(g.bout),x,y,560,28,14,ink);y+=30;any=true;break;}}
   if(!any){txt(wx(X_WAITING),x,y,560,28,14,gray);y+=30;}
   y+=8;txt(wx(X_HISTORY),x,y,560,26,14,gold,0,true);y+=28;int shown=0;
   for(int gi:finished()){auto&g=tour.games[gi];if(g.a!=myPlayer&&g.b!=myPlayer)continue;if(++shown>6)break;txt(who(g.a)+L"  "+resText(eff(tour,g))+L"  "+who(g.b),x,y,560,26,12,ink);y+=26;}
   if(me.team>=0){y+=8;txt(wx(X_TEAMMATES),x,y,560,26,14,gold,0,true);y+=28;
    for(int p=0;p<(int)tour.players.size()&&y<690;p++){if(p==myPlayer||tour.players[p].team!=me.team)continue;W line=who(p);
     for(int gi:nowPlaying())if(tour.games[gi].a==p||tour.games[gi].b==p)line+=L"  ·  "+vx(29)+L" "+to_wstring(tour.games[gi].table);
     for(int gi:finished()){auto&b=tour.games[gi];if(b.a!=p&&b.b!=p)continue;line+=L"  ·  "+who(b.a)+L" "+resText(eff(tour,b))+L" "+who(b.b);break;}
     txt(line,x,y,560,24,12,ink);y+=25;}}}}
 // following a team or a player, and watching digital games where the organizer allows it
 float rx=640,ry=120;txt(wx(X_FOLLOWTEAM),rx,ry,280,28,14,gold,0,true);ry+=30;
 for(int t=0;t<(int)tour.teams.size()&&t<8;t++){orgButton(403000+t,tour.teams[t].name,rx+(t%2)*144,ry+(t/2)*32,140,28,followTeam==t,11);}
 ry+=tour.teams.empty()?0:((min<int>(8,tour.teams.size())+1)/2)*32+6;
 if(followTeam>=0&&followTeam<(int)tour.teams.size()){for(int gi:nowPlaying()){auto&g=tour.games[gi];bool ta=g.a>=0&&tour.players[g.a].team==followTeam,tb=g.b>=0&&tour.players[g.b].team==followTeam;if(!ta&&!tb)continue;
   txt(who(g.a)+L" — "+who(g.b),rx,ry,420,24,12,ink);ry+=24;if(ry>440)break;}}
 ry+=10;txt(wx(X_NOW)+L"  ⚡",rx,ry,280,28,14,gold,0,true);ry+=30;
 for(auto&[mid,L]:liveInfo){if(ry>680)break;if(mid<0||mid>=(int)tour.games.size())continue;auto&g=tour.games[mid];
  txt(who(g.seat(0))+L" — "+who(g.seat(1))+L"   "+to_wstring(L.ply)+L"  ·  "+clockShort(L.w)+L" / "+clockShort(L.b)+(L.end?L"  ·  "+resText(L.end==1?0:L.end==2?2:1):L""),rx,ry,440,28,12,ink);
  if(mid<1000&&netSide<0&&(tour.watch==0||tour.watch==1&&client.role!=R_PLAYER))orgButton(402000+mid,L"◉",rx+450,ry,40,26,netMid==mid&&netSide<0,12);ry+=30;}
}
void nameEntered(int kind,const W&text){
 if(kind==2)tourAdd(text);else if(kind==3)teamAdd(text);
 else if(kind==5){S s;for(wchar_t c:text)if(c<128)s+=char(c);lastInvite=s;if(lastAlias.empty()&&client.role!=R_SPECTATOR){openName(6);return;}joinWith(s);}
 else if(kind==6){lastAlias=clean(text,24);joinWith(lastInvite);}
}
bool linkAct(int k){ // the Link tab's buttons; true when handled
 if(k<400000||k>=410000)return false;
 if(k>=400100&&k<402000&&!hosting())return true;if(k>=402000&&k<403000&&(!linked()||netSide>=0))return true;
 if(k>=404000&&k<=404002){gridOpen(4<<(k-404000));return true;}
 if(k==400000)hostStart();else if(k==400018&&!hosting()&&!linked())host.localOnly=!host.localOnly;
 else if(k==400001||k==400002){if(k==400002)lastAlias=L"◉";openName(5);return true;}
 else if(k==400003)hostStop();else if(k==400004)netLeave();
 else if(k==400005)host.post("codes");
 else if(k==400006){if(discovery.on)discovery.withdraw();else if(host.localOnly||!discovery.announce(host.port))linkNote(X_BLOCKED);}
 else if(k==400007)host.vpn=!host.vpn;
 else if(k==400008){if(linked())netLeave();else{lastAlias=L"";S inv="kralle://127.0.0.1:"+to_string(host.port)+"/"+host.code(R_PLAYER);lastInvite=inv;openName(6);return true;}}
 else if(k==400009){if(friendlyPick[0]>0&&friendlyPick[1]>0){static int nextFriendly=100000;TC c=tcOf(timeMode);
   host.post("match "+to_string(nextFriendly++)+" "+to_string(game)+" "+to_string(friendlyPick[0])+" "+to_string(friendlyPick[1])+" -1 -1 "+to_string(c.base)+" "+to_string(c.inc)+" "+to_string(c.byo)+" 1 -");friendlyPick[0]=friendlyPick[1]=-1;}}
 else if(k>=400010&&k<=400012)clip(wide(inviteText(k-400010)));
 else if(k==400013){discovery.stopLook();discovery.look();}
 else if(k==400014)linkPage=max(0,linkPage-1);else if(k==400015)linkPage++;else if(k==400016)livePage=max(0,livePage-1);else if(k==400017)livePage++;
 else if(k>=400020&&k<400036){lock_guard<mutex> l(discovery.m);size_t i=k-400020;if(i<discovery.found.size()){lastInvite=discovery.found[i].second+" ";openName(5);}}
 else if(k>=400100&&k<401000){int idx=(k-400100)/4,a=(k-400100)%4;auto info=linkInfo();if(idx<(int)info.size()){auto&c=info[idx];
   if(a==0&&c.role==R_PLAYER){int n=tour.players.size();if(n){int p=c.player;if(p<0)for(int j=0;j<n;j++)if(!clientOf(j)&&_wcsicmp(tour.players[j].name.c_str(),c.alias.c_str())==0){host.post("assign "+to_string(c.id)+" "+to_string(j));paint();return true;}for(int step=0;step<=n;step++){p=p+1>=n?-1:p+1;if(p<0||!clientOf(p))break;}host.post("assign "+to_string(c.id)+" "+to_string(p));}}
   else if(a==1)host.post("kick "+to_string(c.id));
   else if(a==2&&c.role==R_PLAYER){if(friendlyPick[0]==c.id)friendlyPick[0]=-1;else if(friendlyPick[1]==c.id)friendlyPick[1]=-1;else if(friendlyPick[0]<=0)friendlyPick[0]=c.id;else friendlyPick[1]=c.id;}}}
 else if(k>=401000&&k<402000){int gi=k-401000;host.post("abort "+to_string(gi));if(gi<(int)tour.games.size()){Tourney next=tour;next.games[gi].digital=false;commit(next);}}
 else if(k>=402000&&k<403000){int mid=k-402000;if(netMid==mid&&netSide<0){netSend("WATCH -1");netMid=-1;}else{netSend("WATCH "+to_string(mid));
   if(mid<(int)tour.games.size()){TC tc=tcOf(tour.tm);netBegin(mid,tour.game,-1,tc.base,tc.inc,tc.byo,"-");}}}
 else if(k>=403000&&k<403100){int t=k-403000;followTeam=followTeam==t?-1:t;}
 paint();return true;
}
void linkBadge(){ // a small line above the board while this computer is linked
 if(menu||(!hosting()&&!linked())||netMid>=0&&client.status==2)return;W t;
 if(netMid>=0)t=L"⚡  "+netNames[0]+L"  —  "+netNames[1]+(netSide<0?L"   ◉":L"");
 else if(hosting())t=L"⚡  "+wx(X_HOSTINGON)+L"  ·  "+to_wstring(linkInfo().size());
 if(linked()){int s=client.status;const int sk[]={X_LINK,X_CONNECTING,X_CONNECTED,X_RECONNECTING,X_LOST};t+=(t.empty()?L"⚡  ":L"   ·   ")+wx(sk[clamp(s,0,4)])+(s==2&&client.rtt>=0?L"  "+to_wstring(client.rtt.load())+L" ms":L"");}
 txt(t,BX,64,BW,34,12,client.status==3||client.status==4?gold:mint,1,true);
}
