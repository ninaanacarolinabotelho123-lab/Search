#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>

#define RGB(r,g,b) GS_SETREG_RGBAQ(r,g,b,0x80,0)
#define NP 8
#define NC 3

static GSGLOBAL *gs;
static GSFONTM *font;
static char padBuf[256] __attribute__((aligned(64)));

/* precos ilustrativos em reais: edite como quiser */
typedef struct { const char *nome; int custo, preco, estoque, poeira; float x, y; } Produto;
static Produto p[NP] = {
    {"Arroz",    22,  30, 3, 0,  90, 120},
    {"Leite",     4,   6, 3, 0, 250, 120},
    {"Celular", 700, 900, 0, 0, 410, 120},
    {"PS2",     450, 600, 0, 0, 410, 240},
    {"PS3",     565, 754, 0, 0,  90, 240},
    {"Jogo",     60, 100, 0, 0, 250, 240},
    {"Cel Basico",300,400, 0, 0, 560, 120},
    {"Cel Top",  3000,3800,0, 0, 560, 240},
};
/* estado: 0 fora, 1 indo a prateleira, 2 indo ao caixa, 3 esperando, 4 saindo */
typedef struct { int estado, prod, qtd, timer; float x, y; } Cliente;
static Cliente c[NC];

static int dinheiro = 300, vendas = 0, carga = -1;
static int nprod = 4, veic = 0, func = 0, entrega = 0, valor = 0, sel = 0, ps = 0;
static const int rival[3][NP] = {
    {31, 7, 920, 620, 780, 110, 420, 3900},
    {33, 6, 890, 650, 754, 100, 399, 4100},
    {29, 8, 950, 599, 800, 120, 450, 3850}};
static const char *loja[3] = {"Ze", "Central", "Mega"};
static int dia = 1, rep_ = 50, promo = 0, relogio = 0;
static int menor(int i) {
    int m = rival[0][i];
    for (int k = 1; k < 3; k++) if (rival[k][i] < m) m = rival[k][i];
    return m;
}
static const char *veiculo[4] = {"A pe", "Moto", "Carro", "Caminhao"};
static const int custo_v[4] = {0, 800, 8000, 30000}, tempo[4] = {40, 25, 15, 8};
static char aviso[64] = "SELECT abre a gestao";

static void caixa_ret(float x, float y, float w, float h, u64 cor) {
    gsKit_prim_sprite(gs, x, y, x + w, y + h, 1, cor);
}
static void texto(float x, float y, const char *s) {
    gsKit_fontm_print_scaled(gs, font, x, y, 2, 0.55f, RGB(255,255,255), s);
}
static int perto(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx*dx + dy*dy < 55*55;
}
static int anda(Cliente *k, float tx, float ty) {
    const float v = 1.6f;
    if (k->x < tx - v) k->x += v; else if (k->x > tx + v) k->x -= v;
    if (k->y < ty - v) k->y += v; else if (k->y > ty + v) k->y -= v;
    return perto(k->x, k->y, tx, ty);
}
static void atualiza_clientes(void) {
    for (int i = 0; i < NC; i++) {
        Cliente *k = &c[i];
        if (k->estado == 0) {
            if (rand() % (promo ? 200 : 500 - rep_*3) == 0) {
                k->estado = 1; k->x = 30; k->y = 420;
                k->prod = rand() % nprod; k->qtd = 1 + (k->prod < 2 ? rand() % 3 : 0);
                k->timer = 0;
            }
        } else if (k->estado == 1) {
            if (anda(k, p[k->prod].x, p[k->prod].y + 40)) {
                Produto *q = &p[k->prod];
                /* cliente esperto: nao leva se faltar ou estiver sujo */
                if (q->estoque >= k->qtd && q->poeira < 3 &&
                    q->preco <= menor(k->prod) * (100 + rep_/4) / 100) {
                    q->estoque -= k->qtd; k->estado = 2;
                } else { k->estado = 4; if (rep_ >= 3) rep_ -= 3; }
            }
        } else if (k->estado == 2) {
            if (anda(k, 250 + i * 60, 340)) { k->estado = 3; k->timer = 60 * 40; }
        } else if (k->estado == 3) {
            if (--k->timer <= 0) { p[k->prod].estoque += k->qtd; k->estado = 4; if (rep_ >= 5) rep_ -= 5; }
        } else if (anda(k, 30, 430)) k->estado = 0;
    }
}


/* ---------- 3D em primeira pessoa ---------- */
#define F 400.0f
#define OLHO 55.0f
static float camx = 320, camz = 330, ang = 0, hor = 224, sn = 0, cs = 1;
typedef struct { float x, y, z; } V;
typedef struct { float x0, z0, x1, z1, h0, h1, d; u64 cor; } Box;

static V cam(float wx, float h, float wz) {
    float dx = wx - camx, dz = wz - camz;
    V v = { dx*cs + dz*sn, h - OLHO, dx*sn - dz*cs };
    return v;
}
/* recorta o poligono nas bordas da tela e desenha */
static void face(V a, V b, V c_, V d, u64 cor) {
    float pl[5][4] = {{0,0,1,-4}, {-F,0,330,0}, {F,0,330,0},
                      {0,-F,hor+50,0}, {0,F,500-hor,0}};
    V in[12] = {a, b, c_, d}, out[12];
    int n = 4;
    for (int k = 0; k < 5 && n; k++) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            V u = in[i], w = in[(i+1) % n];
            float du = pl[k][0]*u.x + pl[k][1]*u.y + pl[k][2]*u.z + pl[k][3];
            float dw = pl[k][0]*w.x + pl[k][1]*w.y + pl[k][2]*w.z + pl[k][3];
            if (du >= 0) out[m++] = u;
            if ((du >= 0) != (dw >= 0)) {
                float t = du / (du - dw);
                V q = { u.x + (w.x-u.x)*t, u.y + (w.y-u.y)*t, u.z + (w.z-u.z)*t };
                out[m++] = q;
            }
        }
        n = m;
        for (int i = 0; i < n; i++) in[i] = out[i];
    }
    if (n < 3) return;
    float px[12], py[12];
    for (int i = 0; i < n; i++) {
        px[i] = 320 + F * in[i].x / in[i].z;
        py[i] = hor - F * in[i].y / in[i].z;
    }
    for (int i = 1; i < n - 1; i++)
        gsKit_prim_triangle(gs, px[0], py[0], px[i], py[i], px[i+1], py[i+1], 1, cor);
}
static u64 sombra(u64 cor, int q) {
    return RGB((int)(cor & 255)*q/10, (int)((cor>>8) & 255)*q/10, (int)((cor>>16) & 255)*q/10);
}
static void box(const Box *b) {
    float x0=b->x0, x1=b->x1, z0=b->z0, z1=b->z1, l=b->h0, h=b->h1;
    u64 k = b->cor;
    if (camx < x0) face(cam(x0,l,z0), cam(x0,l,z1), cam(x0,h,z1), cam(x0,h,z0), sombra(k,7));
    if (camx > x1) face(cam(x1,l,z0), cam(x1,l,z1), cam(x1,h,z1), cam(x1,h,z0), sombra(k,7));
    if (camz < z0) face(cam(x0,l,z0), cam(x1,l,z0), cam(x1,h,z0), cam(x0,h,z0), sombra(k,9));
    if (camz > z1) face(cam(x0,l,z1), cam(x1,l,z1), cam(x1,h,z1), cam(x0,h,z1), sombra(k,9));
    if (h < OLHO) face(cam(x0,h,z0), cam(x1,h,z0), cam(x1,h,z1), cam(x0,h,z1), k);
}
static Box nova(float x, float z, float w, float p_, float h0, float h1, u64 cor) {
    float dx = x - camx, dz = z - camz;
    Box b = { x-w/2, z-p_/2, x+w/2, z+p_/2, h0, h1, dx*dx+dz*dz, cor };
    return b;
}
static int longe(const void *a, const void *b) {
    float d = ((const Box*)b)->d - ((const Box*)a)->d;
    return (d > 0) - (d < 0);
}
static void rotulo(float wx, float h, float wz, const char *t) {
    V v = cam(wx, h, wz);
    if (v.z < 20) return;
    float px = 320 + F*v.x/v.z - 30, py = hor - F*v.y/v.z;
    if (px > 0 && px < 560 && py > 40 && py < 380) texto(px, py, t);
}
static void cena(void) {
    char s[32];
    gsKit_prim_sprite(gs, 0, hor, 640, 448, 1, RGB(120,110,95));   /* chao */
    Box par[4] = { nova(320,40,640,10,0,110,RGB(200,200,180)),
                   nova(320,460,640,10,0,110,RGB(200,200,180)),
                   nova(0,250,10,420,0,110,RGB(170,180,190)),
                   nova(640,250,10,420,0,110,RGB(170,180,190)) };
    for (int i = 0; i < 4; i++) box(&par[i]);
    Box o[NP+NC+1]; int n = 0;
    for (int i = 0; i < nprod; i++)
        o[n++] = nova(p[i].x, p[i].y, 90, 36, 0, 30,
                      p[i].poeira >= 3 ? RGB(110,100,80) : RGB(70,130,180));
    o[n++] = nova(320, 385, 180, 26, 0, 28, RGB(140,90,40));
    for (int i = 0; i < NC; i++)
        if (c[i].estado) o[n++] = nova(c[i].x, c[i].y, 18, 18, 0, 62, RGB(230,180,60));
    qsort(o, n, sizeof(Box), longe);
    for (int i = 0; i < n; i++) {
        box(&o[i]);
        /* produtos em cima da prateleira */
        if (o[i].h1 == 30) {
            float mx = (o[i].x0 + o[i].x1)/2, mz = (o[i].z0 + o[i].z1)/2;
            for (int j = 0; j < NP; j++) {
                if (p[j].x != mx || p[j].y != mz) continue;
                int q = p[j].estoque > 5 ? 5 : p[j].estoque;
                Box it[5];
                for (int k = 0; k < q; k++)
                    it[k] = nova(mx - 32 + 16*k, mz, 11, 14, 30, 44, RGB(230,230,230));
                qsort(it, q, sizeof(Box), longe);
                for (int k = 0; k < q; k++) box(&it[k]);
            }
        }
    }
    for (int i = 0; i < nprod; i++) {
        snprintf(s, sizeof s, "%s %d", p[i].nome, p[i].estoque);
        rotulo(p[i].x, 62, p[i].y, s);
    }
    for (int i = 0; i < NC; i++)
        if (c[i].estado == 3) rotulo(c[i].x, 80, c[i].y, "!");
    rotulo(320, 45, 385, "CAIXA");
    caixa_ret(316, hor-1, 9, 2, RGB(255,255,255));   /* mira */
    caixa_ret(319, hor-4, 2, 9, RGB(255,255,255));
}

static void encomenda(void) {
    if (entrega) { snprintf(aviso, sizeof aviso, "Entrega em andamento"); return; }
    int i = rand() % nprod, q = 1 + rand() % (veic + 1);
    if (p[i].estoque < q) {
        snprintf(aviso, sizeof aviso, "Pedido: %d %s (falta estoque)", q, p[i].nome);
        return;
    }
    p[i].estoque -= q; valor = q * p[i].preco + 20;
    entrega = 60 * tempo[veic];
    snprintf(aviso, sizeof aviso, "Entregando %d %s", q, p[i].nome);
}
static void arquivo(int gravar) {
    int d[8 + NP*3] = {dinheiro, vendas, nprod, veic, func, dia, rep_, promo};
    FILE *f = fopen("mc0:MERCADO.SAV", gravar ? "wb" : "rb");
    if (!f) { snprintf(aviso, sizeof aviso, "Erro no memory card"); return; }
    if (gravar) {
        for (int i = 0; i < NP; i++) {
            d[8+i*3] = p[i].estoque; d[9+i*3] = p[i].preco; d[10+i*3] = p[i].poeira;
        }
        int ok = fwrite(d, sizeof d, 1, f) == 1;
        snprintf(aviso, sizeof aviso, ok ? "Jogo salvo" : "Falha ao salvar");
    } else if (fread(d, sizeof d, 1, f) == 1) {
        dinheiro = d[0]; vendas = d[1]; nprod = d[2]; veic = d[3]; func = d[4];
        dia = d[5]; rep_ = d[6]; promo = d[7];
        for (int i = 0; i < NP; i++) {
            p[i].estoque = d[8+i*3]; p[i].preco = d[9+i*3]; p[i].poeira = d[10+i*3];
        }
        for (int i = 0; i < NC; i++) c[i].estado = 0;
        carga = -1; entrega = 0;
        snprintf(aviso, sizeof aviso, "Jogo carregado");
    }
    fclose(f);
}
static int paga(int v) {
    if (dinheiro < v) { snprintf(aviso, sizeof aviso, "Dinheiro insuficiente"); return 0; }
    dinheiro -= v; return 1;
}
static void gestao(u16 novo) {
    if (novo & PAD_UP) sel = (sel + 7) % 8;
    if (novo & PAD_DOWN) sel = (sel + 1) % 8;
    if (novo & PAD_L1) ps = (ps + nprod - 1) % nprod;
    if (novo & PAD_R1) ps = (ps + 1) % nprod;
    if (sel == 0 && (novo & PAD_RIGHT)) p[ps].preco++;
    if (sel == 0 && (novo & PAD_LEFT) && p[ps].preco > 1) p[ps].preco--;
    if (!(novo & PAD_CROSS)) return;
    if (sel == 1 && nprod < NP && paga(2000)) nprod = NP;
    if (sel == 2 && veic < 3 && paga(custo_v[veic+1])) veic++;
    if (sel == 3 && !func && paga(1500)) func = 1;
    if (sel == 4) encomenda();
    if (sel == 5) arquivo(1);
    if (sel == 6) arquivo(0);
    if (sel == 7 && !promo && paga(200)) promo = 1;
}
static void menu(void) {
    char l[8][64];
    snprintf(l[0], 64, "< %s R$%d >", p[ps].nome, p[ps].preco);
    snprintf(l[1], 64, nprod < NP ? "Ampliar loja R$2000" : "Loja ampliada");
    if (veic < 3) snprintf(l[2], 64, "Comprar %s R$%d", veiculo[veic+1], custo_v[veic+1]);
    else snprintf(l[2], 64, "Veiculo: Caminhao");
    snprintf(l[3], 64, func ? "Entregador contratado" : "Contratar entregador R$1500");
    snprintf(l[4], 64, "Aceitar encomenda");
    snprintf(l[5], 64, "Salvar");
    snprintf(l[6], 64, "Carregar");
    snprintf(l[7], 64, promo ? "Promocao ativa hoje" : "Fazer promocao R$200");
    caixa_ret(60, 70, 520, 330, RGB(20,20,20));
    for (int i = 0; i < 8; i++) {
        if (i == sel) caixa_ret(70, 95 + i*30, 10, 10, RGB(60,220,90));
        texto(90, 90 + i*30, l[i]);
    }
    char r[96];
    snprintf(r, sizeof r, "%s %d  %s %d  %s %d", loja[0], rival[0][ps],
             loja[1], rival[1][ps], loja[2], rival[2][ps]);
    texto(90, 340, r);
    texto(90, 370, "L1/R1 produto  X ok  SELECT sai");
}

int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    SifLoadModule("rom0:MCMAN", 0, NULL);
    SifLoadModule("rom0:MCSERV", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);

    gs = gsKit_init_global();
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gs->ZBuffering = GS_SETTING_OFF;
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    font = gsKit_init_fontm();
    gsKit_fontm_upload(gs, font);
    font->Spacing = 0.7f;

    int analogico = 0;
    u16 antes = 0;
    int tela = 0, atendendo = 0, troco = 0, pago = 0, frames = 0, sujeira = 0;
    float fps = 0;
    clock_t t0 = clock();
    char s[96];

    while (1) {
        struct padButtonStatus b;
        u16 agora = 0;
        int lx = 128, ly = 128, rx = 128, ry = 128;
        int st = padGetState(0, 0);
        if ((st == PAD_STATE_STABLE || st == PAD_STATE_FINDCTP1) && padRead(0, 0, &b)) {
            agora = 0xffff ^ b.btns;
            if ((b.mode >> 4) == 7) { lx = b.ljoy_h; ly = b.ljoy_v; rx = b.rjoy_h; ry = b.rjoy_v; }
            if (!analogico) {
                padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
                analogico = 1;
            }
        }
        u16 novo = agora & ~antes;
        antes = agora;

        if (tela == 0) {                       /* titulo */
            if (novo & PAD_START) { tela = 1; srand((unsigned)clock()); }
        } else if (tela == 2) {                /* pausa */
            if (novo & PAD_START) tela = 1;
        } else if (tela == 3) {                /* calculadora do caixa */
            Cliente *k = &c[atendendo];
            int certo = pago - p[k->prod].preco * k->qtd;
            if (novo & PAD_RIGHT) troco += 1;
            if (novo & PAD_LEFT)  troco -= 1;
            if (novo & PAD_UP)    troco += 10;
            if (novo & PAD_DOWN)  troco -= 10;
            if (novo & PAD_R1)    troco += 100;
            if (novo & PAD_L1)    troco -= 100;
            if (troco < 0) troco = 0;
            if (novo & PAD_CROSS) {
                if (troco == certo) {
                    dinheiro += p[k->prod].preco * k->qtd;
                    vendas++; if (rep_ < 100) rep_ += 2; k->estado = 4; tela = 1;
                } else troco = 0;              /* cliente confere! */
            }
            if (novo & PAD_CIRCLE) tela = 1;
        } else if (tela == 4) {                /* gestao */
            if (novo & PAD_SELECT) tela = 1; else gestao(novo);
        } else {                               /* jogo */
            if (novo & PAD_SELECT) tela = 4;
            if (entrega && --entrega == 0) {
                dinheiro += valor - (func ? 5 : 0);
                snprintf(aviso, sizeof aviso, "Entrega paga: R$ %d", valor);
            }
            if (++relogio >= 60 * 180) {          /* fim do dia */
                int conta = 100 + (func ? 80 : 0);
                relogio = 0; dia++; promo = 0; dinheiro -= conta;
                snprintf(aviso, sizeof aviso, "Novo dia. Contas: R$ %d", conta);
            }
            static int espera = 0;
            if (func && !entrega && ++espera > 600) { espera = 0; encomenda(); }
            if (novo & PAD_START) tela = 2;
            /* olhar: analogico direito ou setas esquerda/direita */
            if ((agora & PAD_LEFT)  || rx < 80)  ang -= 0.045f;
            if ((agora & PAD_RIGHT) || rx > 176) ang += 0.045f;
            if (ry < 80 && hor < 330) hor += 5;
            if (ry > 176 && hor > 110) hor -= 5;
            sn = sinf(ang); cs = cosf(ang);
            /* andar: analogico esquerdo ou setas cima/baixo */
            float frente = ((agora & PAD_UP) || ly < 80) - ((agora & PAD_DOWN) || ly > 176);
            float lado = (lx > 176) - (lx < 80);
            float nx = camx + 2.5f*(frente*sn + lado*cs);
            float nz = camz + 2.5f*(-frente*cs + lado*sn);
            int bate = fabsf(nx-320) < 100 && fabsf(nz-385) < 23;
            for (int i = 0; i < nprod; i++)
                if (fabsf(nx-p[i].x) < 55 && fabsf(nz-p[i].y) < 28) bate = 1;
            if (!bate) {
                if (nx > 20 && nx < 620) camx = nx;
                if (nz > 65 && nz < 435) camz = nz;
            }
            float x = camx, y = camz;

            for (int i = 0; i < nprod; i++) {
                if (!perto(x, y, p[i].x, p[i].y)) continue;
                if ((novo & PAD_CIRCLE) && carga < 0 && dinheiro >= p[i].custo) {
                    dinheiro -= p[i].custo; carga = i;      /* compra */
                }
                if ((novo & PAD_CROSS) && carga == i) { p[i].estoque++; carga = -1; }
                if (novo & PAD_SQUARE) p[i].poeira = 0;
            }
            if (novo & PAD_CROSS)
                for (int i = 0; i < NC; i++)
                    if (c[i].estado == 3 && perto(x, y, c[i].x, c[i].y)) {
                        int total = p[c[i].prod].preco * c[i].qtd;
                        pago = (total / 100 + 1) * 100;
                        atendendo = i; troco = 0; tela = 3;
                        break;
                    }
            if (++sujeira >= 60 * 15) { sujeira = 0; p[rand() % nprod].poeira++; }
            atualiza_clientes();
        }

        gsKit_clear(gs, RGB(40, 45, 60));
        if (tela == 0) {
            texto(200, 180, "MEU SUPERMERCADO");
            texto(220, 250, "Aperte START");
        } else {
            cena();
            snprintf(s, sizeof s, "R$ %d Dia %d Rep %d Mao: %s", dinheiro, dia, rep_,
                     carga < 0 ? "-" : p[carga].nome);
            texto(20, 20, s);
            texto(20, 395, aviso);
            texto(20, 425, "O comprar  X guardar/atender  [] limpar");
            if (tela == 2) texto(270, 220, "PAUSA");
            if (tela == 4) menu();
            if (tela == 3) {
                Cliente *k = &c[atendendo];
                gsKit_prim_sprite(gs, 90, 130, 550, 320, 1, RGB(20,20,20));
                snprintf(s, sizeof s, "%d x R$ %d   Pagou: R$ %d",
                         k->qtd, p[k->prod].preco, pago);
                texto(120, 160, s);
                snprintf(s, sizeof s, "Troco: R$ %d", troco);
                texto(120, 210, s);
                texto(120, 260, "Setas 1/10  L1/R1 100  X ok  O sair");
            }
        }
        snprintf(s, sizeof s, "FPS %.1f", fps);
        texto(520, 20, s);

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);

        /* FPS real: quadros contados por tempo decorrido */
        frames++;
        clock_t t = clock();
        if (t - t0 >= CLOCKS_PER_SEC / 2) {
            fps = frames * (float)CLOCKS_PER_SEC / (float)(t - t0);
            frames = 0; t0 = t;
        }
    }
    return 0;
}
