/*
 * ╔══════════════════════════════════════════════════════╗
 * ║           DASAI MOCHI CLONE  —  v1.8                ║
 * ║      ESP32 C3 Mini  +  SSD1306 OLED 128x64          ║
 * ║                                                      ║
 * ║  OLED:   SCL→GPIO19  SDA→GPIO18  VCC→3.3V  GND→GND ║
 * ║  Botão:  GPIO3→btn   GND→btn                        ║
 * ║  Switch: GPIO2→sw    GND→sw                         ║
 * ║  Buzzer: GPIO4→+     GND→-                          ║
 * ║  MPU:    SCL→GPIO19  SDA→GPIO18  VCC→3.3V  GND→GND ║
 * ║          AD0→GND (endereço 0x68)                    ║
 * ╚══════════════════════════════════════════════════════╝
 *
 * Bibliotecas: Adafruit SSD1306, GFX, MPU6050, BusIO
 *
 * Otimizações v1.8:
 *   - agora passado como parâmetro em todas as funções
 *   - emReacaoMovimento eliminado → eMovimento() substitui
 *   - tick reduzido para uint16_t
 *   - MAX_NOTAS reduzido para 10
 *   - Serial prints sob #define DEBUG
 *   - lerSwitch e lerBotao recebem agora
 *   - resetEstado() centraliza reset de variáveis
 *   - nuvemCoracoes[] declarada static const
 */

// ── Debug (comentar para produção) ───────────────────────
#define DEBUG

#ifdef DEBUG
  #define LOG(x)   Serial.println(x)
  #define LOGF(x)  Serial.print(x)
#else
  #define LOG(x)
  #define LOGF(x)
#endif

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// ── Display ──────────────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
#define OLED_ADDRESS  0x3C
#define SDA_PIN        18
#define SCL_PIN        19

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Adafruit_MPU6050 mpu;
bool mpuOK = false;

// ── Pinos ────────────────────────────────────────────────
#define BTN_PIN     3
#define SW_PIN      2
#define BUZZER_PIN  4

// ── Notas ────────────────────────────────────────────────
#define NOTE_C4   262
#define NOTE_D4   294
#define NOTE_E4   330
#define NOTE_F4   349
#define NOTE_G4   392
#define NOTE_A4   440
#define NOTE_B4   494
#define NOTE_C5   523
#define NOTE_D5   587
#define NOTE_E5   659
#define NOTE_F5   698
#define NOTE_G5   784
#define NOTE_A5   880
#define NOTE_REST   0

// ── Posições base da cara ────────────────────────────────
#define OE_X  44
#define OD_X  84
#define OY    26
#define OL_R   9
#define BX    64
#define BY    47

// ════════════════════════════════════════════════════════
//  EXPRESSÕES & ESTADOS
// ════════════════════════════════════════════════════════
enum Expressao : uint8_t {
  IDLE = 0, FELIZ, TRISTE, SURPRESO, BRAVO,
  SONOLENTO, PISCANDO, CARINHO, OLA, ADEUS,
  CURVA_DIR, CURVA_ESQ, TRAVAGEM, ACELERACAO, SOLAVANCO,
  NUM_EXPRESSOES
};

enum EstadoMochi : uint8_t { DESLIGADO, A_LIGAR, LIGADO, A_DESLIGAR };
enum FaseLigar   : uint8_t { FASE_SPLASH, FASE_OLA };

// ── Protótipos ───────────────────────────────────────────
void ativarReacao(Expressao expr, unsigned long duracaoMs, unsigned long agora);
void ativarReacaoMovimento(Expressao expr, unsigned long duracaoMs, unsigned long agora);
void lerMPU(unsigned long agora);
void lerSwitch(unsigned long agora);
void lerBotao(unsigned long agora);
void atualizaSequenciaLigar(unsigned long agora);
void atualizaSequenciaDesligar(unsigned long agora);
void resetEstado(unsigned long agora);

// ════════════════════════════════════════════════════════
//  BUZZER — NÃO BLOQUEANTE
// ════════════════════════════════════════════════════════
struct Nota { uint16_t freq; uint16_t duracao; };
#define MAX_NOTAS 10

Nota          filaNota[MAX_NOTAS];
uint8_t       filaTamanho  = 0;
uint8_t       filaIndex    = 0;
unsigned long notaTimer    = 0;
bool          tocandoFila  = false;

void agendaNota(uint16_t freq, uint16_t duracao) {
  if (filaTamanho < MAX_NOTAS)
    filaNota[filaTamanho++] = { freq, duracao };
}

void iniciaSequencia() {
  filaTamanho = 0; filaIndex = 0;
  tocandoFila = true; notaTimer = millis();
}

void atualizaBuzzer(unsigned long agora) {
  if (!tocandoFila) return;
  if (filaIndex >= filaTamanho) {
    noTone(BUZZER_PIN); tocandoFila = false; return;
  }
  Nota n = filaNota[filaIndex];
  if (filaIndex == 0 && agora == notaTimer) {
    if (n.freq == NOTE_REST) noTone(BUZZER_PIN);
    else tone(BUZZER_PIN, n.freq);
  } else if (agora - notaTimer >= n.duracao) {
    filaIndex++; notaTimer = agora;
    if (filaIndex < filaTamanho) {
      Nota p = filaNota[filaIndex];
      if (p.freq == NOTE_REST) noTone(BUZZER_PIN);
      else tone(BUZZER_PIN, p.freq);
    }
  }
}

// ── Melodias ─────────────────────────────────────────────
void melodiaArranque() {
  iniciaSequencia();
  agendaNota(NOTE_C5,120); agendaNota(NOTE_E5,120);
  agendaNota(NOTE_G5,120); agendaNota(NOTE_E5,100);
  agendaNota(NOTE_C5,100); agendaNota(NOTE_G5,180);
  agendaNota(NOTE_REST,60);agendaNota(NOTE_E5,100);
  agendaNota(NOTE_G5,100); agendaNota(NOTE_C5,200);
}

void melodiaDormir() {
  iniciaSequencia();
  agendaNota(NOTE_G4,200); agendaNota(NOTE_E4,200);
  agendaNota(NOTE_C4,200); agendaNota(NOTE_REST,100);
  agendaNota(NOTE_D4,150); agendaNota(NOTE_C4,350);
}

void melodiaAdeus() {
  iniciaSequencia();
  agendaNota(NOTE_G5,120); agendaNota(NOTE_E5,120);
  agendaNota(NOTE_C5,120); agendaNota(NOTE_REST,80);
  agendaNota(NOTE_A4,150); agendaNota(NOTE_G4,150);
  agendaNota(NOTE_REST,80);agendaNota(NOTE_E4,300);
}

void somToque()     { iniciaSequencia(); agendaNota(NOTE_C4,80);  agendaNota(NOTE_G5,140); }
void somTravagem()  { iniciaSequencia(); agendaNota(NOTE_A5,60);  agendaNota(NOTE_G5,60);  agendaNota(NOTE_F5,60); agendaNota(NOTE_E5,60); agendaNota(NOTE_REST,40); agendaNota(NOTE_C4,200); }
void somAceleracao(){ iniciaSequencia(); agendaNota(NOTE_C4,80);  agendaNota(NOTE_E4,70);  agendaNota(NOTE_G4,70); agendaNota(NOTE_C5,70); agendaNota(NOTE_E5,150); }
void somSolavanco() { iniciaSequencia(); agendaNota(NOTE_G4,50);  agendaNota(NOTE_REST,30); agendaNota(NOTE_C4,150); }
void somCurva()     { iniciaSequencia(); agendaNota(NOTE_E5,80);  agendaNota(NOTE_REST,40); agendaNota(NOTE_E5,80); }

void somCarinho() {
  iniciaSequencia();
  agendaNota(NOTE_E5,110); agendaNota(NOTE_REST,60);
  agendaNota(NOTE_E5,110); agendaNota(NOTE_REST,130);
  agendaNota(NOTE_E5,110); agendaNota(NOTE_REST,60);
  agendaNota(NOTE_E5,110);
}


// ════════════════════════════════════════════════════════
//  ESTADO GERAL
// ════════════════════════════════════════════════════════
uint16_t      tick             = 0;
unsigned long lastFrameTime    = 0;
const uint8_t FRAME_DELAY      = 40;

Expressao     exprAtual        = IDLE;
unsigned long trocaAutoTimer   = 0;
unsigned long reacaoTimer      = 0;
unsigned long reacaoDuracao    = 0;
bool          emReacao         = false;

const unsigned long TROCA_AUTO   = 6000;
const unsigned long TEMPO_TRISTE = 5000;
const unsigned long TEMPO_DORMIR = 10000;

unsigned long ultimaInteracao  = 0;
bool          estaDormindo     = false;
bool          somDormirTocado  = false;

uint8_t       swEstado         = HIGH;
uint8_t       swEstadoAnterior = HIGH;
unsigned long swDebounceTimer  = 0;
const uint8_t SW_DEBOUNCE      = 80;

EstadoMochi   estadoMochi      = DESLIGADO;
FaseLigar     faseLigar        = FASE_SPLASH;
unsigned long estadoTimer      = 0;
bool          melodiaADTocada  = false;

uint8_t       btnEstado         = HIGH;
uint8_t       btnEstadoAnterior = HIGH;
unsigned long ultimoPressTime   = 0;
uint8_t       clickCount        = 0;
unsigned long lastDebounceTime  = 0;
const uint16_t DUPLO_CLICK_JANELA = 400;
const uint8_t  DEBOUNCE           = 50;

#define LIMIAR_CURVA      0.3f
#define LIMIAR_TRAVAGEM   0.6f
#define LIMIAR_ACELERACAO 0.7f
#define LIMIAR_SOLAVANCO  0.9f

unsigned long  ultimaLeituraMPU  = 0;
unsigned long  cooldownMovimento = 0;
const uint16_t INTERVALO_MPU     = 50;
const uint16_t COOLDOWN_MS       = 1500;


// ════════════════════════════════════════════════════════
//  OLHOS
// ════════════════════════════════════════════════════════
void olhoNormal(int cx, int cy, int r, bool pisca) {
  if (pisca) { display.drawFastHLine(cx-r,cy,r*2,WHITE); return; }
  display.fillCircle(cx,cy,r,WHITE);
  display.fillCircle(cx+1,cy+1,r-3,BLACK);
  display.fillCircle(cx+2,cy-2,2,WHITE);
}
void olhoFeliz(int cx, int cy, int r) {
  display.drawCircle(cx,cy+r,r,WHITE);
  display.fillRect(cx-r-1,cy+r,(r+1)*2,r+2,BLACK);
}
void olhoTriste(int cx, int cy, int r) {
  display.drawCircle(cx,cy-r+2,r,WHITE);
  display.fillRect(cx-r-1,cy-r*2+2,(r+1)*2,r,BLACK);
}
void olhoSurpreso(int cx, int cy, int r) {
  display.fillCircle(cx,cy,r,WHITE);
  display.fillCircle(cx,cy,r-4,BLACK);
  display.fillCircle(cx+2,cy-2,2,WHITE);
}
void olhoBravo(int cx, int cy, int r, bool esq) {
  display.fillCircle(cx,cy,r,WHITE);
  display.fillCircle(cx,cy,r-3,BLACK);
  display.fillCircle(cx+2,cy-2,2,WHITE);
  if (esq) display.drawLine(cx-r,cy-r-2,cx+r,cy-r+3,WHITE);
  else     display.drawLine(cx-r,cy-r+3,cx+r,cy-r-2,WHITE);
}
void olhoSonolento(int cx, int cy, int r) {
  display.fillCircle(cx,cy,r,WHITE);
  display.fillRect(cx-r-1,cy-r-1,(r+1)*2,r+1,BLACK);
  display.fillCircle(cx,cy+1,r-3,BLACK);
}
void olhoPiscando(int cx, int cy, int r) { display.drawFastHLine(cx-r,cy,r*2,WHITE); }
void olhoCoracao(int cx, int cy, int s) {
  display.fillCircle(cx-s/2,cy-s/4,s/2,WHITE);
  display.fillCircle(cx+s/2,cy-s/4,s/2,WHITE);
  for (int i=0;i<=s;i++) { int lw=s-i+s/2; if(lw>0) display.drawFastHLine(cx-lw/2,cy+i/2,lw,WHITE); }
}
void olhoAssustado(int cx, int cy, int r) {
  display.fillCircle(cx,cy,r,WHITE);
  display.fillCircle(cx,cy,r-2,BLACK);
  display.fillCircle(cx,cy,2,WHITE);
}

// ════════════════════════════════════════════════════════
//  BOCA
// ════════════════════════════════════════════════════════
void bocaSorriso(int cx, int cy, int r)  { display.drawCircle(cx,cy-r,r,WHITE); display.fillRect(cx-r-1,cy-r*2-1,(r+1)*2,r+1,BLACK); }
void bocaTriste(int cx, int cy, int r)   { display.drawCircle(cx,cy+r,r,WHITE); display.fillRect(cx-r-1,cy+r,(r+1)*2,r+1,BLACK); }
void bocaReta(int cx, int cy, int w)     { display.drawFastHLine(cx-w/2,cy,w,WHITE); }
void bocaSurpresa(int cx, int cy)        { display.drawCircle(cx,cy,5,WHITE); }
void bocaBravo(int cx, int cy, int r)    { display.drawCircle(cx,cy+r+2,r,WHITE); display.fillRect(cx-r-1,cy+r+2,(r+1)*2,r+1,BLACK); }
void bocaSusto(int cx, int cy)           { display.drawCircle(cx,cy,6,WHITE); display.fillCircle(cx,cy,4,BLACK); }
void bocaSorrisoGrande(int cx, int cy)   {
  display.drawCircle(cx,cy-10,10,WHITE);
  display.fillRect(cx-11,cy-20,23,10,BLACK);
  display.fillRect(cx-7,cy-11,14,5,WHITE);
  display.drawFastVLine(cx,cy-11,5,BLACK);
}

// ════════════════════════════════════════════════════════
//  DETALHES
// ════════════════════════════════════════════════════════
void lagrima(int cx, int cy) {
  int oy=(tick/3)%16; if(oy<14) display.fillCircle(cx,cy+oy,2,WHITE);
}
void zzz(int x, int y) {
  int off=(tick/5)%18; display.setTextSize(1); display.setTextColor(WHITE);
  if(off<16){display.setCursor(x,   y-off);   display.print("z");}
  if(off<12){display.setCursor(x+5, y-7-off); display.print("Z");}
  if(off< 7){display.setCursor(x+11,y-14-off);display.print("Z");}
}
void raiva(int x, int y) {
  if((tick/8)%2){display.setTextSize(1);display.setTextColor(WHITE);display.setCursor(x,y);display.print("!!");}
}
void maoAcenar(int x, int y, bool dir) {
  int wave=(int)(sin(tick*0.15)*5.0), bx=dir?x+10:x-10;
  display.drawLine(x,y,bx,y-8+wave,WHITE);
  display.fillCircle(bx,y-10+wave,4,WHITE);
  display.drawPixel(bx-2,y-14+wave,WHITE);
  display.drawPixel(bx,  y-15+wave,WHITE);
  display.drawPixel(bx+2,y-14+wave,WHITE);
}
void textoOla() {
  if((tick/10)%2==0){display.setTextSize(1);display.setTextColor(WHITE);display.setCursor(52,56);display.print("OLA!");}
}
void textoAdeus() {
  if((tick/10)%2==0){display.setTextSize(1);display.setTextColor(WHITE);display.setCursor(46,56);display.print("ADEUS");}
}
void capacete(int cx, int cy) {
  display.fillRoundRect(cx-16,cy-18,32,16,6,WHITE);
  display.fillRect(cx-12,cy-8,24,6,BLACK);
  display.drawFastHLine(cx-12,cy-8,24,WHITE);
  display.fillRoundRect(cx-13,cy-16,26,10,4,BLACK);
}
void linhasVelocidade() {
  int off=(tick*3)%20;
  for(int i=0;i<4;i++){int y=15+i*12,len=10+i*4;display.drawFastHLine(off-len,y,len,WHITE);display.drawFastHLine(SCREEN_WIDTH-off,y,len,WHITE);}
}
void linhasImpacto(int cx, int cy) {
  if(tick%6<3){
    display.drawLine(cx-20,cy-20,cx-10,cy-10,WHITE); display.drawLine(cx+20,cy-20,cx+10,cy-10,WHITE);
    display.drawLine(cx-22,cy,   cx-12,cy,   WHITE); display.drawLine(cx+22,cy,   cx+12,cy,   WHITE);
  }
}

struct Coracao { int8_t x,y; uint8_t fase; };
static const Coracao nuvemCoracoes[6] = {{38,4,0},{52,0,8},{64,2,4},{76,0,12},{90,4,6},{64,10,2}};

void desenhaCoracao(int cx, int cy, int s) {
  if(s<2) return;
  display.fillCircle(cx-s/2,cy,s/2,WHITE); display.fillCircle(cx+s/2,cy,s/2,WHITE);
  for(int i=0;i<=s;i++){int lw=(s*2)-i*2; if(lw>0) display.drawFastHLine(cx-lw/2,cy+i,lw,WHITE);}
}
void nuvemDeCoracoes() {
  for(int i=0;i<6;i++){
    int s=4+(int)(sin((tick+nuvemCoracoes[i].fase)*0.12)*1.5);
    int dy=(int)(sin((tick+nuvemCoracoes[i].fase)*0.08)*2.0);
    desenhaCoracao(nuvemCoracoes[i].x,nuvemCoracoes[i].y+dy,s);
  }
}


// ════════════════════════════════════════════════════════
//  CENAS
// ════════════════════════════════════════════════════════
void cenaIdle() {
  bool pisca=(tick%120>115); int b=(int)(sin(tick*0.08)*1.5);
  display.clearDisplay();
  olhoNormal(OE_X,OY+b,OL_R,pisca); olhoNormal(OD_X,OY+b,OL_R,pisca); bocaReta(BX,BY+b,12);
}
void cenaFeliz() {
  int b=abs((int)(sin(tick*0.12)*4.0)); display.clearDisplay();
  olhoFeliz(OE_X,OY-b/2,OL_R); olhoFeliz(OD_X,OY-b/2,OL_R); bocaSorriso(BX,BY-b/2,10);
  display.drawCircle(OE_X-12,OY+10-b/2,5,WHITE); display.drawCircle(OD_X+12,OY+10-b/2,5,WHITE);
}
void cenaTriste() {
  display.clearDisplay();
  olhoTriste(OE_X,OY,OL_R); olhoTriste(OD_X,OY,OL_R); bocaTriste(BX,BY,9);
  lagrima(OE_X,OY+OL_R+2); lagrima(OD_X,OY+OL_R+2);
}
void cenaSurpreso() {
  int pop=abs((int)(sin(tick*0.2)*2.0)); display.clearDisplay();
  olhoSurpreso(OE_X,OY,OL_R+pop/2); olhoSurpreso(OD_X,OY,OL_R+pop/2); bocaSurpresa(BX,BY);
}
void cenaBravo() {
  int shake=(tick%4<2)?1:-1; display.clearDisplay();
  olhoBravo(OE_X+shake,OY,OL_R,true); olhoBravo(OD_X+shake,OY,OL_R,false);
  bocaBravo(BX+shake,BY,8); raiva(104,8);
}
void cenaSonolento() {
  int nod=(int)(sin(tick*0.03)*3.0); display.clearDisplay();
  olhoSonolento(OE_X,OY+nod/2,OL_R); olhoSonolento(OD_X,OY+nod/2,OL_R);
  bocaReta(BX,BY+nod/2,10); zzz(92,18);
}
void cenaPiscando() {
  bool pd=(tick%30<8); display.clearDisplay();
  olhoNormal(OE_X,OY,OL_R,false);
  if(pd) olhoPiscando(OD_X,OY,OL_R); else olhoNormal(OD_X,OY,OL_R,false);
  bocaSorriso(BX,BY,10); display.drawCircle(OD_X+12,OY+10,5,WHITE);
}
void cenaCarinho() {
  int b=(int)(sin(tick*0.1)*2.0); display.clearDisplay();
  nuvemDeCoracoes(); olhoCoracao(OE_X,OY+b,8); olhoCoracao(OD_X,OY+b,8);
  bocaSorrisoGrande(BX,BY+b+4);
  display.drawCircle(OE_X-13,OY+12+b,5,WHITE); display.drawCircle(OD_X+13,OY+12+b,5,WHITE);
}
void cenaOla() {
  int b=abs((int)(sin(tick*0.1)*3.0)); display.clearDisplay();
  olhoFeliz(OE_X,OY-b/2,OL_R); olhoFeliz(OD_X,OY-b/2,OL_R);
  bocaSorrisoGrande(BX,BY-b/2+2);
  display.drawCircle(OE_X-12,OY+10-b/2,5,WHITE); display.drawCircle(OD_X+12,OY+10-b/2,5,WHITE);
  maoAcenar(OD_X+14,OY+4,true); textoOla();
}
void cenaAdeus() {
  display.clearDisplay();
  olhoTriste(OE_X,OY,OL_R); olhoTriste(OD_X,OY,OL_R); bocaTriste(BX,BY,9);
  lagrima(OE_X,OY+OL_R+2); maoAcenar(OD_X+14,OY+4,true); textoAdeus();
}
void cenaCurva(int dir) {
  int ox=(14+(int)(sin(tick*0.1)*3.0))*(dir>0?1:-1); display.clearDisplay();
  olhoAssustado(OE_X+ox,OY,OL_R); olhoAssustado(OD_X+ox,OY,OL_R); bocaSusto(BX+ox,BY);
  display.setTextSize(2); display.setTextColor(WHITE);
  if(dir>0){display.setCursor(108,24);display.print(">");}
  else     {display.setCursor(4,  24);display.print("<");}
}
void cenaTravagem() {
  int shake=(tick%3<1)?1:(tick%3<2)?-1:0; display.clearDisplay();
  capacete(BX+shake,12);
  olhoAssustado(OE_X+shake,OY+6,OL_R-1); olhoAssustado(OD_X+shake,OY+6,OL_R-1);
  bocaSusto(BX+shake,BY+4);
  if((tick/4)%2==0){
    display.drawFastHLine(0,  20,18,WHITE); display.drawFastHLine(110,20,18,WHITE);
    display.drawFastHLine(0,  44,18,WHITE); display.drawFastHLine(110,44,18,WHITE);
  }
}
void cenaAceleracao() {
  int b=abs((int)(sin(tick*0.15)*3.0)); display.clearDisplay();
  linhasVelocidade(); olhoFeliz(OE_X,OY-b,OL_R); olhoFeliz(OD_X,OY-b,OL_R);
  bocaSorrisoGrande(BX,BY-b+2);
  display.drawCircle(OE_X-12,OY+10-b,4,WHITE); display.drawCircle(OD_X+12,OY+10-b,4,WHITE);
}
void cenaSolavanco() {
  int salto=abs((int)(sin(tick*0.25)*8.0)); display.clearDisplay();
  linhasImpacto(BX,OY-salto);
  olhoSurpreso(OE_X,OY-salto,OL_R+1); olhoSurpreso(OD_X,OY-salto,OL_R+1);
  bocaSurpresa(BX,BY-salto);
  if((tick/3)%2==0){
    display.fillCircle(BX-15,58,2,WHITE); display.fillCircle(BX,60,2,WHITE);
    display.fillCircle(BX+15,58,2,WHITE);
  }
}


// ════════════════════════════════════════════════════════
//  GESTÃO DE REAÇÕES
// ════════════════════════════════════════════════════════
bool eMovimento(Expressao e) {
  return e==CURVA_DIR||e==CURVA_ESQ||e==TRAVAGEM||e==ACELERACAO||e==SOLAVANCO;
}

void ativarReacao(Expressao expr, unsigned long duracaoMs, unsigned long agora) {
  if (emReacao && eMovimento(exprAtual)) return;
  exprAtual=expr; emReacao=true; reacaoTimer=agora; reacaoDuracao=duracaoMs; tick=0;
}

void ativarReacaoMovimento(Expressao expr, unsigned long duracaoMs, unsigned long agora) {
  exprAtual=expr; emReacao=true; reacaoTimer=agora; reacaoDuracao=duracaoMs; tick=0;
  cooldownMovimento=agora+COOLDOWN_MS; ultimaInteracao=agora;
}

void resetEstado(unsigned long agora) {
  exprAtual=IDLE; emReacao=false; estaDormindo=false; somDormirTocado=false;
  clickCount=0; btnEstado=HIGH; btnEstadoAnterior=HIGH;
  ultimoPressTime=agora; lastDebounceTime=agora;
  ultimaInteracao=agora; trocaAutoTimer=agora;
  tick=0; noTone(BUZZER_PIN); tocandoFila=false;
}


// ════════════════════════════════════════════════════════
//  MPU-6050
// ════════════════════════════════════════════════════════
void lerMPU(unsigned long agora) {
  if (!mpuOK || estaDormindo) return;
  if (agora-ultimaLeituraMPU < INTERVALO_MPU) return;
  ultimaLeituraMPU=agora;
  if (agora < cooldownMovimento) return;

  sensors_event_t a,g,temp;
  mpu.getEvent(&a,&g,&temp);
  float ax=a.acceleration.x/9.8f;
  float ay=a.acceleration.y/9.8f;
  float az=a.acceleration.z/9.8f;

  #ifdef DEBUG
  Serial.print("ax:"); Serial.print(ax,2);
  Serial.print(" ay:"); Serial.print(ay,2);
  Serial.print(" az:"); Serial.println(az,2);
  #endif

  if(ay < -LIMIAR_TRAVAGEM)   { somTravagem();  ativarReacaoMovimento(TRAVAGEM,  2500,agora); LOG("→ TRAVAGEM");   return; }
  if(ay >  LIMIAR_ACELERACAO) { somAceleracao();ativarReacaoMovimento(ACELERACAO,2000,agora); LOG("→ ACELERACAO");  return; }
  if(abs(az) > LIMIAR_SOLAVANCO){ somSolavanco();ativarReacaoMovimento(SOLAVANCO,1800,agora); LOG("→ SOLAVANCO");  return; }
  if(ax >  LIMIAR_CURVA)      { somCurva();     ativarReacaoMovimento(CURVA_DIR, 1500,agora); LOG("→ CURVA DIR");  return; }
  if(ax < -LIMIAR_CURVA)      { somCurva();     ativarReacaoMovimento(CURVA_ESQ, 1500,agora); LOG("→ CURVA ESQ");  return; }
}


// ════════════════════════════════════════════════════════
//  SWITCH & BOTÃO
// ════════════════════════════════════════════════════════
void lerSwitch(unsigned long agora) {
  uint8_t leitura=digitalRead(SW_PIN);
  if(leitura!=swEstadoAnterior) swDebounceTimer=agora;
  swEstadoAnterior=leitura;
  if((agora-swDebounceTimer)<SW_DEBOUNCE) return;
  if(leitura==swEstado) return;
  swEstado=leitura;

  if(swEstado==LOW && estadoMochi==DESLIGADO) {
    estadoMochi=A_LIGAR; faseLigar=FASE_SPLASH;
    estadoTimer=agora; melodiaADTocada=false;
    resetEstado(agora);
    display.clearDisplay(); display.setTextColor(WHITE); display.setTextSize(1);
    display.setCursor(22,22); display.print("DASAI MOCHI");
    display.setCursor(47,36); display.print("v1.8");
    display.display(); LOG("A ligar...");
  } else if(swEstado==HIGH && estadoMochi==LIGADO) {
    estadoMochi=A_DESLIGAR; estadoTimer=agora;
    exprAtual=ADEUS; emReacao=false; melodiaADTocada=false; tick=0;
    LOG("A desligar...");
  }
}

void lerBotao(unsigned long agora) {
  if(estadoMochi!=LIGADO) return;
  uint8_t leitura=digitalRead(BTN_PIN);
  if(leitura!=btnEstadoAnterior) lastDebounceTime=agora;
  if((agora-lastDebounceTime)<DEBOUNCE){btnEstadoAnterior=leitura;return;}

  if(leitura==LOW && btnEstado==HIGH) {
    clickCount++; ultimoPressTime=agora; ultimaInteracao=agora;
    if(estaDormindo){
      estaDormindo=false; somDormirTocado=false; emReacao=false;
      ativarReacao(FELIZ,3000,agora); LOG("Acordou!"); clickCount=0;
    }
  }
  btnEstado=btnEstadoAnterior=leitura;

  if(!estaDormindo && clickCount>0 && (agora-ultimoPressTime)>DUPLO_CLICK_JANELA) {
    if(clickCount==1){ somToque();   emReacao=false; ativarReacao(FELIZ,  3000,agora); LOG("→ FELIZ");  }
    else             { somCarinho(); emReacao=false; ativarReacao(CARINHO,4000,agora); LOG("→ CARINHO");}
    clickCount=0;
  }
}


// ════════════════════════════════════════════════════════
//  SEQUÊNCIAS LIGAR / DESLIGAR
// ════════════════════════════════════════════════════════
void atualizaSequenciaLigar(unsigned long agora) {
  if(faseLigar==FASE_SPLASH && (agora-estadoTimer)>2200) {
    faseLigar=FASE_OLA; estadoTimer=agora; exprAtual=OLA; tick=0;
    display.clearDisplay(); display.display(); melodiaArranque();
  } else if(faseLigar==FASE_OLA && (agora-estadoTimer)>3000) {
    estadoMochi=LIGADO; cooldownMovimento=agora+3000;
    resetEstado(agora); LOG("Ligado!");
  }
}

void atualizaSequenciaDesligar(unsigned long agora) {
  if(!melodiaADTocada && (agora-estadoTimer)>500){melodiaADTocada=true; melodiaAdeus();}
  if(melodiaADTocada && !tocandoFila && (agora-estadoTimer)>3500){
    display.clearDisplay(); display.display();
    noTone(BUZZER_PIN); estadoMochi=DESLIGADO; LOG("Desligado!");
  }
}


// ════════════════════════════════════════════════════════
//  SETUP & LOOP
// ════════════════════════════════════════════════════════
void setup() {
  #ifdef DEBUG
  Serial.begin(115200);
  #endif
  Wire.begin(SDA_PIN,SCL_PIN);
  pinMode(BTN_PIN,INPUT_PULLUP);
  pinMode(SW_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN,OUTPUT);

  if(!display.begin(SSD1306_SWITCHCAPVCC,OLED_ADDRESS)){LOG("ERRO: SSD1306!"); while(true);}

  mpuOK=mpu.begin();
  if(mpuOK){
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
    LOG("MPU-6050 OK");
  } else { LOG("MPU-6050 nao encontrado"); }

  display.clearDisplay(); display.display();
  swEstado=swEstadoAnterior=digitalRead(SW_PIN);
  estadoMochi=DESLIGADO;
  randomSeed(analogRead(0));
}

void loop() {
  unsigned long agora=millis();

  lerSwitch(agora);
  lerBotao(agora);
  atualizaBuzzer(agora);

  if(estadoMochi==A_LIGAR)    atualizaSequenciaLigar(agora);
  if(estadoMochi==A_DESLIGAR) atualizaSequenciaDesligar(agora);

  if(estadoMochi==LIGADO) {
    unsigned long semInteracao=agora-ultimaInteracao;
    lerMPU(agora);

    if(!emReacao) {
      if(semInteracao>=TEMPO_DORMIR && !estaDormindo){
        estaDormindo=true; somDormirTocado=false; exprAtual=SONOLENTO; tick=0; LOG("→ DORMINDO");
      } else if(estaDormindo && !somDormirTocado){
        somDormirTocado=true; melodiaDormir();
      } else if(semInteracao>=TEMPO_TRISTE && !estaDormindo){
        if(exprAtual!=TRISTE){exprAtual=TRISTE; tick=0;}
      } else if(!estaDormindo && semInteracao<TEMPO_TRISTE){
        if(agora-trocaAutoTimer>TROCA_AUTO){
          trocaAutoTimer=agora;
          const Expressao opcoes[]={IDLE,SURPRESO,BRAVO,PISCANDO};
          exprAtual=opcoes[random(4)]; tick=0;
        }
      }
    }

    if(emReacao && (agora-reacaoTimer)>reacaoDuracao){
      emReacao=false; exprAtual=IDLE; ultimaInteracao=agora; tick=0;
    }
  }

  if(agora-lastFrameTime<FRAME_DELAY) return;
  lastFrameTime=agora;
  if(estadoMochi==DESLIGADO) return;
  if(estadoMochi==A_LIGAR && faseLigar==FASE_SPLASH) return;

  switch(exprAtual){
    case IDLE:       cenaIdle();       break;
    case FELIZ:      cenaFeliz();      break;
    case TRISTE:     cenaTriste();     break;
    case SURPRESO:   cenaSurpreso();   break;
    case BRAVO:      cenaBravo();      break;
    case SONOLENTO:  cenaSonolento();  break;
    case PISCANDO:   cenaPiscando();   break;
    case CARINHO:    cenaCarinho();    break;
    case OLA:        cenaOla();        break;
    case ADEUS:      cenaAdeus();      break;
    case CURVA_DIR:  cenaCurva(1);     break;
    case CURVA_ESQ:  cenaCurva(-1);    break;
    case TRAVAGEM:   cenaTravagem();   break;
    case ACELERACAO: cenaAceleracao(); break;
    case SOLAVANCO:  cenaSolavanco();  break;
    default:         cenaIdle();       break;
  }

  display.display();
  tick++;
}
