/*
 * ╔══════════════════════════════════════════════════════╗
 * ║           DASAI MOCHI CLONE  —  v1.4                 ║
 * ║      ESP32 C3 Mini  +  SSD1306 OLED 128x64           ║
 * ║                                                      ║
 * ║  Ligações:                                           ║
 * ║    OLED VCC  →  3.3V                                 ║
 * ║    OLED GND  →  GND                                  ║
 * ║    OLED SCL  →  GPIO 19                              ║
 * ║    OLED SDA  →  GPIO 18                              ║
 * ║                                                      ║
 * ║  Botão (simula sensor de toque):                     ║
 * ║    btn1:2.l  →  GPIO 3                               ║
 * ║    btn1:1.l  →  GND                                  ║
 * ║                                                      ║
 * ║  Buzzer passivo:                                     ║
 * ║    BUZZER +  →  GPIO 4                               ║
 * ║    BUZZER -  →  GND                                  ║
 * ╚══════════════════════════════════════════════════════╝
 *
 * Sons:
 *   Arranque  → melodia de boas-vindas
 *   Dormir    → melodia suave de ninar
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ── Display ──────────────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
#define OLED_ADDRESS  0x3C
#define SDA_PIN        18
#define SCL_PIN        19

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ── Botão ────────────────────────────────────────────────
#define BTN_PIN        3

// ── Buzzer ───────────────────────────────────────────────
#define BUZZER_PIN     4

// Frequências das notas (Hz)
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
#define NOTE_G5   784
#define NOTE_REST   0

void ativarReacao(Expressao expr, unsigned long duracaoMs);

// Toca uma nota no buzzer passivo
void tocaNota(int freq, int duracaoMs) {
  if (freq == NOTE_REST) {
    delay(duracaoMs);
  } else {
    tone(BUZZER_PIN, freq, duracaoMs);
    delay(duracaoMs * 1.1); // pequena pausa entre notas
  }
}

// ── Melodia de arranque (boas-vindas) ────────────────────
// Estilo fofo/alegre, inspirado em Tamagotchi
void melodiaArranque() {
  tocaNota(NOTE_C5, 120);
  tocaNota(NOTE_E5, 120);
  tocaNota(NOTE_G5, 120);
  tocaNota(NOTE_E5, 100);
  tocaNota(NOTE_C5, 100);
  tocaNota(NOTE_G5, 180);
  tocaNota(NOTE_REST, 60);
  tocaNota(NOTE_E5, 100);
  tocaNota(NOTE_G5, 100);
  tocaNota(NOTE_C5, 200);
}

// ── Melodia de dormir (ninar suave) ──────────────────────
// Toca uma vez quando entra em modo sonolento
void melodiaDormir() {
  tocaNota(NOTE_G4, 200);
  tocaNota(NOTE_E4, 200);
  tocaNota(NOTE_C4, 200);
  tocaNota(NOTE_REST, 100);
  tocaNota(NOTE_D4, 150);
  tocaNota(NOTE_C4, 350);
}

// ── Posições da cara ─────────────────────────────────────
#define OE_X  44
#define OD_X  84
#define OY    26
#define OL_R   9
#define BX    64
#define BY    47

// ── Timing ───────────────────────────────────────────────
unsigned long tick          = 0;
unsigned long lastFrameTime = 0;
const int     FRAME_DELAY   = 40; // ~25 fps

// ── Expressões ───────────────────────────────────────────
enum Expressao {
  IDLE = 0,
  FELIZ,
  TRISTE,
  SURPRESO,
  BRAVO,
  SONOLENTO,
  PISCANDO,
  CARINHO,        // duplo clique
  NUM_EXPRESSOES
};

Expressao exprAtual            = IDLE;
Expressao exprAnterior         = IDLE; // para voltar depois da reação
unsigned long trocaAutoTimer   = 0;
unsigned long reacaoTimer      = 0;
unsigned long reacaoDuracao    = 0;
bool          emReacao         = false;
const unsigned long TROCA_AUTO = 6000;

// ── Inatividade ──────────────────────────────────────────
unsigned long ultimaInteracao      = 0;
const unsigned long TEMPO_TRISTE   =  5000; // 5s  → triste
const unsigned long TEMPO_DORMIR   = 10000; // 10s → a dormir
bool                estaDormindo   = false;
bool                somDormirTocado = false; // evita repetir a melodia

// ── Deteção de clique simples / duplo ────────────────────
int           btnEstado        = HIGH;
int           btnEstadoAnterior = HIGH;
unsigned long ultimoPressTime  = 0;
int           clickCount       = 0;
bool          aguardandoSegundo = false;
const unsigned long DUPLO_CLICK_JANELA = 400; // ms entre cliques
const unsigned long DEBOUNCE           = 50;
unsigned long lastDebounceTime         = 0;


// ════════════════════════════════════════════════════════
//  OLHOS
// ════════════════════════════════════════════════════════

void olhoNormal(int cx, int cy, int r, bool pisca) {
  if (pisca) {
    display.drawFastHLine(cx - r, cy, r * 2, WHITE);
    return;
  }
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx + 1, cy + 1, r - 3, BLACK);
  display.fillCircle(cx + 2, cy - 2, 2, WHITE);
}

void olhoFeliz(int cx, int cy, int r) {
  display.drawCircle(cx, cy + r, r, WHITE);
  display.fillRect(cx - r - 1, cy + r, (r + 1) * 2, r + 2, BLACK);
}

void olhoTriste(int cx, int cy, int r) {
  display.drawCircle(cx, cy - r + 2, r, WHITE);
  display.fillRect(cx - r - 1, cy - r * 2 + 2, (r + 1) * 2, r, BLACK);
}

void olhoSurpreso(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx, cy, r - 4, BLACK);
  display.fillCircle(cx + 2, cy - 2, 2, WHITE);
}

void olhoBravo(int cx, int cy, int r, bool esquerdo) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillCircle(cx, cy, r - 3, BLACK);
  display.fillCircle(cx + 2, cy - 2, 2, WHITE);
  if (esquerdo) display.drawLine(cx - r, cy - r - 2, cx + r, cy - r + 3, WHITE);
  else          display.drawLine(cx - r, cy - r + 3, cx + r, cy - r - 2, WHITE);
}

void olhoSonolento(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, WHITE);
  display.fillRect(cx - r - 1, cy - r - 1, (r + 1) * 2, r + 1, BLACK);
  display.fillCircle(cx, cy + 1, r - 3, BLACK);
}

void olhoPiscando(int cx, int cy, int r) {
  display.drawFastHLine(cx - r, cy, r * 2, WHITE);
}

// Olho coração (para a cena de carinho)
void olhoCoracao(int cx, int cy, int s) {
  // Desenha um coração centrado em (cx, cy) com tamanho s
  // Usando dois círculos + triângulo
  display.fillCircle(cx - s / 2, cy - s / 4, s / 2, WHITE);
  display.fillCircle(cx + s / 2, cy - s / 4, s / 2, WHITE);
  // Triângulo inferior
  for (int i = 0; i <= s; i++) {
    int lw = s - i + s / 2;
    if (lw > 0)
      display.drawFastHLine(cx - lw / 2, cy + i / 2, lw, WHITE);
  }
}


// ════════════════════════════════════════════════════════
//  BOCA
// ════════════════════════════════════════════════════════

void bocaSorriso(int cx, int cy, int r) {
  display.drawCircle(cx, cy - r, r, WHITE);
  display.fillRect(cx - r - 1, cy - r * 2 - 1, (r + 1) * 2, r + 1, BLACK);
}

void bocaTriste(int cx, int cy, int r) {
  display.drawCircle(cx, cy + r, r, WHITE);
  display.fillRect(cx - r - 1, cy + r, (r + 1) * 2, r + 1, BLACK);
}

void bocaReta(int cx, int cy, int w) {
  display.drawFastHLine(cx - w / 2, cy, w, WHITE);
}

void bocaSurpresa(int cx, int cy) {
  display.drawCircle(cx, cy, 5, WHITE);
}

void bocaBravo(int cx, int cy, int r) {
  display.drawCircle(cx, cy + r + 2, r, WHITE);
  display.fillRect(cx - r - 1, cy + r + 2, (r + 1) * 2, r + 1, BLACK);
}

// Boca com dentes (sorriso grande — para carinho)
void bocaSorrisoGrande(int cx, int cy) {
  display.drawCircle(cx, cy - 10, 10, WHITE);
  display.fillRect(cx - 11, cy - 20, 23, 10, BLACK); // apaga top
  // dentes
  display.fillRect(cx - 7, cy - 11, 14, 5, WHITE);
  display.drawFastVLine(cx, cy - 11, 5, BLACK); // divisor dentes
}


// ════════════════════════════════════════════════════════
//  DETALHES
// ════════════════════════════════════════════════════════

void lagrima(int cx, int cy, int t) {
  int oy = (t / 3) % 16;
  if (oy < 14) display.fillCircle(cx, cy + oy, 2, WHITE);
}

void zzz(int x, int y, int t) {
  int offset = (t / 5) % 18;
  display.setTextSize(1);
  display.setTextColor(WHITE);
  if (offset < 16) { display.setCursor(x,      y - offset);      display.print("z"); }
  if (offset < 12) { display.setCursor(x + 5,  y - 7  - offset); display.print("Z"); }
  if (offset < 7)  { display.setCursor(x + 11, y - 14 - offset); display.print("Z"); }
}

void raiva(int x, int y, int t) {
  if ((t / 8) % 2) {
    display.setTextSize(1);
    display.setTextColor(WHITE);
    display.setCursor(x, y);
    display.print("!!");
  }
}

// Corações flutuando em forma de nuvem (cena carinho)
// Cada coração tem posição e fase de animação própria
struct Coracao { int x; int y; int fase; };

// 6 corações dispostos em arco de nuvem acima da cara
Coracao nuvemCoracoes[] = {
  { 38,  4, 0  },
  { 52,  0, 8  },
  { 64,  2, 4  },
  { 76,  0, 12 },
  { 90,  4, 6  },
  { 64, 10, 2  },
};
const int NUM_CORACOES = 6;

void desenhaCoracao(int cx, int cy, int s) {
  if (s < 2) return;
  display.fillCircle(cx - s / 2, cy, s / 2, WHITE);
  display.fillCircle(cx + s / 2, cy, s / 2, WHITE);
  for (int i = 0; i <= s; i++) {
    int lw = (s * 2) - i * 2;
    if (lw > 0)
      display.drawFastHLine(cx - lw / 2, cy + i, lw, WHITE);
  }
}

void nuvemDeCoracoes(int t) {
  for (int i = 0; i < NUM_CORACOES; i++) {
    // cada coração pulsa levemente em tamanho e sobe/desce
    int s    = 4 + (int)(sin((t + nuvemCoracoes[i].fase) * 0.12) * 1.5);
    int dy   = (int)(sin((t + nuvemCoracoes[i].fase) * 0.08) * 2.0);
    desenhaCoracao(nuvemCoracoes[i].x, nuvemCoracoes[i].y + dy, s);
  }
}


// ════════════════════════════════════════════════════════
//  EXPRESSÕES
// ════════════════════════════════════════════════════════

void cenaIdle() {
  bool pisca = (tick % 120 > 115);
  int b = (int)(sin(tick * 0.08) * 1.5);
  display.clearDisplay();
  olhoNormal(OE_X, OY + b, OL_R, pisca);
  olhoNormal(OD_X, OY + b, OL_R, pisca);
  bocaReta(BX, BY + b, 12);
}

void cenaFeliz() {
  int b = abs((int)(sin(tick * 0.12) * 4.0));
  display.clearDisplay();
  olhoFeliz(OE_X, OY - b / 2, OL_R);
  olhoFeliz(OD_X, OY - b / 2, OL_R);
  bocaSorriso(BX, BY - b / 2, 10);
  display.drawCircle(OE_X - 12, OY + 10 - b / 2, 5, WHITE);
  display.drawCircle(OD_X + 12, OY + 10 - b / 2, 5, WHITE);
}

void cenaTriste() {
  display.clearDisplay();
  olhoTriste(OE_X, OY, OL_R);
  olhoTriste(OD_X, OY, OL_R);
  bocaTriste(BX, BY, 9);
  lagrima(OE_X, OY + OL_R + 2, tick);
  lagrima(OD_X, OY + OL_R + 2, tick + 20);
}

void cenaSurpreso() {
  int pop = abs((int)(sin(tick * 0.2) * 2.0));
  display.clearDisplay();
  olhoSurpreso(OE_X, OY, OL_R + pop / 2);
  olhoSurpreso(OD_X, OY, OL_R + pop / 2);
  bocaSurpresa(BX, BY);
}

void cenaBravo() {
  int shake = (tick % 4 < 2) ? 1 : -1;
  display.clearDisplay();
  olhoBravo(OE_X + shake, OY, OL_R, true);
  olhoBravo(OD_X + shake, OY, OL_R, false);
  bocaBravo(BX + shake, BY, 8);
  raiva(104, 8, tick);
}

void cenaSonolento() {
  int nod = (int)(sin(tick * 0.03) * 3.0);
  display.clearDisplay();
  olhoSonolento(OE_X, OY + nod / 2, OL_R);
  olhoSonolento(OD_X, OY + nod / 2, OL_R);
  bocaReta(BX, BY + nod / 2, 10);
  zzz(92, 18, tick);
}

void cenaPiscando() {
  bool piscaDir = (tick % 30 < 8);
  display.clearDisplay();
  olhoNormal(OE_X, OY, OL_R, false);
  if (piscaDir) olhoPiscando(OD_X, OY, OL_R);
  else          olhoNormal(OD_X, OY, OL_R, false);
  bocaSorriso(BX, BY, 10);
  display.drawCircle(OD_X + 12, OY + 10, 5, WHITE);
}

// ── CARINHO (duplo clique) ────────────────────────────────
// Olhos coração + sorriso grande + nuvem de corações a flutuar
void cenaCarinho() {
  int b = (int)(sin(tick * 0.1) * 2.0); // leve bounce
  display.clearDisplay();

  // nuvem de corações acima da cara
  nuvemDeCoracoes(tick);

  // olhos coração
  olhoCoracao(OE_X, OY + b, 8);
  olhoCoracao(OD_X, OY + b, 8);

  // sorriso grande com dentes
  bocaSorrisoGrande(BX, BY + b + 4);

  // bochechas
  display.drawCircle(OE_X - 13, OY + 12 + b, 5, WHITE);
  display.drawCircle(OD_X + 13, OY + 12 + b, 5, WHITE);
}


// ════════════════════════════════════════════════════════
//  GESTÃO DE REAÇÕES (toque)
// ════════════════════════════════════════════════════════

void ativarReacao(Expressao expr, unsigned long duracaoMs) {
  exprAnterior = emReacao ? exprAnterior : exprAtual;
  exprAtual    = expr;
  emReacao     = true;
  reacaoTimer  = millis();
  tick         = 0;
  reacaoDuracao = duracaoMs;
}


// ════════════════════════════════════════════════════════
//  LEITURA DO BOTÃO  (debounce + deteção de duplo clique)
// ════════════════════════════════════════════════════════

void lerBotao() {
  int leitura = digitalRead(BTN_PIN);
  unsigned long agora = millis();

  // debounce
  if (leitura != btnEstadoAnterior) lastDebounceTime = agora;
  if ((agora - lastDebounceTime) < DEBOUNCE) {
    btnEstadoAnterior = leitura;
    return;
  }

  // deteção de descida (pressionado)
  if (leitura == LOW && btnEstado == HIGH) {
    clickCount++;
    ultimoPressTime = agora;
    ultimaInteracao = agora; // regista interação

    // Se estava a dormir, acorda imediatamente com FELIZ
    if (estaDormindo) {
      estaDormindo    = false;
      somDormirTocado = false;
      emReacao        = false;
      ativarReacao(FELIZ, 3000);
      Serial.println("Acordou! → FELIZ");
      clickCount = 0;
    }
  }

  btnEstado         = leitura;
  btnEstadoAnterior = leitura;

  // Janela de duplo clique expirou — decide o que fazer
  if (!estaDormindo && clickCount > 0 && (agora - ultimoPressTime) > DUPLO_CLICK_JANELA) {
    if (clickCount == 1) {
      ativarReacao(FELIZ, 3000);
      Serial.println("Toque simples → FELIZ");
    } else {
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
  pinMode(BUZZER_PIN, OUTPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("ERRO: SSD1306 nao encontrado!"));
    while (true);
  }

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(22, 22);
  display.print("DASAI MOCHI");
  display.setCursor(47, 36);
  display.print("v1.4");
  display.display();

  melodiaArranque(); // toca ao ligar

  delay(500);
  ultimaInteracao = millis();
  randomSeed(analogRead(0));
}

void loop() {
  unsigned long agora = millis();
  unsigned long semInteracao = agora - ultimaInteracao;

  // Lê o botão sempre (não só em cada frame)
  lerBotao();

  // ── Lógica de inatividade (só age se não houver reação ativa) ──
  if (!emReacao) {
    if (semInteracao >= TEMPO_DORMIR && !estaDormindo) {
      // 10s sem interação → dorme
      estaDormindo     = true;
      somDormirTocado  = false;
      exprAtual        = SONOLENTO;
      tick             = 0;
      Serial.println("Inatividade 10s → DORMINDO");

    } else if (estaDormindo && !somDormirTocado) {
      // Toca a melodia de ninar uma única vez ao entrar em modo dormir
      somDormirTocado = true;
      melodiaDormir();

    } else if (semInteracao >= TEMPO_TRISTE && !estaDormindo) {
      // 5s sem interação → triste (só define se não já estiver triste/dormindo)
      if (exprAtual != TRISTE) {
        exprAtual = TRISTE;
        tick      = 0;
        Serial.println("Inatividade 5s → TRISTE");
      }

    } else if (!estaDormindo) {
      // Dentro dos 5s → troca automática normal
      if (semInteracao < TEMPO_TRISTE && (agora - trocaAutoTimer) > TROCA_AUTO) {
        trocaAutoTimer = agora;
        // só alterna entre IDLE, SURPRESO, BRAVO, PISCANDO (expressões "neutras")
        Expressao opcoes[] = { IDLE, SURPRESO, BRAVO, PISCANDO };
        exprAtual = opcoes[random(4)];
        tick = 0;
      }
    }
  }

  // Reação terminou → volta ao idle e reinicia contador de inatividade
  if (emReacao && (agora - reacaoTimer) > reacaoDuracao) {
    emReacao        = false;
    exprAtual       = IDLE;
    ultimaInteracao = agora; // reinicia o contador após a reação
    tick            = 0;
  }

  // Frame rate
  if (agora - lastFrameTime < FRAME_DELAY) return;
  lastFrameTime = agora;

  switch (exprAtual) {
    case IDLE:      cenaIdle();      break;
    case FELIZ:     cenaFeliz();     break;
    case TRISTE:    cenaTriste();    break;
    case SURPRESO:  cenaSurpreso();  break;
    case BRAVO:     cenaBravo();     break;
    case SONOLENTO: cenaSonolento(); break;
    case PISCANDO:  cenaPiscando();  break;
    case CARINHO:   cenaCarinho();   break;
    default:        cenaIdle();      break;
  }

  display.display();
  tick++;
}
