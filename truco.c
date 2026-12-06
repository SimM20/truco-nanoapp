/*
 * truco — Truco argentino 1 vs 1 contra la CPU, para iPod nano 7G.
 *
 * Toca una carta para tirarla. Los botones de abajo cambian segun el
 * momento: ENVIDO / REAL / FALTA y TRUCO / MAZO en tu turno, o
 * QUIERO / NO QUIERO (+ subir) cuando la CPU te canta algo.
 *
 * Las reglas y la IA viven en truco_core.h (probadas en la PC con
 * test_truco.c). Este archivo es solo la interfaz LVGL.
 *
 * Pantalla 240x432:
 *   0..32    puntaje + info
 *   34..74   cartas de la CPU (dorso) + mensaje de la CPU
 *   80..222  mesa: 3 bazas, fila de arriba CPU, fila de abajo vos
 *   228..332 tus 3 cartas
 *   338..430 botones (2 filas de 3)
 */
#include "hb_sdk.h"
#include "lvgl/lvgl.h"
#include "truco_core.h"

#define SCR_W 240
#define SCR_H 432

#define COL_FELT     0x0f5132
#define COL_HEADER   0x0a3a24
#define COL_TEXT     0xfff8e7
#define COL_DIM      0xa8c7b5
#define COL_MSG      0xffd166
#define COL_CARD     0xfbf6ea
#define COL_CARD_BRD 0x8a7f6a
#define COL_GOLD     0xe8c66a

/* ------------------------------------------------------------ estado */
static tc_game G;
static int s_level = 1;          /* 0 facil, 1 normal, 2 dificil, 3 experto */
static int s_target = 30;
static uint32_t s_ai_at;         /* cuando actua la CPU */
static uint32_t s_panel_at;      /* cuando mostrar el resumen de la mano */
static int s_panel_up;
static int s_in_game;

static const char *s_level_name[TC_LEVELS] = { "Facil", "Normal", "Dificil", "Experto" };
static const char *s_suit_short[4] = { "esp", "bas", "oro", "cop" };
static const uint32_t s_suit_color[4] = { 0x2f5da8, 0x2e7d32, 0xb8860b, 0xc62828 };

/* ------------------------------------------------------------ texto (sin libc) */
typedef struct { char b[160]; int k; } sbuf;
static void sb_reset(sbuf *s) { s->k = 0; s->b[0] = 0; }
static void sb_add(sbuf *s, const char *t)
{
    while (*t && s->k < (int)sizeof(s->b) - 1) s->b[s->k++] = *t++;
    s->b[s->k] = 0;
}
static void sb_int(sbuf *s, int v)
{
    char t[12]; int i = 0;
    if (v < 0) { sb_add(s, "-"); v = -v; }
    do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (i) { char c[2] = { t[--i], 0 }; sb_add(s, c); }
}
static void sb_card(sbuf *s, uint8_t c)
{
    sb_int(s, tc_num(c)); sb_add(s, " "); sb_add(s, s_suit_short[tc_suit(c)]);
}

/* ------------------------------------------------------------ helpers LVGL */
static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static void show(lv_obj_t *o, int on)
{
    if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg,
                        const lv_font_t *font, lv_obj_t **lbl_out,
                        lv_event_cb_t cb, int user)
{
    lv_obj_t *b = box(parent, x, y, w, h, bg, 8);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(b, LV_OPA_50, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = label(b, font, 0xffffff);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(l, -2, 0);
    lv_obj_center(l);
    if (lbl_out) *lbl_out = l;
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)user);
    return b;
}

static void button_color(lv_obj_t *b, uint32_t bg)
{
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
}

/* ------------------------------------------------------------ cartas */
/* Dibujo del palo con 3 rectangulos/circulos LVGL, a escala 100. */
typedef struct { int8_t x, y; uint8_t w, h, r; uint32_t c; uint8_t bw; uint32_t bc; } part_t;
static const part_t s_suit_parts[4][3] = {
    /* espada: hoja, guarda, empunadura */
    { { -3, -26,  6, 38, 2, 0x9db4d6, 1, 0x2f5da8 },
      { -13, 10, 26,  5, 2, 0x2f5da8, 0, 0 },
      { -3,  15,  6, 12, 3, 0x1e3f75, 0, 0 } },
    /* basto: palo con dos nudos */
    { { -7, -24, 14, 46, 7, 0x9c6b3a, 2, 0x2e7d32 },
      { -12, -10, 8,  8, 4, 0x2e7d32, 0, 0 },
      {  4,   4,  8,  8, 4, 0x2e7d32, 0, 0 } },
    /* oro: moneda */
    { { -18, -18, 36, 36, 18, 0xe3b21b, 3, 0xa9780a },
      { -7,  -7, 14, 14,  7, 0xf5d76e, 2, 0xa9780a },
      {  0,   0,  0,  0,  0, 0, 0, 0 } },
    /* copa: caliz, pie, base */
    { { -16, -20, 32, 22, 10, 0xc62828, 2, 0x8e1b1b },
      { -3,   1,  6, 12,  1, 0xe3b21b, 0, 0 },
      { -11, 12, 22,  6,  3, 0xe3b21b, 0, 0 } },
};

typedef struct {
    lv_obj_t *bg, *num, *part[3];
    int w, h, scale;
    uint8_t shown;
} card_w;

static card_w s_hand[3];
static card_w s_tbl[3][2];
static lv_obj_t *s_back[3];

static void card_create(card_w *cw, lv_obj_t *parent, int x, int y, int w, int h,
                        int scale, const lv_font_t *font)
{
    cw->w = w; cw->h = h; cw->scale = scale; cw->shown = TC_NONE;
    cw->bg = box(parent, x, y, w, h, COL_CARD, scale >= 90 ? 7 : 5);
    lv_obj_set_style_border_width(cw->bg, 1, 0);
    lv_obj_set_style_border_color(cw->bg, lv_color_hex(COL_CARD_BRD), 0);
    for (int i = 0; i < 3; i++) cw->part[i] = box(cw->bg, 0, 0, 1, 1, 0, 0);
    cw->num = label(cw->bg, font, 0);
    lv_obj_set_pos(cw->num, scale >= 90 ? 6 : 4, scale >= 90 ? 2 : 1);
}

static void card_set(card_w *cw, uint8_t c)
{
    if (c == TC_NONE) { show(cw->bg, 0); cw->shown = TC_NONE; return; }
    show(cw->bg, 1);
    if (cw->shown == c) return;
    cw->shown = c;
    int s = tc_suit(c);
    sbuf t; sb_reset(&t); sb_int(&t, tc_num(c));
    lv_label_set_text(cw->num, t.b);
    lv_obj_set_style_text_color(cw->num, lv_color_hex(s_suit_color[s]), 0);
    int cx = cw->w / 2, cy = cw->h / 2 + cw->h / 10;
    for (int i = 0; i < 3; i++) {
        const part_t *p = &s_suit_parts[s][i];
        lv_obj_t *o = cw->part[i];
        if (!p->w) { show(o, 0); continue; }
        show(o, 1);
        int pw = p->w * cw->scale / 100, ph = p->h * cw->scale / 100;
        if (pw < 2) pw = 2;
        if (ph < 2) ph = 2;
        lv_obj_set_pos(o, cx + p->x * cw->scale / 100, cy + p->y * cw->scale / 100);
        lv_obj_set_size(o, pw, ph);
        lv_obj_set_style_radius(o, p->r * cw->scale / 100, 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(p->c), 0);
        int bw = p->bw ? (p->bw * cw->scale + 50) / 100 : 0;
        if (p->bw && bw < 1) bw = 1;
        lv_obj_set_style_border_width(o, bw, 0);
        lv_obj_set_style_border_color(o, lv_color_hex(p->bc), 0);
    }
}

static void card_highlight(card_w *cw, int mode)  /* 0 normal, 1 gano, 2 parda */
{
    uint32_t col = mode == 1 ? 0xffc107 : mode == 2 ? 0x9e9e9e : COL_CARD_BRD;
    lv_obj_set_style_border_width(cw->bg, mode ? 3 : 1, 0);
    lv_obj_set_style_border_color(cw->bg, lv_color_hex(col), 0);
}

/* ------------------------------------------------------------ widgets */
static lv_obj_t *s_game, *s_menu, *s_panel;
static lv_obj_t *s_lbl_score, *s_lbl_score_cpu, *s_lbl_info, *s_lbl_msg;
static lv_obj_t *s_mano_chip[2];
static lv_obj_t *s_btn[6], *s_btn_lbl[6];
static int s_btn_act[6];
static lv_obj_t *s_panel_title, *s_panel_body, *s_panel_btn_lbl;
static lv_obj_t *s_lvl_btn[TC_LEVELS], *s_tgt_btn[2];
static sbuf s_msg;

/* ------------------------------------------------------------ mensajes */
static const char *call_name(int a)
{
    switch (a) {
    case A_ENVIDO:   return "ENVIDO!";
    case A_REAL:     return "REAL ENVIDO!";
    case A_FALTA:    return "FALTA ENVIDO!";
    case A_TRUCO:    return G.truco_prop == 1 ? "TRUCO!" :
                            G.truco_prop == 2 ? "QUIERO RETRUCO!" : "QUIERO VALE CUATRO!";
    case A_QUIERO:   return "QUIERO!";
    case A_NOQUIERO: return "NO QUIERO";
    case A_MAZO:     return "ME VOY AL MAZO";
    }
    return "";
}

static const char *who(int p) { return p == TC_HUMAN ? "Vos" : "CPU"; }

static void describe(int actor, int a, int env_was_pending)
{
    sb_reset(&s_msg);
    if (a <= A_PLAY2) {
        if (!G.hand_over && tc_awaiting(&G) == TC_HUMAN) sb_add(&s_msg, "Te toca");
        return;
    }
    if (env_was_pending && (a == A_QUIERO || a == A_NOQUIERO)) {
        if (a == A_QUIERO) {
            sb_add(&s_msg, "Vos "); sb_int(&s_msg, G.env_pts[0]);
            sb_add(&s_msg, " / CPU "); sb_int(&s_msg, G.env_pts[1]);
        } else {
            sb_add(&s_msg, who(actor)); sb_add(&s_msg, ": NO QUIERO");
        }
        sb_add(&s_msg, "\nEnvido +"); sb_int(&s_msg, G.env_award);
        sb_add(&s_msg, " "); sb_add(&s_msg, who(G.env_winner));
        return;
    }
    sb_add(&s_msg, who(actor)); sb_add(&s_msg, ":\n"); sb_add(&s_msg, call_name(a));
}

/* ------------------------------------------------------------ refresco */
static void refresh_buttons(void)
{
    for (int i = 0; i < 6; i++) { show(s_btn[i], 0); s_btn_act[i] = -1; }
    if (G.hand_over || tc_awaiting(&G) != TC_HUMAN) return;

    uint8_t l[A_COUNT];
    tc_legal(&G, TC_HUMAN, l);
    int slot_act[6] = { -1, -1, -1, -1, -1, -1 };
    if (G.env_pending || G.truco_prop) {
        /* respondiendo: arriba QUIERO / NO QUIERO / subir truco, abajo envidos */
        slot_act[0] = A_QUIERO; slot_act[1] = A_NOQUIERO;
        if (l[A_TRUCO]) slot_act[2] = A_TRUCO;
        if (l[A_ENVIDO]) slot_act[3] = A_ENVIDO;
        if (l[A_REAL])   slot_act[4] = A_REAL;
        if (l[A_FALTA])  slot_act[5] = A_FALTA;
    } else {
        /* tu turno: arriba envidos, abajo TRUCO y MAZO */
        if (l[A_ENVIDO]) slot_act[0] = A_ENVIDO;
        if (l[A_REAL])   slot_act[1] = A_REAL;
        if (l[A_FALTA])  slot_act[2] = A_FALTA;
        if (l[A_TRUCO])  slot_act[3] = A_TRUCO;
        slot_act[5] = A_MAZO;
    }
    for (int i = 0; i < 6; i++) {
        int a = slot_act[i];
        if (a < 0) continue;
        const char *txt = ""; uint32_t col = 0x555555;
        int next = G.truco_prop ? G.truco_prop + 1 : G.truco_level + 1;
        switch (a) {
        case A_QUIERO:   txt = "QUIERO";    col = 0x2e7d32; break;
        case A_NOQUIERO: txt = "NO\nQUIERO"; col = 0x8e1b1b; break;
        case A_ENVIDO:   txt = "ENVIDO";    col = 0x1e5aa8; break;
        case A_REAL:     txt = "REAL\nENVIDO"; col = 0x1e5aa8; break;
        case A_FALTA:    txt = "FALTA\nENVIDO"; col = 0x153f7a; break;
        case A_TRUCO:    txt = next == 1 ? "TRUCO" : next == 2 ? "RETRUCO" : "VALE 4";
                         col = 0xc75000; break;
        case A_MAZO:     txt = "MAZO";      col = 0x4a4a4a; break;
        }
        lv_label_set_text(s_btn_lbl[i], txt);
        button_color(s_btn[i], col);
        s_btn_act[i] = a;
        show(s_btn[i], 1);
    }
}

static void refresh(void)
{
    sbuf t;
    sb_reset(&t);
    sb_add(&t, "VOS "); sb_int(&t, G.score[0]);
    lv_label_set_text(s_lbl_score, t.b);
    sb_reset(&t);
    sb_add(&t, "CPU "); sb_int(&t, G.score[1]);
    lv_label_set_text(s_lbl_score_cpu, t.b);

    sb_reset(&t);
    sb_add(&t, "a "); sb_int(&t, G.target);
    lv_label_set_text(s_lbl_info, t.b);
    show(s_mano_chip[TC_HUMAN], G.mano == TC_HUMAN);
    show(s_mano_chip[TC_CPU], G.mano == TC_CPU);

    int rem = 0;
    for (int i = 0; i < 3; i++) if (!G.used[1][i]) rem++;
    for (int i = 0; i < 3; i++) show(s_back[i], i < rem);

    for (int tr = 0; tr < 3; tr++) {
        for (int p = 0; p < 2; p++) {
            card_set(&s_tbl[tr][p], G.table[tr][p]);
            int w = G.trick_win[tr];
            card_highlight(&s_tbl[tr][p], w == p ? 1 : w == 2 ? 2 : 0);
        }
    }

    int my_play = !G.hand_over && tc_awaiting(&G) == TC_HUMAN && !G.env_pending && !G.truco_prop;
    for (int i = 0; i < 3; i++) {
        card_set(&s_hand[i], G.used[0][i] ? TC_NONE : G.hand[0][i]);
        lv_obj_set_style_opa(s_hand[i].bg, my_play ? LV_OPA_COVER : LV_OPA_60, 0);
    }

    lv_label_set_text(s_lbl_msg, s_msg.b);
    refresh_buttons();
}

/* ------------------------------------------------------------ flujo */
static void after_action(int actor, int a, int env_was_pending)
{
    describe(actor, a, env_was_pending);
    uint32_t now = hb_time_uptime_ms();
    if (G.hand_over) {
        s_panel_at = now + 1300;
    } else if (tc_awaiting(&G) == TC_CPU) {
        /* si se acaba de cerrar una baza, dar tiempo a verla */
        int trick_closed = a <= A_PLAY2 && G.trick > 0 &&
                           G.table[G.trick][0] == TC_NONE && G.table[G.trick][1] == TC_NONE;
        s_ai_at = now + (trick_closed ? 1300 : 850);
    }
    refresh();
}

static void human_do(int a)
{
    if (!s_in_game || s_panel_up || G.hand_over) return;
    int envp = G.env_pending;
    if (tc_apply(&G, TC_HUMAN, a)) after_action(TC_HUMAN, a, envp);
}

static void show_panel(void)
{
    sbuf t;
    s_panel_up = 1;
    if (G.match_over)
        lv_label_set_text(s_panel_title, G.match_winner == TC_HUMAN ? "PARTIDO GANADO" : "PARTIDO PERDIDO");
    else
        lv_label_set_text(s_panel_title, G.hand_winner == TC_HUMAN ? "Ganaste la mano" : "Perdiste la mano");

    sb_reset(&t);
    if (G.env_done) {
        sb_add(&t, "Envido: +"); sb_int(&t, G.env_award); sb_add(&t, " "); sb_add(&t, who(G.env_winner));
        if (G.env_accepted) {
            sb_add(&t, " ("); sb_int(&t, G.env_pts[0]); sb_add(&t, " a "); sb_int(&t, G.env_pts[1]); sb_add(&t, ")");
        } else sb_add(&t, " (no quiso)");
        sb_add(&t, "\n");
    }
    if (G.hand_winner >= 0) {
        sb_add(&t, G.mazo_by >= 0 ? "Mazo" : G.noquiero_by >= 0 ? "Truco no querido" :
                   G.truco_level ? (G.truco_level == 1 ? "Truco" : G.truco_level == 2 ? "Retruco" : "Vale 4") : "Mano");
        sb_add(&t, ": +"); sb_int(&t, G.truco_award); sb_add(&t, " "); sb_add(&t, who(G.hand_winner));
        sb_add(&t, "\n");
    }
    /* Solo se ve lo que la CPU mostro: si gano un envido querido, enseña
     * las cartas de sus tantos. Lo que nunca jugo queda oculto. */
    if (G.env_accepted && G.env_winner == TC_CPU) {
        uint8_t ec[2];
        int n = tc_envido_cards(G.hand[TC_CPU], ec);
        sb_add(&t, "Tantos CPU: ");
        if (n == 2) {                       /* mismo palo: "6 y 7 bas" */
            sb_int(&t, tc_num(ec[0])); sb_add(&t, " y ");
        }
        sb_card(&t, ec[n - 1]);
        sb_add(&t, "\n");
    }
    sb_add(&t, "\nVOS "); sb_int(&t, G.score[0]); sb_add(&t, "  -  CPU "); sb_int(&t, G.score[1]);
    lv_label_set_text(s_panel_body, t.b);

    lv_label_set_text(s_panel_btn_lbl, G.match_over ? "MENU" : "SIGUIENTE");
    for (int i = 0; i < 6; i++) show(s_btn[i], 0);
    show(s_panel, 1);
    lv_obj_move_foreground(s_panel);
}

static void start_hand(void)
{
    s_panel_up = 0;
    show(s_panel, 0);
    sb_reset(&s_msg);
    sb_add(&s_msg, G.mano == TC_HUMAN ? "Sos mano.\nTe toca" : "Es mano la CPU");
    for (int i = 0; i < 3; i++) for (int p = 0; p < 2; p++) s_tbl[i][p].shown = TC_NONE;
    for (int i = 0; i < 3; i++) s_hand[i].shown = TC_NONE;
    s_ai_at = hb_time_uptime_ms() + 1000;
    refresh();
}

static void show_menu(int on)
{
    s_in_game = !on;
    show(s_menu, on);
    show(s_game, !on);
}

/* ------------------------------------------------------------ eventos */
static int ev_user(lv_event_t *e) { return (int)(intptr_t)lv_event_get_user_data(e); }

static void on_card(lv_event_t *e)
{
    int i = ev_user(e);
    if (!G.used[TC_HUMAN][i]) human_do(A_PLAY0 + i);
}

static void on_action(lv_event_t *e)
{
    int slot = ev_user(e);
    if (s_btn_act[slot] >= 0) human_do(s_btn_act[slot]);
}

static void on_panel(lv_event_t *e)
{
    (void)e;
    if (G.match_over) { show(s_panel, 0); s_panel_up = 0; show_menu(1); return; }
    tc_next_hand(&G);
    start_hand();
}

static void menu_refresh(void)
{
    for (int i = 0; i < TC_LEVELS; i++) button_color(s_lvl_btn[i], i == s_level ? 0xc79a2e : 0x2c5e45);
    button_color(s_tgt_btn[0], s_target == 15 ? 0xc79a2e : 0x2c5e45);
    button_color(s_tgt_btn[1], s_target == 30 ? 0xc79a2e : 0x2c5e45);
}

static void on_level(lv_event_t *e)  { s_level = ev_user(e); menu_refresh(); }
static void on_target(lv_event_t *e) { s_target = ev_user(e) ? 30 : 15; menu_refresh(); }

static void on_play(lv_event_t *e)
{
    (void)e;
    tc_seed(tc_rand() ^ (hb_time_uptime_ms() * 2654435761u));
    tc_new_match(&G, s_target);
    show_menu(0);
    start_hand();
}

/* ------------------------------------------------------------ tick */
static void on_frame(void)
{
    if (!s_in_game) return;
    uint32_t now = hb_time_uptime_ms();
    if (G.hand_over) {
        if (!s_panel_up && (int32_t)(now - s_panel_at) >= 0) show_panel();
        return;
    }
    if (tc_awaiting(&G) == TC_CPU && (int32_t)(now - s_ai_at) >= 0) {
        int envp = G.env_pending;
        int a = tc_ai_decide(&G, TC_CPU, s_level);
        if (a >= 0 && tc_apply(&G, TC_CPU, a)) after_action(TC_CPU, a, envp);
        else s_ai_at = now + 500;
    }
}

/* ------------------------------------------------------------ construccion */
static void build_menu(lv_obj_t *scr)
{
    s_menu = box(scr, 0, 0, SCR_W, SCR_H, COL_FELT, 0);

    lv_obj_t *t = label(s_menu, &lv_font_montserrat_48, COL_GOLD);
    lv_label_set_text(t, "TRUCO");
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_t *st = label(s_menu, &lv_font_montserrat_16, COL_DIM);
    lv_label_set_text(st, "argentino - vs CPU");
    lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 86);

    lv_obj_t *l1 = label(s_menu, &lv_font_montserrat_16, COL_TEXT);
    lv_label_set_text(l1, "Dificultad");
    lv_obj_set_pos(l1, 8, 118);
    for (int i = 0; i < TC_LEVELS; i++) {
        lv_obj_t *bl;
        s_lvl_btn[i] = button(s_menu, 4 + (i % 2) * 118, 142 + (i / 2) * 44, 114, 40, 0x2c5e45,
                              &lv_font_montserrat_16, &bl, on_level, i);
        lv_label_set_text(bl, s_level_name[i]);
    }

    lv_obj_t *l2 = label(s_menu, &lv_font_montserrat_16, COL_TEXT);
    lv_label_set_text(l2, "Partido");
    lv_obj_set_pos(l2, 8, 236);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *bl;
        s_tgt_btn[i] = button(s_menu, 4 + i * 118, 260, 114, 46, 0x2c5e45,
                              &lv_font_montserrat_16, &bl, on_target, i);
        lv_label_set_text(bl, i ? "a 30 puntos" : "a 15 puntos");
    }

    lv_obj_t *pl;
    button(s_menu, 30, 336, 180, 58, 0xc75000, &lv_font_montserrat_28, &pl, on_play, 0);
    lv_label_set_text(pl, "JUGAR");

    lv_obj_t *h = label(s_menu, &lv_font_montserrat_14, COL_DIM);
    lv_label_set_text(h, "Toca una carta para tirarla");
    lv_obj_align(h, LV_ALIGN_BOTTOM_MID, 0, -10);
    menu_refresh();
}

static void build_game(lv_obj_t *scr)
{
    s_game = box(scr, 0, 0, SCR_W, SCR_H, COL_FELT, 0);

    /* encabezado: [M] VOS 27  | a 30 / Dificil |  CPU 12 [M]
     * Cada puntaje en su propia columna fija, asi nunca se pisan. */
    box(s_game, 0, 0, SCR_W, 32, COL_HEADER, 0);
    s_lbl_score = label(s_game, &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_pos(s_lbl_score, 24, 5);
    s_lbl_score_cpu = label(s_game, &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_style_text_align(s_lbl_score_cpu, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(s_lbl_score_cpu, 80);
    lv_obj_set_pos(s_lbl_score_cpu, SCR_W - 24 - 80, 5);
    s_lbl_info = label(s_game, &lv_font_montserrat_14, COL_DIM);
    lv_obj_set_style_text_align(s_lbl_info, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(s_lbl_info, 40);
    lv_obj_set_pos(s_lbl_info, (SCR_W - 40) / 2, 8);
    for (int p = 0; p < 2; p++) {           /* fichita "M" = quien es mano */
        s_mano_chip[p] = box(s_game, p == TC_HUMAN ? 4 : SCR_W - 20, 8, 16, 16, COL_GOLD, 4);
        lv_obj_t *m = label(s_mano_chip[p], &lv_font_montserrat_14, COL_HEADER);
        lv_label_set_text(m, "M");
        lv_obj_center(m);
    }

    /* dorsos de la CPU */
    for (int i = 0; i < 3; i++) {
        s_back[i] = box(s_game, 6 + i * 30, 37, 26, 36, 0x8b1e2d, 4);
        lv_obj_set_style_border_width(s_back[i], 2, 0);
        lv_obj_set_style_border_color(s_back[i], lv_color_hex(COL_GOLD), 0);
        lv_obj_t *in = box(s_back[i], 5, 6, 12, 20, 0x6d1522, 2);
        (void)in;
    }

    /* mensaje */
    s_lbl_msg = label(s_game, &lv_font_montserrat_14, COL_MSG);
    lv_obj_set_width(s_lbl_msg, 140);
    lv_label_set_long_mode(s_lbl_msg, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s_lbl_msg, 98, 37);

    /* mesa: columnas alineadas con tus cartas, con el lugar marcado */
    for (int tr = 0; tr < 3; tr++)
        for (int p = 0; p < 2; p++) {
            int x = 18 + tr * 78, y = p == TC_CPU ? 80 : 154;
            lv_obj_t *slot = box(s_game, x, y, 48, 68, 0x13603c, 5);
            lv_obj_set_style_border_width(slot, 1, 0);
            lv_obj_set_style_border_color(slot, lv_color_hex(0x1f7a4f), 0);
            card_create(&s_tbl[tr][p], s_game, x, y, 48, 68, 66, &lv_font_montserrat_16);
        }

    /* tu mano */
    for (int i = 0; i < 3; i++) {
        card_create(&s_hand[i], s_game, 6 + i * 78, 228, 72, 104, 100, &lv_font_montserrat_24);
        lv_obj_add_flag(s_hand[i].bg, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_translate_y(s_hand[i].bg, -8, LV_STATE_PRESSED);
        lv_obj_add_event_cb(s_hand[i].bg, on_card, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    /* botones */
    for (int i = 0; i < 6; i++) {
        int row = i / 3, col = i % 3;
        s_btn[i] = button(s_game, 3 + col * 79, 338 + row * 48, 76, 44, 0x555555,
                          &lv_font_montserrat_14, &s_btn_lbl[i], on_action, i);
    }

    /* resumen de la mano */
    s_panel = box(s_game, 10, 76, 220, 258, 0x0b2418, 12);
    lv_obj_set_style_border_width(s_panel, 2, 0);
    lv_obj_set_style_border_color(s_panel, lv_color_hex(COL_GOLD), 0);
    s_panel_title = label(s_panel, &lv_font_montserrat_20, COL_GOLD);
    lv_obj_align(s_panel_title, LV_ALIGN_TOP_MID, 0, 12);
    s_panel_body = label(s_panel, &lv_font_montserrat_16, COL_TEXT);
    lv_obj_set_width(s_panel_body, 200);
    lv_label_set_long_mode(s_panel_body, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(s_panel_body, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_panel_body, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_t *pb = button(s_panel, 20, 196, 180, 48, 0xc75000,
                          &lv_font_montserrat_20, &s_panel_btn_lbl, on_panel, 0);
    (void)pb;
    show(s_panel, 0);
}

HB_APP_ENTRY(payload_entry)
{
    hb_trace_init();
    tc_seed(hb_time_uptime_ms() * 2654435761u + 0x5bd1e995u);

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_FELT), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    build_game(scr);
    build_menu(scr);
    show_menu(1);
    hb_lv_set_frame_cb(on_frame);
}
