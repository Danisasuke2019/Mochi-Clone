/*
 * ╔══════════════════════════════════════════════════════╗
 * ║           DASAI MOCHI CLONE  —  v1.7                ║
 * ║      ESP32 C3 Mini  +  SSD1306 OLED 128x64          ║
 * ║                                                      ║
 * ║  Ligações:                                           ║
 * ║    OLED VCC  →  3.3V      OLED GND  →  GND          ║
 * ║    OLED SCL  →  GPIO 19   OLED SDA  →  GPIO 18      ║
 * ║                                                      ║
 * ║  Botão toque (simula TTP223):                        ║
 * ║    btn1:2.l  →  GPIO 3    btn1:1.l  →  GND          ║
 * ║                                                      ║
 * ║  Interruptor deslize:                                ║
 * ║    sw1:1  →  GPIO 2       sw1:2  →  GND             ║
 * ║                                                      ║
 * ║  Buzzer passivo:                                     ║
 * ║    BUZZER +  →  GPIO 4    BUZZER -  →  GND          ║
 * ║                                                      ║
 * ║  MPU-6050 (I2C partilhado com OLED):                 ║
 * ║    VCC  →  3.3V           GND  →  GND               ║
 * ║    SCL  →  GPIO 19        SDA  →  GPIO 18           ║
 * ║    AD0  →  GND  (endereço 0x68)                      ║
 * ╚══════════════════════════════════════════════════════╝
 *
 * Reações de condução (prioridade sobre toque):
 *   Curva direita   → cara desloca para direita + olhos assustados
 *   Curva esquerda  → cara desloca para esquerda + olhos assustados
 *   Travagem brusca → capacete + cara assustada + som
 *   Aceleração      → cara animada/feliz + som
 *   Solavanco       → cara surpreendida + som
 *
 * Bibliotecas necessárias:
 *   - Adafruit SSD1306
 *   - Adafruit GFX
 *   - Adafruit MPU6050
 *   - Adafruit BusIO (dependência do MPU6050)
 */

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

// ── Pinos ────────────────────────────────────────────────
#define BTN_PIN        3
#define SW_PIN         2
#define BUZZER_PIN     4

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
//  EXPRESSÕES
// ════════════════════════════════════════════════════════
enum Expressao {
  IDLE = 0,
  FELIZ,
  TRISTE,
  SURPRESO,
  BRAVO,
  SONOLENTO,
  PISCANDO,
  CARINHO,
  OLA,
  ADEUS,
  CURVA_DIR,      // cara desloca direita + olhos assustados
  CURVA_ESQ,      // cara desloca esquerda + olhos assustados
  TRAVAGEM,       // capacete + cara assustada
  ACELERACAO,     // cara animada/feliz com linhas de velocidade
  SOLAVANCO,      // cara surpreendida + salto
  NUM_EXPRESSOES
};

// ── Protótipos ───────────────────────────────────────────
void ativarReacao(Expressao expr, unsigned long duracaoMs);
void ativarReacaoMovimento(Expressao expr, unsigned long duracaoMs, unsigned long agora);
void lerMPU(unsigned long agora);

// ════════════════════════════════════════════════════════
//  BUZZER — NÃO BLOQUEANTE
// ════════════════════════════════════════════════════════
struct Nota { int freq; int duracao; };
#define MAX_NOTAS 14

Nota          filaNota[MAX_NOTAS];
int           filaTamanho  = 0;
int           filaIndex    = 0;
unsigned long notaTimer    = 0;
bool          tocandoFila  = false;

void agendaNota(int freq, int duracao) {
  if (filaTamanho < MAX_NOTAS)
    filaNota[filaTamanho++] = { freq, duracao };
}

void iniciaSequencia() {
  filaTamanho = 0;
  filaIndex   = 0;
  tocandoFila = true;
  notaTimer   = millis();
}

void atualizaBuzzer() {
  if (!tocandoFila) return;
  unsigned long agora = millis();
  if (filaIndex >= filaTamanho) {
    noTone(BUZZER_PIN);
    tocandoFila = false;
    return;
  }
  Nota n = filaNota[filaIndex];
  if (filaIndex == 0 && agora - notaTimer == 0) {
    if (n.freq == NOTE_REST) noTone(BUZZER_PIN);
    else tone(BUZZER_PIN, n.freq);
    notaTimer = agora;
  } else if (agora - notaTimer >= (unsigned long)n.duracao) {
    filaIndex++;
    notaTimer = agora;
    if (filaIndex < filaTamanho) {
      Nota prox = filaNota[filaIndex];
      if (prox.freq == NOTE_REST) noTone(BUZZER_PIN);
      else tone(BUZZER_PIN, prox.freq);
    }
  }
}

// ── Melodias ─────────────────────────────────────────────

void melodiaArranque() {
  iniciaSequencia();
  agendaNota(NOTE_C5,  120); agendaNota(NOTE_E5,  120);
  agendaNota(NOTE_G5,  120); agendaNota(NOTE_E5,  100);
  agendaNota(NOTE_C5,  100); agendaNota(NOTE_G5,  180);
  agendaNota(NOTE_REST, 60); agendaNota(NOTE_E5,  100);
  agendaNota(NOTE_G5,  100); agendaNota(NOTE_C5,  200);
}

void melodiaDormir() {
  iniciaSequencia();
  agendaNota(NOTE_G4,  200); agendaNota(NOTE_E4,  200);
  agendaNota(NOTE_C4,  200); agendaNota(NOTE_REST,100);
  agendaNota(NOTE_D4,  150); agendaNota(NOTE_C4,  350);
}

void somToque() {
  iniciaSequencia();
  agendaNota(NOTE_C4, 80); agendaNota(NOTE_G5, 140);
}

void somCarinho() {
  iniciaSequencia();
  agendaNota(NOTE_E5,  110); agendaNota(NOTE_REST, 60);
  agendaNota(NOTE_E5,  110); agendaNota(NOTE_REST,130);
  agendaNota(NOTE_E5,  110); agendaNota(NOTE_REST, 60);
  agendaNota(NOTE_E5,  110);
}

void melodiaAdeus() {
  iniciaSequencia();
  agendaNota(NOTE_G5,  120); agendaNota(NOTE_E5,  120);
  agendaNota(NOTE_C5,  120); agendaNota(NOTE_REST, 80);
  agendaNota(NOTE_A4,  150); agendaNota(NOTE_G4,  150);
  agendaNota(NOTE_REST, 80); agendaNota(NOTE_E4,  300);
}

// Som de travagem — freio brusco, tom descendente rápido
void somTravagem() {
  iniciaSequencia();
  agendaNota(NOTE_A5,   60);
  agendaNota(NOTE_G5,   60);
  agendaNota(NOTE_F5,   60);
  agendaNota(NOTE_E5,   60);
  agendaNota(NOTE_REST, 40);
  agendaNota(NOTE_C4,  200);
}

// Som de aceleração — ascendente animado
void somAceleracao() {
  iniciaSequencia();
  agendaNota(NOTE_C4,  80);
  agendaNota(NOTE_E4,  70);
  agendaNota(NOTE_G4,  70);
  agendaNota(NOTE_C5,  70);
  agendaNota(NOTE_E5, 150);
}

// Som de solavanco — impacto curto
void somSolavanco() {
  iniciaSequencia();
  agendaNota(NOTE_G4,   50);
  agendaNota(NOTE_REST, 30);
  agendaNota(NOTE_C4,  150);
}

// Som de curva — dois bips rápidos
void somCurva() {
  iniciaSequencia();
  agendaNota(NOTE_E5,   80);
  agendaNota(NOTE_REST, 40);
  agendaNota(NOTE_E5,   80);
}


// ════════════════════════════════════════════════════════
//  ESTADO GERAL
// ════════════════════════════════════════════════════════
unsigned long tick          = 0;
unsigned long lastFrameTime = 0;
const int     FRAME_DELAY   = 40;

Expressao     exprAtual        = IDLE;
Expressao     exprAnterior     = IDLE;
unsigned long trocaAutoTimer   = 0;
unsigned long reacaoTimer      = 0;
unsigned long reacaoDuracao    = 0;
bool          emReacao         = false;
bool          emReacaoMovimento = false; // flag separada para movimento
const unsigned long TROCA_AUTO = 6000;

unsigned long ultimaInteracao    = 0;
const unsigned long TEMPO_TRISTE =  5000;
const unsigned long TEMPO_DORMIR = 10000;
bool          estaDormindo       = false;
bool          somDormirTocado    = false;

// ── Interruptor deslize ───────────────────────────────────
int           swEstado          = HIGH;
int           swEstadoAnterior  = HIGH;
unsigned long swDebounceTimer   = 0;
const unsigned long SW_DEBOUNCE = 80;
bool          melodiaADTocada   = false;

enum EstadoMochi { DESLIGADO, A_LIGAR, LIGADO, A_DESLIGAR };
EstadoMochi   estadoMochi       = DESLIGADO;
unsigned long estadoTimer       = 0;

enum FaseLigar { FASE_SPLASH, FASE_OLA };
FaseLigar     faseLigar         = FASE_SPLASH;

// ── Botão de toque ───────────────────────────────────────
int           btnEstado         = HIGH;
int           btnEstadoAnterior = HIGH;
unsigned long ultimoPressTime   = 0;
int           clickCount        = 0;
const unsigned long DUPLO_CLICK_JANELA = 400;
const unsigned long DEBOUNCE           = 50;
unsigned long lastDebounceTime         = 0;

// ── MPU-6050 ─────────────────────────────────────────────
// Valores em g (1g = 9.8 m/s²) — Wokwi usa g diretamente
#define LIMIAR_CURVA      0.3f
#define LIMIAR_TRAVAGEM   0.6f
#define LIMIAR_ACELERACAO 0.7f
#define LIMIAR_SOLAVANCO  0.9f

unsigned long ultimaLeituraMPU  = 0;
const unsigned long INTERVALO_MPU = 50;
unsigned long cooldownMovimento = 0;
const unsigned long COOLDOWN_MS = 1500;


// ════════════════════════════════════════════════════════
//  OLHOS
// ════════════════════════════════════════════════════════

void olhoNormal(int cx, int cy, int r, bool pisca) {
  if (pisca) { display.drawFastHLine(cx-r, cy, r*2, WHITE); return; }
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx+1, cy+1, r-3, BLACK);
  display.fillCircle(cx+2, cy-2, 2, WHITE);
}

void olhoFeliz(int cx, int cy, int r) {
  display.drawCircle(cx, cy+r, r, WHITE);
  display.fillRect(cx-r-1, cy+r, (r+1)*2, r+2, BLACK);
}

void olhoTriste(int cx, int cy, int r) {
  display.drawCircle(cx, cy-r+2, r, WHITE);
  display.fillRect(cx-r-1, cy-r*2+2, (r+1)*2, r, BLACK);
}

void olhoSurpreso(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx, cy, r-4, BLACK);
  display.fillCircle(cx+2, cy-2, 2, WHITE);
}

void olhoBravo(int cx, int cy, int r, bool esquerdo) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx, cy, r-3, BLACK);
  display.fillCircle(cx+2, cy-2, 2, WHITE);
  if (esquerdo) display.drawLine(cx-r, cy-r-2, cx+r, cy-r+3, WHITE);
  else          display.drawLine(cx-r, cy-r+3, cx+r, cy-r-2, WHITE);
}

void olhoSonolento(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillRect(cx-r-1, cy-r-1, (r+1)*2, r+1, BLACK);
  display.fillCircle(cx, cy+1, r-3, BLACK);
}

void olhoPiscando(int cx, int cy, int r) {
  display.drawFastHLine(cx-r, cy, r*2, WHITE);
}

void olhoCoracao(int cx, int cy, int s) {
  display.fillCircle(cx-s/2, cy-s/4, s/2, WHITE);
  display.fillCircle(cx+s/2, cy-s/4, s/2, WHITE);
  for (int i = 0; i <= s; i++) {
    int lw = s - i + s/2;
    if (lw > 0) display.drawFastHLine(cx-lw/2, cy+i/2, lw, WHITE);
  }
}

// Olho assustado — pupila pequena com branco à volta
void olhoAssustado(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx, cy, r-2, BLACK);
  display.fillCircle(cx, cy, 2, WHITE); // pupila minúscula
}


// ════════════════════════════════════════════════════════
//  BOCA
// ════════════════════════════════════════════════════════

void bocaSorriso(int cx, int cy, int r) {
  display.drawCircle(cx, cy-r, r, WHITE);
  display.fillRect(cx-r-1, cy-r*2-1, (r+1)*2, r+1, BLACK);
}

void bocaTriste(int cx, int cy, int r) {
  display.drawCircle(cx, cy+r, r, WHITE);
  display.fillRect(cx-r-1, cy+r, (r+1)*2, r+1, BLACK);
}

void bocaReta(int cx, int cy, int w) {
  display.drawFastHLine(cx-w/2, cy, w, WHITE);
}

void bocaSurpresa(int cx, int cy) {
  display.drawCircle(cx, cy, 5, WHITE);
}

void bocaBravo(int cx, int cy, int r) {
  display.drawCircle(cx, cy+r+2, r, WHITE);
  display.fillRect(cx-r-1, cy+r+2, (r+1)*2, r+1, BLACK);
}

void bocaSorrisoGrande(int cx, int cy) {
  display.drawCircle(cx, cy-10, 10, WHITE);
  display.fillRect(cx-11, cy-20, 23, 10, BLACK);
  display.fillRect(cx-7, cy-11, 14, 5, WHITE);
  display.drawFastVLine(cx, cy-11, 5, BLACK);
}

// Boca aberta de susto — oval
void bocaSusto(int cx, int cy) {
  display.drawCircle(cx, cy, 6, WHITE);
  display.fillCircle(cx, cy, 4, BLACK);
}


// ════════════════════════════════════════════════════════
//  DETALHES
// ════════════════════════════════════════════════════════

void lagrima(int cx, int cy, int t) {
  int oy = (t/3) % 16;
  if (oy < 14) display.fillCircle(cx, cy+oy, 2, WHITE);
}

void zzz(int x, int y, int t) {
  int offset = (t/5) % 18;
  display.setTextSize(1); display.setTextColor(WHITE);
  if (offset < 16) { display.setCursor(x,    y-offset);     display.print("z"); }
  if (offset < 12) { display.setCursor(x+5,  y-7-offset);   display.print("Z"); }
  if (offset < 7)  { display.setCursor(x+11, y-14-offset);  display.print("Z"); }
}

void raiva(int x, int y, int t) {
  if ((t/8) % 2) {
    display.setTextSize(1); display.setTextColor(WHITE);
    display.setCursor(x, y); display.print("!!");
  }
}

void maoAcenar(int x, int y, int t, bool dir) {
  int wave = (int)(sin(t * 0.15) * 5.0);
  int bx = dir ? x+10 : x-10;
  display.drawLine(x, y, bx, y-8+wave, WHITE);
  display.fillCircle(bx, y-10+wave, 4, WHITE);
  display.drawPixel(bx-2, y-14+wave, WHITE);
  display.drawPixel(bx,   y-15+wave, WHITE);
  display.drawPixel(bx+2, y-14+wave, WHITE);
}

void textoOla(int t) {
  if ((t/10) % 2 == 0) {
    display.setTextSize(1); display.setTextColor(WHITE);
    display.setCursor(52, 56); display.print("OLA!");
  }
}

void textoAdeus(int t) {
  if ((t/10) % 2 == 0) {
    display.setTextSize(1); display.setTextColor(WHITE);
    display.setCursor(46, 56); display.print("ADEUS");
  }
}

// Capacete de segurança pixel art
void capacete(int cx, int cy) {
  // base do capacete
  display.fillRoundRect(cx-16, cy-18, 32, 16, 6, WHITE);
  // viseira
  display.fillRect(cx-12, cy-8, 24, 6, BLACK);
  display.drawFastHLine(cx-12, cy-8, 24, WHITE);
  // interior (oco)
  display.fillRoundRect(cx-13, cy-16, 26, 10, 4, BLACK);
}

// Linhas de velocidade (aceleração)
void linhasVelocidade(int t) {
  int offset = (t * 3) % 20;
  for (int i = 0; i < 4; i++) {
    int y = 15 + i * 12;
    int len = 10 + i * 4;
    display.drawFastHLine(offset - len, y, len, WHITE);
    display.drawFastHLine(SCREEN_WIDTH - offset, y, len, WHITE);
  }
}

// Linhas de impacto (solavanco)
void linhasImpacto(int cx, int cy, int t) {
  if (t % 6 < 3) {
    display.drawLine(cx-20, cy-20, cx-10, cy-10, WHITE);
    display.drawLine(cx+20, cy-20, cx+10, cy-10, WHITE);
    display.drawLine(cx-22, cy,    cx-12, cy,     WHITE);
    display.drawLine(cx+22, cy,    cx+12, cy,     WHITE);
  }
}

struct Coracao { int x; int y; int fase; };
Coracao nuvemCoracoes[] = {
  {38,4,0},{52,0,8},{64,2,4},{76,0,12},{90,4,6},{64,10,2}
};
const int NUM_CORACOES = 6;

void desenhaCoracao(int cx, int cy, int s) {
  if (s < 2) return;
  display.fillCircle(cx-s/2, cy, s/2, WHITE);
  display.fillCircle(cx+s/2, cy, s/2, WHITE);
  for (int i = 0; i <= s; i++) {
    int lw = (s*2) - i*2;
    if (lw > 0) display.drawFastHLine(cx-lw/2, cy+i, lw, WHITE);
  }
}

void nuvemDeCoracoes(int t) {
  for (int i = 0; i < NUM_CORACOES; i++) {
    int s  = 4 + (int)(sin((t+nuvemCoracoes[i].fase)*0.12)*1.5);
    int dy = (int)(sin((t+nuvemCoracoes[i].fase)*0.08)*2.0);
    desenhaCoracao(nuvemCoracoes[i].x, nuvemCoracoes[i].y+dy, s);
  }
}


// ════════════════════════════════════════════════════════
//  CENAS NORMAIS
// ════════════════════════════════════════════════════════

void cenaIdle() {
  bool pisca = (tick % 120 > 115);
  int b = (int)(sin(tick*0.08)*1.5);
  display.clearDisplay();
  olhoNormal(OE_X, OY+b, OL_R, pisca);
  olhoNormal(OD_X, OY+b, OL_R, pisca);
  bocaReta(BX, BY+b, 12);
}

void cenaFeliz() {
  int b = abs((int)(sin(tick*0.12)*4.0));
  display.clearDisplay();
  olhoFeliz(OE_X, OY-b/2, OL_R);
  olhoFeliz(OD_X, OY-b/2, OL_R);
  bocaSorriso(BX, BY-b/2, 10);
  display.drawCircle(OE_X-12, OY+10-b/2, 5, WHITE);
  display.drawCircle(OD_X+12, OY+10-b/2, 5, WHITE);
}

void cenaTriste() {
  display.clearDisplay();
  olhoTriste(OE_X, OY, OL_R);
  olhoTriste(OD_X, OY, OL_R);
  bocaTriste(BX, BY, 9);
  lagrima(OE_X, OY+OL_R+2, tick);
  lagrima(OD_X, OY+OL_R+2, tick+20);
}

void cenaSurpreso() {
  int pop = abs((int)(sin(tick*0.2)*2.0));
  display.clearDisplay();
  olhoSurpreso(OE_X, OY, OL_R+pop/2);
  olhoSurpreso(OD_X, OY, OL_R+pop/2);
  bocaSurpresa(BX, BY);
}

void cenaBravo() {
  int shake = (tick%4 < 2) ? 1 : -1;
  display.clearDisplay();
  olhoBravo(OE_X+shake, OY, OL_R, true);
  olhoBravo(OD_X+shake, OY, OL_R, false);
  bocaBravo(BX+shake, BY, 8);
  raiva(104, 8, tick);
}

void cenaSonolento() {
  int nod = (int)(sin(tick*0.03)*3.0);
  display.clearDisplay();
  olhoSonolento(OE_X, OY+nod/2, OL_R);
  olhoSonolento(OD_X, OY+nod/2, OL_R);
  bocaReta(BX, BY+nod/2, 10);
  zzz(92, 18, tick);
}

void cenaPiscando() {
  bool piscaDir = (tick%30 < 8);
  display.clearDisplay();
  olhoNormal(OE_X, OY, OL_R, false);
  if (piscaDir) olhoPiscando(OD_X, OY, OL_R);
  else          olhoNormal(OD_X, OY, OL_R, false);
  bocaSorriso(BX, BY, 10);
  display.drawCircle(OD_X+12, OY+10, 5, WHITE);
}

void cenaCarinho() {
  int b = (int)(sin(tick*0.1)*2.0);
  display.clearDisplay();
  nuvemDeCoracoes(tick);
  olhoCoracao(OE_X, OY+b, 8);
  olhoCoracao(OD_X, OY+b, 8);
  bocaSorrisoGrande(BX, BY+b+4);
  display.drawCircle(OE_X-13, OY+12+b, 5, WHITE);
  display.drawCircle(OD_X+13, OY+12+b, 5, WHITE);
}

void cenaOla() {
  int b = abs((int)(sin(tick*0.1)*3.0));
  display.clearDisplay();
  olhoFeliz(OE_X, OY-b/2, OL_R);
  olhoFeliz(OD_X, OY-b/2, OL_R);
  bocaSorrisoGrande(BX, BY-b/2+2);
  display.drawCircle(OE_X-12, OY+10-b/2, 5, WHITE);
  display.drawCircle(OD_X+12, OY+10-b/2, 5, WHITE);
  maoAcenar(OD_X+14, OY+4, tick, true);
  textoOla(tick);
}

void cenaAdeus() {
  display.clearDisplay();
  olhoTriste(OE_X, OY, OL_R);
  olhoTriste(OD_X, OY, OL_R);
  bocaTriste(BX, BY, 9);
  lagrima(OE_X, OY+OL_R+2, tick);
  maoAcenar(OD_X+14, OY+4, tick, true);
  textoAdeus(tick);
}


// ════════════════════════════════════════════════════════
//  CENAS DE CONDUÇÃO
// ════════════════════════════════════════════════════════

// Curva — cara desloca-se horizontalmente com olhos assustados
// dir: positivo = direita, negativo = esquerda
void cenaCurva(int dir) {
  // offset fixo na direção da curva com leve oscilação
  int ox = (14 + (int)(sin(tick * 0.1) * 3.0)) * (dir > 0 ? 1 : -1);

  display.clearDisplay();
  olhoAssustado(OE_X + ox, OY, OL_R);
  olhoAssustado(OD_X + ox, OY, OL_R);
  bocaSusto(BX + ox, BY);

  // seta de direção no canto
  display.setTextSize(2); display.setTextColor(WHITE);
  if (dir > 0) { display.setCursor(108, 24); display.print(">"); }
  else         { display.setCursor(4,   24); display.print("<"); }
}

// Travagem — capacete + cara assustada + tremor
void cenaTravagem() {
  int shake = (tick % 3 < 1) ? 1 : (tick % 3 < 2) ? -1 : 0;
  display.clearDisplay();
  capacete(BX + shake, 12);
  olhoAssustado(OE_X + shake, OY + 6, OL_R - 1);
  olhoAssustado(OD_X + shake, OY + 6, OL_R - 1);
  bocaSusto(BX + shake, BY + 4);
  // linhas de travagem
  if ((tick / 4) % 2 == 0) {
    display.drawFastHLine(0,  20, 18, WHITE);
    display.drawFastHLine(110, 20, 18, WHITE);
    display.drawFastHLine(0,  44, 18, WHITE);
    display.drawFastHLine(110, 44, 18, WHITE);
  }
}

// Aceleração — cara feliz com linhas de velocidade
void cenaAceleracao() {
  int b = abs((int)(sin(tick * 0.15) * 3.0));
  display.clearDisplay();
  linhasVelocidade(tick);
  olhoFeliz(OE_X, OY - b, OL_R);
  olhoFeliz(OD_X, OY - b, OL_R);
  bocaSorrisoGrande(BX, BY - b + 2);
  display.drawCircle(OE_X-12, OY+10-b, 4, WHITE);
  display.drawCircle(OD_X+12, OY+10-b, 4, WHITE);
}

// Solavanco — cara surpreendida que salta
void cenaSolavanco() {
  int salto = abs((int)(sin(tick * 0.25) * 8.0));
  display.clearDisplay();
  linhasImpacto(BX, OY - salto, tick);
  olhoSurpreso(OE_X, OY - salto, OL_R + 1);
  olhoSurpreso(OD_X, OY - salto, OL_R + 1);
  bocaSurpresa(BX, BY - salto);
  // pontos de impacto em baixo
  if ((tick / 3) % 2 == 0) {
    display.fillCircle(BX - 15, 58, 2, WHITE);
    display.fillCircle(BX,      60, 2, WHITE);
    display.fillCircle(BX + 15, 58, 2, WHITE);
  }
}


// ════════════════════════════════════════════════════════
//  GESTÃO DE REAÇÕES
// ════════════════════════════════════════════════════════

void ativarReacao(Expressao expr, unsigned long duracaoMs) {
  // Não sobrepõe reações de movimento
  if (emReacaoMovimento) return;
  exprAnterior  = emReacao ? exprAnterior : exprAtual;
  exprAtual     = expr;
  emReacao      = true;
  reacaoTimer   = millis();
  tick          = 0;
  reacaoDuracao = duracaoMs;
}

// Reações de movimento têm sempre prioridade
void ativarReacaoMovimento(Expressao expr, unsigned long duracaoMs, unsigned long agora) {
  exprAtual          = expr;
  emReacao           = true;
  emReacaoMovimento  = true;
  reacaoTimer        = agora;
  reacaoDuracao      = duracaoMs;
  tick               = 0;
  cooldownMovimento  = agora + COOLDOWN_MS;
  ultimaInteracao    = agora;
}


// ════════════════════════════════════════════════════════
//  LEITURA MPU-6050
// ════════════════════════════════════════════════════════

void lerMPU(unsigned long agora) {
  if (estaDormindo) return;
  if (agora - ultimaLeituraMPU < INTERVALO_MPU) return;
  ultimaLeituraMPU = agora;

  if (agora < cooldownMovimento) return;

  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  // O Wokwi dá valores em m/s² mas o slider mostra em g
  // Convertemos para g dividindo por 9.8
  float ax = a.acceleration.x / 9.8f;
  float ay = a.acceleration.y / 9.8f;

  Serial.print("ax(g): "); Serial.print(ax);
  Serial.print("  ay(g): "); Serial.println(ay);

  // Travagem brusca — prioridade máxima
  if (ay < -LIMIAR_TRAVAGEM) {
    somTravagem();
    ativarReacaoMovimento(TRAVAGEM, 2500, agora);
    Serial.println("MPU → TRAVAGEM");
    return;
  }

  // Aceleração brusca
  if (ay > LIMIAR_ACELERACAO) {
    somAceleracao();
    ativarReacaoMovimento(ACELERACAO, 2000, agora);
    Serial.println("MPU → ACELERACAO");
    return;
  }

  // Solavanco vertical (positivo ou negativo)
  float az = a.acceleration.z / 9.8f;
  if (abs(az) > LIMIAR_SOLAVANCO) {
    somSolavanco();
    ativarReacaoMovimento(SOLAVANCO, 1800, agora);
    Serial.println("MPU → SOLAVANCO");
    return;
  }

  if (ax > LIMIAR_CURVA) {
    somCurva();
    ativarReacaoMovimento(CURVA_DIR, 1500, agora);
    Serial.println("MPU → CURVA DIREITA");
    return;
  }

  if (ax < -LIMIAR_CURVA) {
    somCurva();
    ativarReacaoMovimento(CURVA_ESQ, 1500, agora);
    Serial.println("MPU → CURVA ESQUERDA");
    return;
  }
}


// ════════════════════════════════════════════════════════
//  SEQUÊNCIA DE LIGAR
// ════════════════════════════════════════════════════════

void iniciarSequenciaLigar() {
  estadoMochi        = A_LIGAR;
  faseLigar          = FASE_SPLASH;
  estadoTimer        = millis();
  tick               = 0;
  exprAtual          = IDLE;
  exprAnterior       = IDLE;
  emReacao           = false;
  emReacaoMovimento  = false;
  estaDormindo       = false;
  somDormirTocado    = false;
  clickCount         = 0;
  noTone(BUZZER_PIN);
  tocandoFila        = false;

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(22, 22); display.print("DASAI MOCHI");
  display.setCursor(47, 36); display.print("v1.7");
  display.display();

  Serial.println("A ligar...");
}

void atualizaSequenciaLigar() {
  unsigned long agora = millis();
  if (faseLigar == FASE_SPLASH && (agora - estadoTimer) > 2200) {
    faseLigar   = FASE_OLA;
    estadoTimer = agora;
    exprAtual   = OLA;
    tick        = 0;
    display.clearDisplay();
    display.display();
    melodiaArranque();
  } else if (faseLigar == FASE_OLA && (agora - estadoTimer) > 3000) {
    estadoMochi        = LIGADO;
    exprAtual          = IDLE;
    ultimaInteracao    = agora;
    trocaAutoTimer     = agora;
    tick               = 0;
    clickCount         = 0;
    btnEstado          = HIGH;
    btnEstadoAnterior  = HIGH;
    ultimoPressTime    = agora;
    lastDebounceTime   = agora;
    cooldownMovimento  = agora + 3000; // ignora MPU nos primeiros 3s
    Serial.println("Ligado!");
  }
}


// ════════════════════════════════════════════════════════
//  SEQUÊNCIA DE DESLIGAR
// ════════════════════════════════════════════════════════

void iniciarSequenciaDesligar() {
  estadoMochi       = A_DESLIGAR;
  estadoTimer       = millis();
  exprAtual         = ADEUS;
  emReacao          = false;
  emReacaoMovimento = false;
  melodiaADTocada   = false;
  tick              = 0;
  Serial.println("A desligar...");
}

void atualizaSequenciaDesligar() {
  unsigned long agora = millis();
  if ((agora - estadoTimer) > 500 && !melodiaADTocada) {
    melodiaADTocada = true;
    melodiaAdeus();
  }
  if (melodiaADTocada && !tocandoFila && (agora - estadoTimer) > 3500) {
    display.clearDisplay();
    display.display();
    noTone(BUZZER_PIN);
    estadoMochi = DESLIGADO;
    Serial.println("Desligado!");
  }
}


// ════════════════════════════════════════════════════════
//  LEITURA DO SWITCH
// ════════════════════════════════════════════════════════

void lerSwitch() {
  int leitura = digitalRead(SW_PIN);
  unsigned long agora = millis();

  if (leitura != swEstadoAnterior) swDebounceTimer = agora;
  swEstadoAnterior = leitura;
  if ((agora - swDebounceTimer) < SW_DEBOUNCE) return;
  if (leitura == swEstado) return;
  swEstado = leitura;

  if (swEstado == LOW) {
    if (estadoMochi == DESLIGADO) iniciarSequenciaLigar();
  } else {
    if (estadoMochi == LIGADO) iniciarSequenciaDesligar();
  }
}


// ════════════════════════════════════════════════════════
//  LEITURA DO BOTÃO DE TOQUE
// ════════════════════════════════════════════════════════

void lerBotao() {
  if (estadoMochi != LIGADO) return;

  int leitura = digitalRead(BTN_PIN);
  unsigned long agora = millis();

  if (leitura != btnEstadoAnterior) lastDebounceTime = agora;
  if ((agora - lastDebounceTime) < DEBOUNCE) {
    btnEstadoAnterior = leitura;
    return;
  }

  if (leitura == LOW && btnEstado == HIGH) {
    clickCount++;
    ultimoPressTime = agora;
    ultimaInteracao = agora;

    if (estaDormindo) {
      estaDormindo    = false;
      somDormirTocado = false;
      emReacao        = false;
      emReacaoMovimento = false;
      ativarReacao(FELIZ, 3000);
      Serial.println("Acordou! → FELIZ");
      clickCount = 0;
    }
  }

  btnEstado         = leitura;
  btnEstadoAnterior = leitura;

  if (!estaDormindo && clickCount > 0 && (agora - ultimoPressTime) > DUPLO_CLICK_JANELA) {
    if (clickCount == 1) {
      somToque();
      emReacao = false;
      ativarReacao(FELIZ, 3000);
      Serial.println("Toque simples → FELIZ");
    } else {
      somCarinho();
      emReacao = false;
      ativarReacao(CARINHO, 4000);
      Serial.println("Duplo clique → CARINHO");
    }
    clickCount = 0;
  }
}


// ════════════════════════════════════════════════════════
//  SETUP & LOOP
// ════════════════════════════════════════════════════════

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);

  pinMode(BTN_PIN, INPUT_PULLUP);
  pinMode(SW_PIN,  INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("ERRO: SSD1306 nao encontrado!"));
    while (true);
  }

  if (!mpu.begin()) {
    Serial.println(F("ERRO: MPU-6050 nao encontrado!"));
    // Continua sem MPU — reações de movimento ficam inativas
  } else {
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
    Serial.println("MPU-6050 OK");
  }

  display.clearDisplay();
  display.display();

  swEstado         = digitalRead(SW_PIN);
  swEstadoAnterior = swEstado;
  estadoMochi      = DESLIGADO;

  randomSeed(analogRead(0));
}

void loop() {
  unsigned long agora = millis();

  lerSwitch();
  lerBotao();
  atualizaBuzzer();

  if (estadoMochi == A_LIGAR)    atualizaSequenciaLigar();
  if (estadoMochi == A_DESLIGAR) atualizaSequenciaDesligar();

  if (estadoMochi == LIGADO) {
    unsigned long semInteracao = agora - ultimaInteracao;

    lerMPU(agora);  // só corre quando LIGADO

    if (!emReacao) {
      if (semInteracao >= TEMPO_DORMIR && !estaDormindo) {
        estaDormindo    = true;
        somDormirTocado = false;
        exprAtual       = SONOLENTO;
        tick            = 0;
        Serial.println("Inatividade → DORMINDO");

      } else if (estaDormindo && !somDormirTocado) {
        somDormirTocado = true;
        melodiaDormir();

      } else if (semInteracao >= TEMPO_TRISTE && !estaDormindo) {
        if (exprAtual != TRISTE) {
          exprAtual = TRISTE;
          tick      = 0;
        }

      } else if (!estaDormindo) {
        if (semInteracao < TEMPO_TRISTE && (agora - trocaAutoTimer) > TROCA_AUTO) {
          trocaAutoTimer = agora;
          Expressao opcoes[] = { IDLE, SURPRESO, BRAVO, PISCANDO };
          exprAtual = opcoes[random(4)];
          tick = 0;
        }
      }
    }

    if (emReacao && (agora - reacaoTimer) > reacaoDuracao) {
      emReacao          = false;
      emReacaoMovimento = false;
      exprAtual         = IDLE;
      ultimaInteracao   = agora;
      tick              = 0;
    }
  }

  if (agora - lastFrameTime < FRAME_DELAY) return;
  lastFrameTime = agora;

  if (estadoMochi == DESLIGADO) return;
  if (estadoMochi == A_LIGAR && faseLigar == FASE_SPLASH) return;

  switch (exprAtual) {
    case IDLE:       cenaIdle();           break;
    case FELIZ:      cenaFeliz();          break;
    case TRISTE:     cenaTriste();         break;
    case SURPRESO:   cenaSurpreso();       break;
    case BRAVO:      cenaBravo();          break;
    case SONOLENTO:  cenaSonolento();      break;
    case PISCANDO:   cenaPiscando();       break;
    case CARINHO:    cenaCarinho();        break;
    case OLA:        cenaOla();            break;
    case ADEUS:      cenaAdeus();          break;
    case CURVA_DIR:  cenaCurva(1);         break;
    case CURVA_ESQ:  cenaCurva(-1);        break;
    case TRAVAGEM:   cenaTravagem();       break;
    case ACELERACAO: cenaAceleracao();     break;
    case SOLAVANCO:  cenaSolavanco();      break;
    default:         cenaIdle();           break;
  }

  display.display();
  tick++;
}
