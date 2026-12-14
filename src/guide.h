#pragma once
// The lesson runs on the position already in Analysis. No account, history store or engine-score threshold.
int dropReason=0;
bool learning(){return game==SHOGI&&mode==2&&anaTab==1&&!practiceKind&&!quiz;}
W guideText(int col){
 static const wchar_t* rows[][7]={
 {L"Performance",L"Standard",L"Pick a piece. Then try a marked square.",L"You can't drop a pawn in a column that already has one of your own regular pawns.",L"Pawns and lances can't be dropped on the last row. Knights can't be dropped on the last two rows.",L"You can't drop a pawn to give checkmate right away.",L"Your king is in check. This drop does not protect it."},
 {L"性能",L"标准",L"选一枚棋子，再试试标出的格子。",L"如果这一纵行已经有你自己的未升变步兵，就不能再打步兵。",L"步兵和香车不能打在最后一行。桂马不能打在最后两行。",L"不能用打入步兵直接将死。",L"你的王正被将军。这次打入不能保护它。"},
 {L"效能",L"標準",L"選一枚棋子，再試試標出的格子。",L"如果這一縱行已經有你自己的未升變步兵，就不能再打步兵。",L"步兵和香車不能打在最後一行。桂馬不能打在最後兩行。",L"不能用打入步兵直接將死。",L"你的王正被將軍。這次打入不能保護它。"},
 {L"軽量",L"標準",L"駒を選んで、印のマスを試しましょう。",L"自分の成っていない歩がある筋には、歩を打てません。",L"歩と香は一番奥の段に打てません。桂は奥の2段に打てません。",L"歩を打って、すぐに詰ませることはできません。",L"玉が王手されています。この打ち駒では守れません。"},
 {L"성능",L"표준",L"말을 고른 뒤, 표시된 칸을 눌러 보세요.",L"내 승격하지 않은 보병이 이미 있는 세로줄에는 보병을 놓을 수 없습니다.",L"보병과 향차는 마지막 줄에 놓을 수 없습니다. 계마는 마지막 두 줄에 놓을 수 없습니다.",L"보병을 놓아서 바로 외통을 만들 수는 없습니다.",L"왕이 장군을 받고 있습니다. 이 말을 놓아도 왕을 지키지 못합니다."},
 {L"Mabilis",L"Karaniwan",L"Pumili ng piyesa. Saka subukan ang may markang parisukat.",L"Hindi ka makakapaglagay ng pawn sa kolum na may sarili mo nang karaniwang pawn.",L"Hindi puwedeng ilagay ang pawn at lance sa huling hanay. Hindi puwedeng ilagay ang knight sa huling dalawang hanay.",L"Hindi ka puwedeng maglagay ng pawn para mag-checkmate agad.",L"Naka-check ang hari mo. Hindi ito pinoprotektahan ng paglalagay na ito."},
 {L"Скорость",L"Обычный",L"Выберите фигуру. Затем попробуйте отмеченное поле.",L"Нельзя сбросить пешку на вертикаль, где уже есть ваша непревращённая пешка.",L"Пешку и копьё нельзя сбрасывать на последний ряд. Коня — на два последних ряда.",L"Нельзя сбросом пешки сразу поставить мат.",L"Вашему королю шах. Этот сброс его не защищает."},
 {L"Leistung",L"Standard",L"Wähle einen Stein. Dann versuch ein markiertes Feld.",L"Du darfst keinen Bauern in eine Linie einsetzen, in der schon ein eigener unbeförderter Bauer steht.",L"Bauer und Lanze dürfen nicht auf die letzte Reihe. Springer nicht auf die letzten zwei Reihen.",L"Du darfst nicht mit einem eingesetzten Bauern sofort mattsetzen.",L"Dein König steht im Schach. Dieses Einsetzen schützt ihn nicht."},
 {L"तेज़",L"सामान्य",L"मोहरा चुनें। फिर किसी चिह्नित खाने को आज़माएँ।",L"जिस खड़ी पंक्ति में आपका बिना पदोन्नति वाला प्यादा पहले से है, वहाँ प्यादा नहीं रख सकते।",L"प्यादा और भाला आख़िरी पंक्ति पर नहीं रखे जा सकते। घोड़ा आख़िरी दो पंक्तियों पर नहीं रखा जा सकता।",L"प्यादा रखकर तुरंत मात नहीं दी जा सकती।",L"आपके राजा पर शह है। यह मोहरा रखने से वह नहीं बचता।"},
 {L"Rendimiento",L"Estándar",L"Elige una pieza. Luego prueba una casilla marcada.",L"No puedes colocar un peón en una columna donde ya tienes un peón tuyo sin promover.",L"Peones y lanzas no se colocan en la última fila. Caballos no se colocan en las dos últimas.",L"No puedes colocar un peón para dar mate en ese mismo momento.",L"Tu rey está en jaque. Esta pieza colocada no lo protege."},
 {L"Performance",L"Standard",L"Choisissez une pièce. Puis essayez une case marquée.",L"Vous ne pouvez pas parachuter un pion dans une colonne où vous avez déjà un pion non promu.",L"Pions et lances ne se parachutent pas sur la dernière rangée. Cavaliers pas sur les deux dernières.",L"Vous ne pouvez pas parachuter un pion pour faire mat tout de suite.",L"Votre roi est en échec. Ce parachutage ne le protège pas."},
 {L"Desempenho",L"Padrão",L"Escolha uma peça. Depois tente uma casa marcada.",L"Você não pode colocar um peão numa coluna que já tem um peão seu sem promoção.",L"Peões e lanças não podem ser colocados na última fileira. Cavalos não podem ser colocados nas duas últimas.",L"Você não pode colocar um peão para dar mate na hora.",L"Seu rei está em xeque. Esta peça colocada não o protege."},
 {L"Kinerja",L"Standar",L"Pilih buah. Lalu coba petak bertanda.",L"Kamu tidak boleh menaruh pion di kolom yang sudah ada pion biasamu sendiri.",L"Pion dan tombak tidak boleh ditaruh di baris terakhir. Kuda tidak boleh di dua baris terakhir.",L"Kamu tidak boleh menaruh pion untuk langsung skakmat.",L"Rajamu sedang di-skak. Menaruh buah ini tidak melindunginya."}};
 return rows[lang][col];
}
int explainDrop(int hand,int to){
 if(hand<81||hand>87||to<0||to>=81||st.board[to]!='.')return 0;
 int rank=st.stm?8-to/9:to/9;
 if((hand<=82&&!rank)||(hand==83&&rank<2))return 4;
 if(hand==81){
  for(int i=to%9;i<81;i+=9)if(st.board[i]==(st.stm?'p':'P')&&!st.promoted[i])return 3;
  int target=to+(st.stm?9:-9);if(!st.check&&target>=0&&target<81&&st.board[target]==(st.stm?'K':'k'))return 5;
 }
 return st.check?6:0;
}
W studyText(){
 if(dropReason){const W terms[]={L"",L"",L"",L"二歩 · nifu",L"行き所のない駒",L"打ち歩詰め",L"王手 · ōte"};return terms[dropReason]+L"\n"+guideText(dropReason);}
 if(sel<0||sel>87)return guideText(2);
 const char *names[]={"歩 · fu","香 · kyōsha","桂 · keima","銀 · gin","金 · kin","角 · kaku","飛 · hisha","玉 · gyoku"};
 const char *up[]={"と · tokin","杏 · narikyō","圭 · narikei","全 · narigin","金 · kin","馬 · uma","龍 · ryū","王 · ō"};
 int p=sel>=81?sel-81:(int)S("PLNSGBRK").find(toupper(st.board[sel]));if(p<0||p>7)return guideText(2);
 set<int> dest;for(auto&m:st.legal)if(m.a==sel)dest.insert(m.b);
 return wide(sel<81&&st.promoted[sel]?up[p]:names[p])+(sel>=81?L"  ·  打つ":L"")+L"\n"+tr(41)+L"   "+to_wstring(dest.size());
}
