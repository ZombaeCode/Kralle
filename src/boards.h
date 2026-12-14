#pragma once
// All Boards shares only referee-generated positions. The projector has no organizer controls.
vector<int> gridIds;
struct GridTile{S key;ImagePtr bitmap;};
map<int,GridTile> grids;
bool canProject(){return hosting()||(linked()&&client.role==R_SPECTATOR&&tour.watch!=2);}
void gridButtons(){
 txt(wx(X_ALL)+L" · "+wx(X_BOARDS),36,684,215,32,14,gold,0,true);
 for(int i=0;i<3;i++)orgButton(404000+i,to_wstring(4<<i),260+72*i,684,64,32,gridCount==(4<<i),15);
}
void gridOpen(int count){
 if(count&&!canProject())return;
 gridCount=count;gridPage=0;gridSolo=-1;grids.clear();
 if(count){menu=8;spectator=true;specTurn=now();}
 paint();
}
bool gridKey(int k){
 if(k==VK_ESCAPE){if(gridSolo<0)return false;gridSolo=-1;}
 else if(k==VK_LEFT||k==VK_RIGHT){gridPage=max(0,gridPage+(k==VK_RIGHT?1:-1));gridSolo=-1;}
 else if(k=='4'||k=='8'||k=='6'){gridOpen(k=='4'?4:k=='8'?8:16);}
 else if(k==VK_RETURN&&gridIds.size())gridSolo=gridSolo<0?gridIds.front():-1;
 paint();return true;
}
bool gridPick(int x,int y){
 if(gridSolo>=0){gridSolo=-1;paint();return true;}
 int cols=gridCount==4?2:4,rows=gridCount/cols;
 if(y<64||x<12||x>=1248||y>=796)return false;
 int i=(y-64)*rows/732*cols+(x-12)*cols/1236;
 if(i<(int)gridIds.size()){gridSolo=gridIds[i];paint();}return true;
}
void miniBoard(int id,const Mini&b,float x,float y,int side){
 int n=b.game==SHOGI?9:8;float d=float(side)/n;
 auto&tile=grids[id];S key=to_string(side)+"-"+to_string(b.game)+to_string(symbols)+b.board+b.prom;
 if(key!=tile.key){
  tile.bitmap=make_unique<G::Bitmap>(side,side,PixelFormat32bppPARGB);
  G::Graphics canvas(tile.bitmap.get());auto before=g;g=&canvas;
  for(int i=0;i<n*n;i++){int j=b.game==TAL?n*n-1-i:i;float u=d*(j%n),v=d*(j/n);
   box(u,v,d+1,d+1,b.game==SHOGI?0xe6c394:((i/n+i%n)%2?0x575455:0xead8b7));
   if(b.game==SHOGI)border(u,v,d,d,0x856641);
   piece(b.game,b.board[i],b.prom[i]=='1',u,v,d);}
  g=before;tile.key=std::move(key);
 }
 g->DrawImage(tile.bitmap.get(),(int)roundf(x),(int)roundf(y),side,side);
}
bool drawGrid(float w){
 if(!canProject())return false;
 map<int,Mini> view;if(hosting()){lock_guard<mutex> l(boardLock);view=localBoards;}else view=remoteBoards;
 for(auto it=view.begin();it!=view.end();)if(it->first<0||it->first>=(int)tour.games.size()||!tour.games[it->first].digital)it=view.erase(it);else ++it;
 if(!view.count(gridSolo))gridSolo=-1;
 int pages=max(1,((int)view.size()+gridCount-1)/gridCount);gridPage=min(gridPage,pages-1);
 box(0,0,w,810,bg);sigil(38,31,20);
 txt((tour.title.empty()?vx(21):tour.title)+L"   /   "+wx(X_NOW)+L"   "+to_wstring(view.size()),76,8,w-230,46,20,ink,0,true);
 txt(to_wstring(gridPage+1)+L" / "+to_wstring(pages),w-148,8,120,46,18,mint,2,true);
 if(view.empty())txt(wx(X_WAITING),80,300,w-160,80,26,gray,1);
 int cols=gridSolo>=0?1:gridCount==4?2:4,rows=gridSolo>=0?1:gridCount/cols;
 float cw=(w-24)/cols,ch=732.f/rows;
 vector<int> ids;int offset=0;
 for(auto&[id,b]:view){
  if(gridSolo>=0?id!=gridSolo:offset++/gridCount!=gridPage)continue;
  int i=ids.size();ids.push_back(id);
  float x=12+i%cols*cw,y=64+i/cols*ch;
  int n=b.game==SHOGI?9:8,side=max(n*6,n*int(min(ch-20,cw*.62f)/n));
  auto&match=tour.games[id];float tx=x+side+18,tw=cw-side-28;
  box(x+3,y+3,cw-6,ch-6,panel);miniBoard(id,b,x+10,y+(ch-side)/2,side);
  txt(L"#"+to_wstring(match.table)+L"  "+boutLabel(match.bout),tx,y+6,tw,22,13,gold,0,true);
  for(int s=0;s<2;s++){
   int p=match.seat(s);float ty=y+ch*(s?.56f:.19f);
   int tm=p>=0&&p<(int)tour.players.size()?tour.players[p].team:-1;
   if(tm>=0){C c=teamColors[tour.teams[tm].color];box(tx-5,ty,3,ch*.27f,c);txt(teamName(tm),tx,ty,tw,16,12,gray);}
   txt(who(p),tx,ty+16,tw,ch*.12f,min(24.f,ch*.09f),s==b.side?mint:ink,0,true);
   long long left=b.ms[s]-(b.run&&b.side==s?now()-b.at:0);
   txt(tour.tm?clockShort(left):L"∞",tx,ty+16+ch*.12f,tw,ch*.115f,min(24.f,ch*.085f),s==b.side?gold:gray);
  }
  if(b.game==SHOGI)txt(wide(b.hand),tx,y+ch-23,tw,17,12,ink);
 }
 for(auto it=grids.begin();it!=grids.end();)if(find(ids.begin(),ids.end(),it->first)==ids.end())it=grids.erase(it);else ++it;
 if(menu==8)gridIds=ids;return true;
}
