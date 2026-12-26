// Columns follow languages.mjs. Limit each line to twenty 8px cells.
export const words = {
  legs: 'TWO LEGS|コートこうたい|코트 교대|交換場地|IDA Y VUELTA',
  add: 'TOTAL POINTS WIN|ごうけいてんでしょうぶ|합산 점수로 승부|總分高者獲勝|SUMA LOS PUNTOS',
  quit: 'B QUIT|B やめる|B 종료|B 離開|B SALIR',
  won: 'YOU WIN!|かち!|승리!|勝利!|¡GANASTE!',
  lost: 'YOU LOSE|まけ|패배|落敗|PERDISTE',
  draw: 'DRAW|ひきわけ|무승부|平手|EMPATE',
  restart: 'A ROUND 1|A さいしょ|A 처음부터|A 第一場|A RONDA 1',
  next: 'A NEXT|A つぎへ|A 다음|A 下一場|A SIGUE',
  title: 'A TITLE|A タイトルへ|A 타이틀|A 回標題|A INICIO',
  credits: 'A CREDITS|A スタッフ|A 제작진|A 製作名單|A CRÉDITOS',
  original: 'ORIGINAL 1997|げんさく 1997|원작 1997|原作 1997|ORIGINAL 1997',
  studio: 'SACHISOFT/SAWAYAKAN',
  programmers: 'PROGRAMMERS',
  creator: 'SATOSHI TAKENOUCHI',
  web: 'WEB',
  author: 'KYUTAE LEE',
  port: 'GAME BOY 2026',
  developer: 'Leopoldo Pla @lpla',
  swap: 'SWITCH SIDES!|コートこうたい!|코트 교대!|交換場地!|¡CAMBIO DE LADO!',
  right: 'PLAY ON THE RIGHT|つぎは みぎがわ|이번에는 오른쪽|這次換右邊|AHORA A LA DERECHA',
  total: 'TOTAL|ごうけい|합계|總分|TOTAL',
  you: 'YOU|きみ|나|你|TÚ',
  cpu: 'CPU',
  first: '1P',
  second: '2P',
  other: 'RIVAL|あいて|상대|對手|RIVAL',
  left: 'PLAY ON THE LEFT|つぎは ひだりがわ|이번에는 왼쪽|這次換左邊|AHORA A LA IZQUIERDA',
  cup: 'FIVE WINS!|5にんぬき!|5승 달성!|五連勝!|¡CINCO VICTORIAS!',
  match: 'MATCH|しあい|경기|比賽|PARTIDO',
  // Each line leads into the next match, from noon through the final.
  noon: 'THE BEACH FILLS UP|ビーチは おおにぎわ|해변에 모인 사람들|海灘熱鬧起來了|SE LLENA LA PLAYA',
  sunset: 'THE CROWD CHEERS!|ゆうひに だいかんせい|노을 속의 함성|夕陽下的歡呼聲|¡TODOS TE ANIMAN!',
  dusk: 'ONE WIN TO THE FINAL|あと1しょうで けっしょう|결승까지 한 번 더|再贏一場進決賽|CASI EN LA FINAL',
  night: 'MOONLIT FINAL|つきよの けっしょう|달빛 아래 결승전|月下決賽|FINAL BAJO LA LUNA',
  champion: 'BEACH CHAMPION!|ビーチのチャンピオン!|해변의 챔피언!|海灘冠軍!|¡LA COPA ES TUYA!',
};
for (const [key, s] of Object.entries(words)) {
  const parts = s.split('|');
  if (![1, 5].includes(parts.length)) throw Error(key);
  words[key] = parts.length === 1 ? Array(5).fill(s) : parts;
}
