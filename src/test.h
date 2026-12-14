int tests(){
 ofstream log("test.log");try{
 Engines e;e.init();log<<"Tal initialized "<<egdb_max_pieces()<<endl;
 for(int g:{0,1,2}){
  Request r;r.game=g;r.budget=150;auto s=e.state(r);
  log<<g<<" legal "<<s.legal.size()<<" "<<s.fen<<endl;require(s.legal.size()==(g==0?20:g==1?7:30));
  if(g==TAL){require(perft(e.p,7)==179740);log<<"perft7 pass"<<endl;}
  for(int j=0;j<3;j++){auto a=e.think(r,s);log<<a.best<<" "<<a.score<<endl;require(s.find(a.best)>=0);
   r.moves.push_back(a.best);s=e.state(r);require(s.stm==((j+1)%2));}
 }
 Request r;r.moves={"f2f3","e7e5","g2g4","d8h4"};require(e.state(r).end==2);
 r.moves={"e2e4","a7a6","e4e5","d7d5"};require(e.state(r).find("e5d6")>=0);
 r.moves={"e2e4","e7e5","g1f3","b8c6","f1e2","g8f6"};require(e.state(r).find("e1g1")>=0);
 r.moves={"g1f3","g8f6","f3g1","f6g8","g1f3","g8f6","f3g1","f6g8"};{auto t=e.state(r);require(t.end==0&&t.claim&&t.legal.size()==20);} // FIDE 9.2: threefold is a claim, not an automatic end
 r.moves.pop_back();require(!e.state(r).claim);r.moves.clear();
 r.root="4k3/8/8/8/8/8/3R4/4K3 w - - 100 90";{auto t=e.state(r);require(t.end==0&&t.claim);}r.root="4k3/8/8/8/8/8/3R4/4K3 w - - 99 90";require(!e.state(r).claim);r.root.clear();
 log<<"mate ep castle, threefold and fifty-move claims pass"<<endl;
 r.game=SHOGI;r.moves={"c3c4","g7g6","b2h8+","b8h8"};auto s=e.state(r);log<<s.fen<<endl;
 require(s.hand.find('B')!=S::npos&&s.find("B@e5")>=0);
 log<<"shogi capture and drop pass"<<endl;
 r.game=TAL;r.moves={};r.root="B:W14,23:B9";s=e.state(r);log<<s.fen<<" "<<s.legal.at(0).id<<endl;require(s.legal.size()==1&&s.legal[0].via.size()==2);
 r.root="B:W26,27:B22";s=e.state(r);log<<s.fen<<" "<<s.legal.at(0).id<<endl;
 require(s.legal[0].via.size()==1);r.moves={s.legal[0].id};s=e.state(r);require(s.board.find('K')!=S::npos);
 r.moves.clear();r.root="B:W30:B25";require(e.state(r).end==0);
 r.root="B:W29,30:B25";require(e.state(r).end==2);
 log<<"crown and blocked pass"<<endl;
 // A legal king-only cycle. A threefold claim has a prospective witness. There is no automatic draw.
 r.root="B:WK32:BK1";r.moves.clear();
 for(int i=0;i<80;i++){
  r.moves.push_back(VS{"1-5","32-28","5-1","28-32"}[i%4]);auto z=e.state(r);require(!z.end);
  if(i==6)require(z.claim&&z.proof=="28-32"&&z.drawCause==6);
  if(i==78)require(z.drawCause!=7);
  if(i==79)require(z.drawCause==7&&z.claim);
 }
 r.root="B:WK32:BK1,10";r.moves.push_back("10-14");require(!e.state(r).claim&&e.reversible==0);
 log<<"WCDF intended repeat, 79/80, man reset PASS"<<endl;r.moves.clear();
 r.game=CHESS;r.root="4k3/P7/8/8/8/8/8/4K3 w - - 0 1";s=e.state(r);
 for(char c:S("qrbn"))require(s.find(S("a7a8")+c)>=0);
 r.root="7k/5Q2/6K1/8/8/8/8/8 b - - 0 1";require(e.state(r).end==3);
 r.root="4k3/8/8/8/8/8/8/4K3 w - - 0 1";require(e.state(r).end==3);
 r.root="4k3/8/8/8/8/8/3R4/4K3 w - - 99 90";s=e.state(r);require(!s.end&&!s.claim&&s.drawCause==101&&s.find(s.proof)>=0);
 r.root.clear();r.moves={"g1f3","g8f6","f3g1","f6g8","g1f3","g8f6","f3g1"};s=e.state(r);require(!s.end&&!s.claim&&s.drawCause==100&&s.proof=="f6g8");r.moves.clear();
 log<<"FIDE intended move claims pass"<<endl;
 log<<"promotion stalemate material pass"<<endl;
 r.game=SHOGI;r.root="4k4/P8/9/9/9/9/3P5/9/4K4[P] w - - 0 1";
 s=e.state(r);require(s.find("P@d6")<0&&s.find("P@b6")>=0&&s.find("a8a9")<0&&s.find("a8a9+")>=0);
 r.root="3lkl3/3p1p3/4G4/9/9/9/9/9/4K4[P] w - - 0 1";
 s=e.state(r);require(s.find("P@e8")<0&&s.find("P@a8")>=0);
 log<<"nifu forced promotion and illegal pawn mate pass"<<endl;
 r.root="+R+BGSKSG2/PPPPP4/9/9/9/9/9/9/k8[RB] w - - 0 1";s=e.state(r);require(!s.end&&declarable(s,0)&&!declarable(s,1));
 r.root="+R+BGSKSG2/PPPP5/9/9/9/9/9/9/k8[RB] w - - 0 1";s=e.state(r);require(declarable(s,0)); // ten pieces, 28 points
 r.root="+R+BGSKSG2/PPP6/9/9/9/9/9/9/k8[RB] w - - 0 1";s=e.state(r);require(!declarable(s,0)); // nine pieces
 r.root="+R+BGSKSG2/PPPP5/9/9/9/9/9/9/k8[R] w - - 0 1";s=e.state(r);require(!declarable(s,0)); // 23 points
 r.root="+R+BGS1SG2/PPPPP4/9/9/9/9/9/9/k3K4[RB] w - - 0 1";s=e.state(r);require(!declarable(s,0)); // king outside the camp
 log<<"entering-king declaration (27-point rule) pass"<<endl;
 r.root="4k4/9/4R4/9/9/9/9/9/K8[] b - - 0 1";r.moves.clear();for(int i=0;i<3;i++)for(S u:{"e9f9","e7f7","f9e9","f7e7"})r.moves.push_back(u); // the rook checks every time
 {auto t=e.state(r);log<<"perpetual end "<<t.end<<" cause "<<t.cause<<endl;require(t.end==2&&t.cause==105);}
 r.root="4k4/9/9/9/9/9/9/9/K3R4[] b - - 0 1";r.moves.clear();for(int i=0;i<3;i++)for(S u:{"e9f9","e1d1","f9e9","d1e1"})r.moves.push_back(u); // no checks: fourfold is a draw
 {auto t=e.state(r);require(t.end==3&&t.cause!=105);}r.moves.clear();r.root.clear();
 log<<"shogi perpetual check loses for the checking side, plain fourfold draws pass"<<endl;
 log<<"PASS"<<endl;return 0;
 }catch(exception&x){log<<"FAIL "<<x.what()<<endl;return 1;}catch(...){log<<"FAIL"<<endl;return 1;}
}
