/* Besouro - PS2 (gsKit + libpad), convertido do prototipo AthenaEnv
 * Direcional: andar | X: pular | Quadrado: atacar
 * Circulo: dash em bolinha | Triangulo (segurar): chifre na argola */
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <math.h>
#include "sprites.h"

#define COR(r, g, b) GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00)
#define PEDRA   COR(70, 78, 104)
#define OURO    COR(240, 181, 50)
#define VERDE   COR(80, 160, 70)
#define AZUL    COR(42, 92, 206)
#define BRANCO  COR(230, 230, 230)
#define INIMIGO COR(176, 72, 88)
#define PRETO   COR(20, 14, 18)
#define CHAO 368.0f
#define MAXF 4

typedef struct { float x, y, w; } Plat;
typedef struct { float x, y; } Argola;
typedef struct { float x, min, max, v; int viva; } Formiga;
typedef struct {
    const char *nome;
    float w;
    u8 ceu[3], solo[3];
    int np; Plat p[3];
    int na; Argola a[2];
    int nf; float f[MAXF][3]; /* x, min, max */
} Sala;

static const Sala SALAS[4] = {
    {"GRAMA ALTA", 1920, {110, 170, 220}, {96, 70, 44},
     2, {{500, 290, 120}, {1150, 270, 140}},
     2, {{800, 150}, {960, 140}},
     3, {{600, 450, 750}, {1100, 950, 1300}, {1600, 1450, 1800}}},
    {"FORMIGUEIRO", 1920, {52, 34, 26}, {120, 82, 50},
     3, {{300, 290, 120}, {520, 220, 120}, {1300, 280, 160}},
     1, {{900, 140}},
     4, {{500, 350, 700}, {850, 700, 1000}, {1200, 1050, 1350}, {1650, 1500, 1800}}},
    {"CAMARA DA RAINHA", 640, {40, 18, 40}, {100, 60, 70},
     2, {{40, 280, 110}, {490, 280, 110}},
     1, {{320, 140}},
     0, {{0}}},
    {"CIDADE DOS BESOUROS", 1280, {36, 40, 90}, {70, 78, 104},
     0, {{0}}, 0, {{0}}, 0, {{0}}},
};

static GSGLOBAL *gs;
static GSTEXTURE tex_dir, tex_esq;

static int sala, vida = 5, inv, rainhaViva = 1, trocou;
static float cam;
static Formiga formigas[MAXF];
static struct { float x, y, vx, vy; int vida, t, inv; } rainha = {480, CHAO, 0, 0, 12, 0, 0};
/* x = centro do corpo, y = pes */
static struct {
    float x, y, vx, vy;
    int lado, noChao, dash, podeDash, ataque;
    const Argola *argola;
} b = {100, CHAO, 0, 0, 1, 1, 0, 1, 0, 0};

/* ---------- controle ---------- */
static char padBuf[256] __attribute__((aligned(64)));
static u16 padAtual, padAntes;

static void pad_iniciar(void)
{
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
}

static void pad_ler(void)
{
    struct padButtonStatus s;
    int estado = padGetState(0, 0);
    padAntes = padAtual;
    padAtual = 0;
    if ((estado == PAD_STATE_STABLE || estado == PAD_STATE_FINDCTP1) && padRead(0, 0, &s))
        padAtual = 0xffff ^ s.btns;
}

#define SEGURA(k)  (padAtual & (k))
#define APERTOU(k) ((padAtual & (k)) && !(padAntes & (k)))

/* ---------- desenho ---------- */
static void ret(float x, float y, float w, float h, u64 c)
{
    gsKit_prim_sprite(gs, x, y, x + w, y + h, 1, c);
}

static void linha(float x1, float y1, float x2, float y2, u64 c)
{
    gsKit_prim_line(gs, x1, y1, x2, y2, 1, c);
}

static void circulo(float x, float y, float r, u64 c)
{
    int n = r > 30 ? 24 : 14, i;
    float ax = x + r, ay = y;
    for (i = 1; i <= n; i++) {
        float t = i * 6.2831853f / n;
        float nx = x + cosf(t) * r, ny = y + sinf(t) * r;
        gsKit_prim_triangle(gs, x, y, ax, ay, nx, ny, 1, c);
        ax = nx;
        ay = ny;
    }
}

/* fonte 5x7 so com as letras usadas nos nomes das salas */
static const char LETRAS[] = "ABCDEFGHILMNORSTU";
static const u8 GLIFOS[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4},       {17,17,17,17,17,17,14},
};

static void texto(float x, float y, const char *s)
{
    int i, lin, col;
    for (; *s; s++, x += 12)
        for (i = 0; LETRAS[i]; i++) {
            if (LETRAS[i] != *s) continue;
            for (lin = 0; lin < 7; lin++)
                for (col = 0; col < 5; col++)
                    if (GLIFOS[i][lin] & (16 >> col))
                        ret(x + col * 2, y + lin * 2, 2, 2, BRANCO);
        }
}

static void carregar_sprite(GSTEXTURE *t, unsigned int *dados)
{
    t->Width = SPR_W;
    t->Height = SPR_H;
    t->PSM = GS_PSM_CT32;
    t->Mem = (u32 *)dados;
    t->Filter = GS_FILTER_NEAREST;
    t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(SPR_W, SPR_H, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
    gsKit_texture_upload(gs, t);
}

static void video_iniciar(void)
{
    gs = gsKit_init_global();
    gs->Mode = GS_MODE_NTSC;
    gs->Interlace = GS_INTERLACED;
    gs->Field = GS_FIELD;
    gs->Width = 640;
    gs->Height = 448;
    gs->PSM = GS_PSM_CT24;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    gs->PrimAlphaEnable = GS_SETTING_ON;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);

    carregar_sprite(&tex_dir, spr_direita);
    carregar_sprite(&tex_esq, spr_esquerda);
}

/* ---------- jogo ---------- */
static void entrar(int n, int pelaDireita)
{
    const Sala *S = &SALAS[n];
    int i;
    sala = n;
    trocou = 1;
    for (i = 0; i < MAXF; i++) {
        formigas[i].x = S->f[i][0];
        formigas[i].min = S->f[i][1];
        formigas[i].max = S->f[i][2];
        formigas[i].v = 1.5f;
        formigas[i].viva = i < S->nf;
    }
    b.x = pelaDireita ? S->w - 40 : 60;
    b.y = CHAO;
    b.vy = 0;
    b.dash = 0;
    b.argola = NULL;
    if (n == 2) { rainha.x = 480; rainha.y = CHAO; rainha.vida = 12; rainha.t = 0; }
}

static void dano(void)
{
    if (inv > 0 || b.dash > 0) return;
    inv = 70;
    b.argola = NULL;
    b.vy = -6;
    if (--vida <= 0) { vida = 5; entrar(sala, 0); }
}

static void atualizar(void)
{
    const Sala *S = &SALAS[sala];
    float antes;
    int i;

    pad_ler();

    if (APERTOU(PAD_SQUARE) && b.ataque == 0 && b.dash == 0) b.ataque = 14;
    if (APERTOU(PAD_CIRCLE) && b.dash == 0 && b.podeDash) {
        b.dash = 16;
        b.podeDash = 0;
        b.argola = NULL;
        b.ataque = 0;
    }

    /* chifre na argola */
    if (b.argola) {
        if (APERTOU(PAD_CROSS)) { b.argola = NULL; b.vy = -8; }
        else if (!SEGURA(PAD_TRIANGLE)) b.argola = NULL;
        else {
            b.x = b.argola->x;
            b.y = b.argola->y + 100;
            b.vx = b.vy = 0;
            b.podeDash = 1;
            return;
        }
    } else if (SEGURA(PAD_TRIANGLE) && b.dash == 0) {
        for (i = 0; i < S->na; i++) {
            const Argola *a = &S->a[i];
            if (fabsf(b.x - a->x) < 50 && fabsf((b.y - 100) - a->y) < 55) b.argola = a;
        }
        if (b.argola) return;
    }

    antes = b.y;
    if (b.dash > 0) {
        b.dash--;
        b.vx = 10 * b.lado;
        b.vy = 0;
    } else {
        b.vx = 0;
        if (SEGURA(PAD_LEFT)) { b.vx = -4; b.lado = -1; }
        if (SEGURA(PAD_RIGHT)) { b.vx = 4; b.lado = 1; }
        if (APERTOU(PAD_CROSS) && b.noChao) b.vy = -10;
        b.vy = fminf(b.vy + 0.45f, 10);
    }
    b.x = fmaxf(20, fminf(S->w - 20, b.x + b.vx));
    b.y += b.vy;

    /* chao e plataformas */
    b.noChao = 0;
    if (b.y >= CHAO) { b.y = CHAO; b.vy = 0; b.noChao = 1; }
    for (i = 0; i < S->np; i++) {
        const Plat *p = &S->p[i];
        if (b.vy >= 0 && antes <= p->y && b.y >= p->y && b.x > p->x - 10 && b.x < p->x + p->w + 10) {
            b.y = p->y;
            b.vy = 0;
            b.noChao = 1;
        }
    }
    if (b.noChao) b.podeDash = 1;
}

/* espada ou dash acertando um alvo */
static int acertou(float x, float y, float largura)
{
    float dist = (x - b.x) * b.lado;
    if (fabsf(y - b.y) >= 80) return 0;
    return (b.ataque > 0 && dist > -largura && dist < 120 + largura) ||
           (b.dash > 0 && fabsf(dist) < 30 + largura);
}

static void combate(void)
{
    int i, trancada;

    if (b.ataque > 0) b.ataque--;
    if (inv > 0) inv--;

    trocou = 0;
    for (i = 0; i < MAXF && !trocou; i++) {
        Formiga *f = &formigas[i];
        if (!f->viva) continue;
        f->x += f->v;
        if (f->x < f->min || f->x > f->max) f->v = -f->v;
        if (acertou(f->x, CHAO, 20)) f->viva = 0;
        else if (fabsf(f->x - b.x) < 34 && b.y > CHAO - 34) dano();
    }

    if (sala == 2 && rainhaViva) {
        int rumo = b.x > rainha.x ? 1 : -1;
        int fase;
        rainha.t++;
        if (rainha.inv > 0) rainha.inv--;
        fase = rainha.t % 180;
        if (fase == 60) rainha.vx = rumo * 6;                        /* investida */
        if (fase == 100) rainha.vx = 0;
        if (fase == 140) { rainha.vy = -11; rainha.vx = rumo * 3; }  /* salto */
        rainha.x = fmaxf(60, fminf(580, rainha.x + rainha.vx));
        rainha.vy += 0.45f;
        rainha.y += rainha.vy;
        if (rainha.y >= CHAO) { rainha.y = CHAO; rainha.vy = 0; if (fase < 60) rainha.vx = 0; }
        if (rainha.inv == 0 && acertou(rainha.x, rainha.y, 45)) {
            rainha.inv = 30;
            if (--rainha.vida <= 0) rainhaViva = 0;
        } else if (fabsf(rainha.x - b.x) < 60 && fabsf(rainha.y - b.y) < 55) dano();
    }

    /* passagem entre salas (a rainha fecha a saida) */
    trancada = sala == 2 && rainhaViva;
    if (b.x >= SALAS[sala].w - 20 && sala < 3 && !trancada) entrar(sala + 1, 0);
    else if (b.x <= 20 && sala > 0 && !trancada) entrar(sala - 1, 1);
    cam = fmaxf(0, fminf(SALAS[sala].w - 640, b.x - 320));
}

static void desenhar_formiga(float x, float y, float k, int v, u64 c)
{
    int i;
    for (i = -1; i <= 1; i++) linha(x + i * 10 * k, y - 12 * k, x + i * 18 * k, y, PRETO);
    circulo(x - 16 * v * k, y - 16 * k, 13 * k, c);
    circulo(x, y - 15 * k, 8 * k, c);
    circulo(x + 14 * v * k, y - 19 * k, 10 * k, c);
    linha(x + 16 * v * k, y - 27 * k, x + 28 * v * k, y - 36 * k, PRETO);
    circulo(x + 18 * v * k, y - 21 * k, 2 * k, BRANCO);
}

static void cenario(void)
{
    const Sala *S = &SALAS[sala];
    u64 ceu = COR(S->ceu[0], S->ceu[1], S->ceu[2]);
    u64 solo = COR(S->solo[0], S->solo[1], S->solo[2]);
    int i, x;

    gsKit_clear(gs, ceu);
    if (sala == 0) {
        for (x = 0; x < (int)S->w; x += 14) {
            float px = x - cam, h = 60 + (x * 7) % 90, topo;
            if (px < -20 || px > 660) continue;
            topo = px + (x % 3 - 1) * 12;
            linha(px, CHAO, topo, CHAO - h, VERDE);
            linha(px + 3, CHAO, topo, CHAO - h, VERDE);
        }
    }
    if (sala == 1 || sala == 2)
        for (x = 100; x < (int)S->w; x += 260) circulo(x - cam, 180 + (x % 90), 44, PRETO);
    if (sala == 3) {
        for (x = 160; x < (int)S->w; x += 240) {
            circulo(x - cam, CHAO - 40, 70, PEDRA);          /* casa */
            ret(x - cam - 16, CHAO - 50, 32, 50, OURO);      /* porta */
            circulo(x - cam + 70, CHAO - 26, 16, AZUL);      /* morador */
            circulo(x - cam + 70, CHAO - 48, 9, VERDE);
            linha(x - cam + 72, CHAO - 56, x - cam + 82, CHAO - 72, BRANCO);
        }
    }
    ret(0, CHAO, 640, 80, solo);
    for (i = 0; i < S->np; i++) ret(S->p[i].x - cam, S->p[i].y, S->p[i].w, 16, solo);
    for (i = 0; i < S->na; i++) {
        circulo(S->a[i].x - cam, S->a[i].y, 14, OURO);
        circulo(S->a[i].x - cam, S->a[i].y, 8, ceu);
    }
    for (i = 0; i < MAXF; i++)
        if (formigas[i].viva)
            desenhar_formiga(formigas[i].x - cam, CHAO, 1, formigas[i].v > 0 ? 1 : -1, INIMIGO);
    if (sala == 2 && rainhaViva) {
        int v = b.x > rainha.x ? 1 : -1;
        desenhar_formiga(rainha.x - cam, rainha.y, 3, v, rainha.inv > 0 ? BRANCO : INIMIGO);
        ret(rainha.x - cam + 28 * v, rainha.y - 100, 30, 10, OURO); /* coroa */
        ret(170, 40, rainha.vida * 25, 10, INIMIGO);
    }
}

static void desenhar(void)
{
    int i;
    cenario();

    if (b.dash > 0) {
        /* bolinha girando */
        float cx = b.x - cam, cy = b.y - 26, giro = (16 - b.dash) * 0.7f * b.lado;
        circulo(cx, cy, 26, VERDE);
        for (i = 0; i < 3; i++) {
            float a = giro + i * 2.094f;
            linha(cx, cy, cx + cosf(a) * 26, cy + sinf(a) * 26, i == 0 ? AZUL : BRANCO);
        }
    } else {
        /* centro do corpo e pes dentro do sprite de 232x202 */
        GSTEXTURE *img = b.lado == 1 ? &tex_dir : &tex_esq;
        float x = b.x - cam - (b.lado == 1 ? 68 : SPR_W - 68);
        float y = b.y - 200;
        if (inv % 10 < 5)
            gsKit_prim_sprite_texture(gs, img, x, y, 0, 0, x + SPR_W, y + SPR_H,
                                      SPR_W, SPR_H, 1, COR(0x80, 0x80, 0x80));
        if (b.ataque > 0) {
            for (i = 0; i < 5; i++) {
                float a = -1.2f + i * 0.5f, c = a + 0.5f;
                linha(b.x - cam + b.lado * (60 + 60 * cosf(a)), b.y - 55 + 55 * sinf(a),
                      b.x - cam + b.lado * (60 + 60 * cosf(c)), b.y - 55 + 55 * sinf(c), BRANCO);
            }
        }
    }
    for (i = 0; i < vida; i++) circulo(20 + i * 22, 20, 8, VERDE);
    texto(10, 36, SALAS[sala].nome);

    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
}

int main(void)
{
    pad_iniciar();
    video_iniciar();
    entrar(0, 0);

    for (;;) {
        atualizar();
        combate();
        desenhar();
    }
    return 0;
}
