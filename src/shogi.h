#pragma once
// Standard shogi files. Kralle's engine coordinates: file letters a..i are files 9..1, rank digits 1..9 are ranks i..a.
// USI/SFEN: files 1..9 as digits, ranks a..i as letters, b = sente (first player) to move.
// KIF (UTF-8 .kifu, Shift_JIS .kif) and CSA (V2.2) carry full-board positions and moves.
S usiSquare(char f,char r){return S(1,char('0'+9-(f-'a')))+char('a'+9-(r-'0'));}
S fairySquare(char f,char r){return S(1,char('a'+9-(f-'0')))+char('0'+9-(r-'a'));}
S usiOf(const S&id){ // engine id → USI move
 if(id.size()>=4&&id[1]=='@')return S(1,char(toupper(id[0])))+"*"+usiSquare(id[2],id[3]);
 if(id.size()<4)return id;S u=usiSquare(id[0],id[1])+usiSquare(id[2],id[3]);if(id.back()=='+')u+='+';return u;
}
S fairyOf(const S&u){ // USI move → engine id
 if(u.size()>=4&&u[1]=='*')return S(1,char(toupper(u[0])))+"@"+fairySquare(u[2],u[3]);
 if(u.size()<4||!isdigit((unsigned char)u[0]))return u;S id=fairySquare(u[0],u[1])+fairySquare(u[2],u[3]);if(u.back()=='+')id+='+';return id;
}
const S shogiStart="lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] w - - 0 1";
S sfenOf(const S&fen){ // engine position → SFEN
 auto v=split(fen);if(v.size()<2)return "";S b=v[0],hand="-";size_t k=b.find('[');
 if(k!=S::npos){S h=b.substr(k+1,b.size()-k-2);b=b.substr(0,k);if(!h.empty()){hand.clear();for(char c:S("RBGSNLPrbgsnlp")){int n=count(h.begin(),h.end(),c);if(n>1)hand+=to_string(n);if(n)hand+=c;}}}
 return b+" "+(v[1]=="w"?"b":"w")+" "+hand+" 1";
}
S fenOfSfen(const S&s){ // SFEN → engine position, or "" if it is not one
 auto v=split(s);if(!v.empty()&&v[0]=="sfen")v.erase(v.begin());if(v.size()<3||(v[1]!="b"&&v[1]!="w"))return "";
 S hand;if(v[2]!="-"){int n=0;for(char c:v[2]){if(isdigit((unsigned char)c)){n=n*10+(c-'0');continue;}hand+=S(max(1,n),c);n=0;}}
 return v[0]+"["+hand+"] "+(v[1]=="b"?"w":"b")+" - - 0 1";
}
const char* kanjiRank[]={"一","二","三","四","五","六","七","八","九"};
const char* wideDigit[]={"１","２","３","４","５","６","７","８","９"};
S kanjiPiece(char p,bool prom){
 static const char* plain[]={"歩","香","桂","銀","金","角","飛","玉"},*up[]={"と","成香","成桂","成銀","金","馬","龍","玉"};
 int i=(int)S("PLNSGBRK").find(char(toupper(p)));return i<0?"?":prom?up[i]:plain[i];
}
S csaPiece(char p,bool prom){
 static const char* plain[]={"FU","KY","KE","GI","KI","KA","HI","OU"},*up[]={"TO","NY","NK","NG","KI","UM","RY","OU"};
 int i=(int)S("PLNSGBRK").find(char(toupper(p)));return i<0?"??":prom?up[i]:plain[i];
}
int boardIndex(char f,char r){return (9-(r-'0'))*9+(f-'a');} // engine square → index (row 0 = rank a, column 0 = file 9)
S handicapName(const S&r){
 if(r.empty()||r==shogiStart)return "平手";
 static const pair<const char*,const char*> h[]={{"lnsgkgsn1/","香落ち"},{"lnsgkgsnl/1r7/","角落ち"},{"lnsgkgsnl/7b1/","飛車落ち"},{"lnsgkgsnl/9/","二枚落ち"},{"1nsgkgsn1/","四枚落ち"},{"2sgkgs2/","六枚落ち"}};
 for(auto&x:h)if(r.rfind(x.first,0)==0&&r.find(" b ")!=S::npos)return x.second;return "";
}
S csaBoard(const State&s){
 S t;for(int r=0;r<9;r++){t+="P"+to_string(r+1);for(int c=0;c<9;c++){char p=s.board[r*9+c];t+=p=='.'?" * ":S(isupper((unsigned char)p)?"+":"-")+csaPiece(p,s.promoted[r*9+c]);}t+="\n";}
 for(int side=0;side<2;side++){S h;for(char c:s.hand)if(bool(islower((unsigned char)c))==bool(side))h+="00"+csaPiece(c,false);if(!h.empty())t+=S(side?"P-":"P+")+h+"\n";}
 return t+(s.stm?"-\n":"+\n");
}
S kifText(){
 auto p=mainline();p.erase(p.begin());S t="#KIF version=2.0 encoding=UTF-8\n";
 S name=handicapName(root);
 if(!name.empty())t+="手合割："+name+"\n";
 else{t+="手合割：平手\n";const State&s=tree[0].snap; // a set-up position as a board diagram
  S hand[2];for(char c:s.hand){int side=islower((unsigned char)c)?1:0;hand[side]+=kanjiPiece(c,false);}
  t+="後手の持駒："+(hand[1].empty()?S("なし"):hand[1])+"\n  ９ ８ ７ ６ ５ ４ ３ ２ １\n+---------------------------+\n";
  for(int r=0;r<9;r++){t+="|";for(int c=0;c<9;c++){char x=s.board[r*9+c];t+=x=='.'?" ・":S(islower((unsigned char)x)?"v":" ")+kanjiPiece(x,s.promoted[r*9+c]);}t+=S("|")+kanjiRank[r]+"\n";}
  t+="+---------------------------+\n先手の持駒："+(hand[0].empty()?S("なし"):hand[0])+"\n";if(s.stm)t+="後手番\n";}
 t+="手数----指手---------消費時間--\n";int n=0;S prevTo;
 for(int i:p){auto&m=tree[i].m;auto&before=tree[tree[i].parent].snap;S id=m.id;n++;char line[16];snprintf(line,16,"%4d ",n);t+=line;
  S to=id[1]=='@'?id.substr(2,2):id.substr(2,2);int f=9-(to[0]-'a'),r=10-(to[1]-'0');
  t+=to==prevTo?S("同　"):S(wideDigit[f-1])+kanjiRank[r-1];prevTo=to;
  if(id[1]=='@'){t+=kanjiPiece(id[0],false)+"打";}
  else{int from=boardIndex(id[0],id[1]);t+=kanjiPiece(before.board[from],before.promoted[from]);if(id.back()=='+')t+="成";
   t+="("+to_string(9-(id[0]-'a'))+to_string(10-(id[1]-'0'))+")";}
  t+="\n";}
 return t;
}
S csaText(){
 auto p=mainline();p.erase(p.begin());S t="V2.2\nN+\nN-\n";
 t+=root.empty()?"PI\n+\n":csaBoard(tree[0].snap);
 for(int i:p){auto&m=tree[i].m;auto&before=tree[tree[i].parent].snap;S id=m.id;t+=before.stm?"-":"+";
  S to=S(1,char('0'+9-(id[2]-'a')))+char('0'+10-(id[3]-'0'));
  if(id[1]=='@')t+="00"+to+csaPiece(id[0],false);
  else{int from=boardIndex(id[0],id[1]);t+=S(1,char('0'+9-(id[0]-'a')))+char('0'+10-(id[1]-'0'))+to+csaPiece(before.board[from],before.promoted[from]||id.back()=='+');}
  t+="\n";}
 return t;
}
// Reading. Moves become engine ids; a CSA move names the piece after moving, so promotion is decided on the board
// when the move is played ("csa:" prefix, see csaResolve).
S csaResolve(const S&token){
 if(token.rfind("csa:",0)!=0)return token;S id=token.substr(4,4),code=token.substr(8);
 if(id[1]=='@')return id;int from=boardIndex(id[0],id[1]);
 bool promoted=code=="TO"||code=="NY"||code=="NK"||code=="NG"||code=="UM"||code=="RY";
 return promoted&&from>=0&&from<81&&!st.promoted[from]?id+"+":id;
}
bool readCsa(const S&text,S&fen,VS&moves){
 S rows[9];S hands[2];bool board=false,even=false;int side=0;
 istringstream in(text);S line;
 while(getline(in,line)){while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();if(line.empty()||line[0]=='\''||line[0]=='$'||line[0]=='N'||line[0]=='V'||line[0]=='T')continue;
  if(line.rfind("PI",0)==0){even=true;continue;}
  if(line.size()>=2&&line[0]=='P'&&line[1]>='1'&&line[1]<='9'){board=true;rows[line[1]-'1']=line.substr(2);continue;}
  if(line.rfind("P+",0)==0||line.rfind("P-",0)==0){hands[line[1]=='-']+=line.substr(2);continue;}
  if(line=="+"||line=="-"){side=line=="-";continue;}
  if((line[0]=='+'||line[0]=='-')&&line.size()>=7){S m=line.substr(1,6);if(!isdigit((unsigned char)m[0]))continue;
   S to=fairySquare(m[2],char('a'+m[3]-'1'));
   if(m.substr(0,2)=="00"){static const S codes[]={"FU","KY","KE","GI","KI","KA","HI"};for(int k=0;k<7;k++)if(m.substr(4,2)==codes[k])moves.push_back(S(1,"PLNSGBR"[k])+"@"+to);}
   else moves.push_back("csa:"+fairySquare(m[0],char('a'+m[1]-'1'))+to+m.substr(4,2));
   if(moves.size()>2000)return false;continue;}
  if(line[0]=='%')break;}
 if(even||!board){fen="";return true;}
 static const S codes[]={"FU","KY","KE","GI","KI","KA","HI","OU","TO","NY","NK","NG","UM","RY"};const char* letter="PLNSGBRKPLNSBR";
 S b;for(int r=0;r<9;r++){int empty=0;S&row=rows[r];
  for(int c=0;c<9;c++){S cell=row.size()>=size_t(c*3+3)?row.substr(c*3,3):" * ";if(cell[0]!='+'&&cell[0]!='-'){empty++;continue;}
   int k=-1;for(int j=0;j<14;j++)if(cell.substr(1,2)==codes[j])k=j;if(k<0)return false;
   if(empty)b+=to_string(empty);empty=0;if(k>=8)b+='+';char p=letter[k];b+=cell[0]=='+'?p:char(tolower(p));}
  if(empty)b+=to_string(empty);if(r<8)b+='/';}
 S hand;for(int s=0;s<2;s++)for(size_t i=0;i+3<hands[s].size()+1;i+=4){S code=hands[s].substr(i+2,2);for(int j=0;j<7;j++)if(code==codes[j])hand+=s?char(tolower(letter[j])):letter[j];}
 fen=b+"["+hand+"] "+(side?"b":"w")+" - - 0 1";return true;
}
bool readKif(const S&text,S&fen,VS&moves){
 auto from=[](const S&s,size_t at){return s.compare(at,3,"")==0;};(void)from;
 const char* kanjiDigits[]={"一","二","三","四","五","六","七","八","九"};
 istringstream in(text);S line,prev;fen="";
 static const pair<const char*,const char*> handicaps[]={{"香落ち","lnsgkgsn1/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"},{"角落ち","lnsgkgsnl/1r7/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"},{"飛車落ち","lnsgkgsnl/7b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"},{"二枚落ち","lnsgkgsnl/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"},{"四枚落ち","1nsgkgsn1/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"},{"六枚落ち","2sgkgs2/9/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL[] b - - 0 1"}};
 while(getline(in,line)){while(!line.empty()&&(line.back()=='\r'))line.pop_back();
  if(line.rfind("手合割",0)==0){for(auto&h:handicaps)if(line.find(h.first)!=S::npos)fen=h.second;continue;}
  size_t i=0;while(i<line.size()&&line[i]==' ')i++;size_t d=i;while(d<line.size()&&isdigit((unsigned char)line[d]))d++;
  if(d==i||d>=line.size()||line[d]!=' ')continue;S rest=line.substr(d+1);while(!rest.empty()&&rest[0]==' ')rest.erase(0,1);
  S to;size_t k=0;
  if(rest.compare(0,3,"同")==0){to=prev;k=3;while(rest.compare(k,3,"　")==0)k+=3;}
  else{int f=-1,r=-1;for(int j=0;j<9;j++){if(rest.compare(0,3,wideDigit[j])==0)f=j+1;if(rest.compare(3,3,kanjiDigits[j])==0)r=j+1;}
   if(f<0||r<0){if(rest.find("投了")!=S::npos||rest.find("詰み")!=S::npos||rest.find("中断")!=S::npos)break;continue;}
   to=S(1,char('a'+9-f))+char('0'+9-r+1-1+0);to[1]=char('0'+(10-r));k=6;}
  if(to.empty())return false;prev=to;
  S tail=rest.substr(k);size_t open=tail.find('(');
  if(tail.find("打")!=S::npos){static const char* names[]={"歩","香","桂","銀","金","角","飛"};int p=-1;for(int j=0;j<7;j++)if(tail.compare(0,3,names[j])==0)p=j;if(p<0)return false;moves.push_back(S(1,"PLNSGBR"[p])+"@"+to);}
  else if(open!=S::npos&&open+3<tail.size()){char ff=tail[open+1],rr=tail[open+2];S name=tail.substr(0,open);
   bool promote=name.size()>=3&&name.compare(name.size()-3,3,"成")==0&&!(name.size()>=6&&name.compare(name.size()-6,6,"不成")==0)&&name!="成";
   if(name.rfind("成",0)==0&&name.size()==6)promote=false; // 成香 成桂 成銀 are piece names, not promotions
   if(name.size()==9&&name.rfind("成",0)==0)promote=true;
   moves.push_back(S(1,char('a'+9-(ff-'0')))+char('0'+(10-(rr-'0')))+to+(promote?"+":""));}
  else return false; // a move that cannot be read: the file is truncated or not KIF
  if(moves.size()>2000)return false;}
 return true;
}
S shogiFileText(const W&path){
 auto ends=[&](const wchar_t*e){size_t n=wcslen(e);return path.size()>=n&&_wcsicmp(path.c_str()+path.size()-n,e)==0;};
 if(ends(L".csa"))return csaText();
 if(ends(L".kifu"))return "\xef\xbb\xbf"+kifText();
 if(ends(L".kif")){S u=kifText();W w=wide(u);int n=WideCharToMultiByte(932,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);S s(n,0);WideCharToMultiByte(932,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);
  size_t a=s.find("encoding=UTF-8");if(a!=S::npos)s.replace(a,14,"encoding=Shift_JIS");return s;}
 return "";
}
