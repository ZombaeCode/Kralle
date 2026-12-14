#pragma once
// Test build only: searches for checkers and shogi exercise positions and has the engines verify them.
// Checkers: a winning multi-capture when other moves exist; an endgame of seven pieces or fewer with a clear win.
// Shogi: a forced mate whose first move is a drop (tactics) or a board move (endgames).
int generate(){
 ofstream out("generated.txt");Engines e;e.init();mt19937 rng(20261213);
 auto ask=[&](int g,S root,VS moves,int ms,State&s){Request r;r.game=g;r.root=root;r.moves=moves;r.analysis=true;r.width=1;r.budget=ms;r.serial=1;s=e.state(r);return s.end?Answer{}:e.think(r,s);};
 VS combo,ending;
 for(int game=0;game<400&&(combo.size()<6||ending.size()<6);game++){
  VS moves;State s;
  for(int ply=0;ply<90;ply++){
   Request r;r.game=TAL;r.moves=moves;s=e.state(r);if(s.end)break;
   int pieces=0;for(char c:s.board)pieces+=c!='.';
   bool multi=any_of(s.legal.begin(),s.legal.end(),[](auto&t){return count(t.id.begin(),t.id.end(),'x')>=2;});
   if((multi&&s.legal.size()>=2&&combo.size()<6)||(pieces<=7&&pieces>=4&&ending.size()<6&&ply%3==0)){
    State t;Answer a=ask(TAL,"",moves,400,t);int mine=a.score*(t.stm?-1:1);
    if(multi&&count(a.best.begin(),a.best.end(),'x')>=2&&mine>=150&&find(combo.begin(),combo.end(),t.fen)==combo.end())combo.push_back(t.fen);
    else if(pieces<=7&&mine>=250&&mine<20000&&find(ending.begin(),ending.end(),t.fen)==ending.end())ending.push_back(t.fen);
   }
   moves.push_back(s.legal[rng()%s.legal.size()].id);
  }
 }
 out<<"TAL ending\n";for(auto&f:ending)out<<f<<"\n";out<<"TAL combo\n";for(auto&f:combo)out<<f<<"\n";
 VS drop,mate;
 for(int tries=0;tries<1500&&(drop.size()<6||mate.size()<5);tries++){
  S b(81,'.');int kc=2+rng()%5;b[kc]='k';
  for(int d=0;d<2+int(rng()%2);d++){int sq=(rng()%2)*9+kc-1+rng()%3;if(sq>=0&&sq<27&&b[sq]=='.')b[sq]="gsplb"[rng()%5];}
  b[76]='K';
  for(int d=0;d<int(rng()%3);d++){int sq=18+rng()%27;if(b[sq]=='.')b[sq]="PSGNRB"[rng()%6];}
  S hand;for(int d=0;d<2+int(rng()%2);d++)hand+="GSRBN"[rng()%5];sort(hand.begin(),hand.end());
  S f;for(int r=0;r<9;r++){int empty=0;for(int c=0;c<9;c++){char x=b[r*9+c];if(x=='.'){empty++;continue;}if(empty)f+=to_string(empty);empty=0;f+=x;}if(empty)f+=to_string(empty);if(r<8)f+='/';}
  f+="["+hand+"] w - - 0 1";
  State s;Answer a;try{a=ask(SHOGI,f,{},300,s);}catch(...){e.rules.close();e.last=-1;continue;}
  if(s.end||a.best.empty()||a.score<29000||any_of(s.legal.begin(),s.legal.end(),[&](auto&t){return t.b==kc;}))continue; // a forced mate for the first player, king not already en prise
  if(a.best[1]=='@'&&drop.size()<6)drop.push_back(f);else if(a.best[1]!='@'&&mate.size()<5)mate.push_back(f);
 }
 out<<"SHOGI mate\n";for(auto&f:mate)out<<f<<"\n";out<<"SHOGI drop\n";for(auto&f:drop)out<<f<<"\n";
 return 0;
}
