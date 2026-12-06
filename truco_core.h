/*
 * truco_core.h — reglas de Truco argentino (1 vs 1, sin flor) + IA.
 *
 * Header-only y sin libc: lo incluye truco.c (la app LVGL del iPod) y
 * test_truco.c (pruebas nativas en la PC). Todo es aritmética entera
 * (el iPod compila con soft-float).
 *
 * Jugadores: 0 = humano, 1 = CPU.
 *
 * Mazo español de 40 cartas. Carta = palo*10 + indice, indice 0..9 ->
 * numeros 1,2,3,4,5,6,7,10,11,12. Palos: 0 espada, 1 basto, 2 oro, 3 copa.
 *
 * Cantos soportados:
 *   Envido, Envido-Envido, Real Envido, Falta Envido (y combinaciones).
 *   Truco, Retruco, Vale Cuatro.  "El envido esta primero": al responder
 *   un Truco en la primera baza se puede cantar envido antes.
 *   Irse al mazo.
 */
#ifndef TRUCO_CORE_H
#define TRUCO_CORE_H

#include <stdint.h>
#include <stdbool.h>

#define TC_HUMAN 0
#define TC_CPU   1
#define TC_NONE  0xFF

enum { TC_ESPADA = 0, TC_BASTO = 1, TC_ORO = 2, TC_COPA = 3 };

/* Acciones (las mismas para el humano y la CPU). */
enum {
    A_PLAY0 = 0, A_PLAY1, A_PLAY2,
    A_ENVIDO, A_REAL, A_FALTA,
    A_TRUCO,            /* truco / retruco / vale cuatro, segun el nivel */
    A_QUIERO, A_NOQUIERO,
    A_MAZO,
    A_COUNT
};

static const uint8_t tc_num_tab[10] = { 1, 2, 3, 4, 5, 6, 7, 10, 11, 12 };

static inline int tc_suit(uint8_t c) { return c / 10; }
static inline int tc_num(uint8_t c)  { return tc_num_tab[c % 10]; }

/* Jerarquia del truco: 14 = ancho de espada ... 1 = los cuatros. */
static int tc_power(uint8_t c)
{
    int n = tc_num(c), s = tc_suit(c);
    switch (n) {
    case 1:  return s == TC_ESPADA ? 14 : s == TC_BASTO ? 13 : 8;
    case 7:  return s == TC_ESPADA ? 12 : s == TC_ORO   ? 11 : 4;
    case 3:  return 10;
    case 2:  return 9;
    case 12: return 7;
    case 11: return 6;
    case 10: return 5;
    case 6:  return 3;
    case 5:  return 2;
    default: return 1;   /* 4 */
    }
}

static inline int tc_env_value(uint8_t c) { int n = tc_num(c); return n <= 7 ? n : 0; }

/* Puntos de envido de una mano (n cartas, normalmente 3). */
static int tc_envido(const uint8_t *cards, int n)
{
    int best = 0;
    for (int i = 0; i < n; i++) {
        int v = tc_env_value(cards[i]);
        if (v > best) best = v;
    }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (tc_suit(cards[i]) == tc_suit(cards[j])) {
                int v = 20 + tc_env_value(cards[i]) + tc_env_value(cards[j]);
                if (v > best) best = v;
            }
    return best;
}

/* Cartas que forman los tantos (las que se "muestran" al ganar un envido).
 * Devuelve 1 o 2 y las escribe en out. */
static int tc_envido_cards(const uint8_t cards[3], uint8_t out[2])
{
    int best = -1, n = 0;
    for (int i = 0; i < 3; i++)
        for (int j = i + 1; j < 3; j++)
            if (tc_suit(cards[i]) == tc_suit(cards[j])) {
                int v = 20 + tc_env_value(cards[i]) + tc_env_value(cards[j]);
                if (v > best) { best = v; out[0] = cards[i]; out[1] = cards[j]; n = 2; }
            }
    if (n) return 2;
    out[0] = cards[0];
    for (int i = 1; i < 3; i++)
        if (tc_env_value(cards[i]) > tc_env_value(out[0])) out[0] = cards[i];
    return 1;
}

/* ---------------------------------------------------------------- RNG */
static uint32_t tc_rng_state = 0x9E3779B9u;
static void tc_seed(uint32_t s) { tc_rng_state = s ? s : 0x9E3779B9u; }
static uint32_t tc_rand(void)
{
    uint32_t x = tc_rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return tc_rng_state = x;
}
static int tc_rand_pct(void) { return (int)(tc_rand() % 100u); }

/* --------------------------------------------------------------- game */
typedef struct {
    /* partido */
    int score[2];
    int target;            /* 15 o 30 */
    int mano;              /* quien es mano en esta mano */
    int match_over, match_winner;

    /* cartas */
    uint8_t hand[2][3];
    uint8_t used[2][3];
    uint8_t table[3][2];   /* carta jugada en cada baza por cada jugador */
    int8_t  trick_win[3];  /* -1 sin definir, 0/1 ganador, 2 parda */
    int trick;             /* baza actual 0..2 */
    int turn;              /* a quien le toca tirar carta */

    /* envido */
    uint8_t env_chain[4];  /* A_ENVIDO / A_REAL / A_FALTA en orden */
    int env_n;
    int env_caller;        /* ultimo que canto */
    int env_pending;       /* esperando respuesta */
    int env_done;
    int env_accepted;
    int env_pts[2];        /* puntos declarados (si se quiso) */
    int env_winner, env_award;

    /* truco */
    int truco_level;       /* nivel querido: 0 nada, 1 truco, 2 retruco, 3 vale 4 */
    int truco_prop;        /* nivel propuesto sin responder (0 = nada) */
    int truco_proposer;
    int truco_owner;       /* quien tiene el quiero (-1 = cualquiera) */

    /* resultado de la mano */
    int hand_over, hand_winner;
    int truco_award;       /* puntos que se llevo el ganador por truco / mazo */
    int mazo_by;           /* -1 o quien se fue al mazo */
    int noquiero_by;       /* -1 o quien no quiso el truco */

    /* ultimo evento (para la UI) */
    int last_actor, last_action;

    /* senales que dio cada jugador en esta mano (las lee la IA dificil) */
    uint8_t sig_env_call[2], sig_env_decline[2], sig_env_pass[2];
    uint8_t sig_truco_call[2], sig_truco_accept[2];

    /* memoria del partido: en cuantas manos canto cada uno (la IA dificil
     * aprende si el rival canta de mas, o sea si miente seguido) */
    int m_hands;
    int m_truco_calls[2], m_env_calls[2];
} tc_game;

static void tc_add_points(tc_game *g, int p, int n)
{
    if (g->match_over || n <= 0) return;
    g->score[p] += n;
    if (g->score[p] >= g->target) {
        g->score[p] = g->target;
        g->match_over = 1;
        g->match_winner = p;
        g->hand_over = 1;
    }
}

static void tc_new_hand(tc_game *g)
{
    uint8_t deck[40];
    for (int i = 0; i < 40; i++) deck[i] = (uint8_t)i;
    for (int i = 39; i > 0; i--) {
        int j = (int)(tc_rand() % (uint32_t)(i + 1));
        uint8_t t = deck[i]; deck[i] = deck[j]; deck[j] = t;
    }
    for (int k = 0; k < 3; k++) {
        g->hand[g->mano][k]     = deck[k * 2];
        g->hand[1 - g->mano][k] = deck[k * 2 + 1];
        g->used[0][k] = g->used[1][k] = 0;
        g->table[k][0] = g->table[k][1] = TC_NONE;
        g->trick_win[k] = -1;
    }
    g->trick = 0;
    g->turn = g->mano;
    g->env_n = 0; g->env_caller = -1; g->env_pending = 0; g->env_done = 0;
    g->env_accepted = 0; g->env_pts[0] = g->env_pts[1] = -1;
    g->env_winner = -1; g->env_award = 0;
    g->truco_level = 0; g->truco_prop = 0; g->truco_proposer = -1; g->truco_owner = -1;
    g->hand_over = 0; g->hand_winner = -1; g->truco_award = 0;
    g->mazo_by = -1; g->noquiero_by = -1;
    g->last_actor = -1; g->last_action = -1;
    for (int p = 0; p < 2; p++)
        g->sig_env_call[p] = g->sig_env_decline[p] = g->sig_env_pass[p] =
        g->sig_truco_call[p] = g->sig_truco_accept[p] = 0;
    g->m_hands++;
}

static void tc_new_match(tc_game *g, int target)
{
    g->m_hands = 0;
    for (int p = 0; p < 2; p++)
        g->m_truco_calls[p] = g->m_env_calls[p] = 0;
    g->score[0] = g->score[1] = 0;
    g->target = target;
    g->match_over = 0; g->match_winner = -1;
    g->mano = (int)(tc_rand() & 1u);
    tc_new_hand(g);
}

/* Siguiente mano: la mano pasa al otro jugador. */
static void tc_next_hand(tc_game *g)
{
    g->mano = 1 - g->mano;
    tc_new_hand(g);
}

/* Quien tiene que actuar ahora (-1 si la mano termino). */
static int tc_awaiting(const tc_game *g)
{
    if (g->hand_over) return -1;
    if (g->env_pending) return 1 - g->env_caller;
    if (g->truco_prop)  return 1 - g->truco_proposer;
    return g->turn;
}

/* Ganador de la mano segun las bazas jugadas (ndone = bazas completas).
 * Devuelve -1 si todavia no esta definido. */
static int tc_hand_winner(const int8_t tw[3], int ndone, int mano)
{
    if (ndone < 2) return -1;
    int w0 = tw[0], w1 = tw[1];
    if (ndone == 2) {
        if (w0 != 2 && w0 == w1) return w0;
        if (w0 == 2 && w1 != 2) return w1;
        if (w0 != 2 && w1 == 2) return w0;
        return -1;
    }
    int w2 = tw[2];
    if (w2 == 2) return w0 != 2 ? w0 : (w1 != 2 ? w1 : mano);
    return w2;
}

static inline int tc_truco_value(int level) { return level + 1; }

static int tc_falta_value(const tc_game *g)
{
    int lead = g->score[0] > g->score[1] ? g->score[0] : g->score[1];
    int v = g->target - lead;
    return v < 1 ? 1 : v;
}

static int tc_chain_has(const tc_game *g, int a)
{
    for (int i = 0; i < g->env_n; i++) if (g->env_chain[i] == a) return 1;
    return 0;
}

/* Puntos en juego si se quiere el envido cantado. */
static int tc_env_accept_value(const tc_game *g)
{
    if (tc_chain_has(g, A_FALTA)) return tc_falta_value(g);
    int v = 0;
    for (int i = 0; i < g->env_n; i++) v += g->env_chain[i] == A_REAL ? 3 : 2;
    return v;
}

/* Puntos que se lleva el que canto si le dicen "no quiero". */
static int tc_env_decline_value(const tc_game *g)
{
    if (g->env_n <= 1) return 1;
    int v = 0;
    for (int i = 0; i < g->env_n - 1; i++) v += g->env_chain[i] == A_REAL ? 3 : 2;
    return v;
}

static int tc_played_in(const tc_game *g, int p, int trick) { return g->table[trick][p] != TC_NONE; }

/* Puede p empezar a cantar envido ahora mismo? */
static int tc_env_can_start(const tc_game *g, int p)
{
    if (g->env_n || g->env_done || g->trick != 0) return 0;
    if (tc_played_in(g, p, 0)) return 0;
    if (g->truco_level) return 0;                 /* truco querido cierra el envido */
    if (g->truco_prop) return g->truco_prop == 1 && g->truco_proposer != p; /* envido primero */
    return g->turn == p;
}

/* Llena legal[A_COUNT] para el jugador p. Devuelve cuantas hay. */
static int tc_legal(const tc_game *g, int p, uint8_t legal[A_COUNT])
{
    int n = 0;
    for (int i = 0; i < A_COUNT; i++) legal[i] = 0;
    if (tc_awaiting(g) != p) return 0;

    if (g->env_pending) {
        legal[A_QUIERO] = legal[A_NOQUIERO] = 1; n += 2;
        int only_e = 1, ecount = 0;
        for (int i = 0; i < g->env_n; i++) {
            if (g->env_chain[i] != A_ENVIDO) only_e = 0; else ecount++;
        }
        if (only_e && ecount < 2) { legal[A_ENVIDO] = 1; n++; }
        if (!tc_chain_has(g, A_REAL) && !tc_chain_has(g, A_FALTA)) { legal[A_REAL] = 1; n++; }
        if (!tc_chain_has(g, A_FALTA)) { legal[A_FALTA] = 1; n++; }
        return n;
    }
    if (g->truco_prop) {
        legal[A_QUIERO] = legal[A_NOQUIERO] = 1; n += 2;
        if (g->truco_prop < 3) { legal[A_TRUCO] = 1; n++; }
        if (tc_env_can_start(g, p)) { legal[A_ENVIDO] = legal[A_REAL] = legal[A_FALTA] = 1; n += 3; }
        return n;
    }
    for (int i = 0; i < 3; i++) if (!g->used[p][i]) { legal[A_PLAY0 + i] = 1; n++; }
    if (tc_env_can_start(g, p)) { legal[A_ENVIDO] = legal[A_REAL] = legal[A_FALTA] = 1; n += 3; }
    if (g->truco_level < 3 && (g->truco_owner < 0 || g->truco_owner == p)) { legal[A_TRUCO] = 1; n++; }
    legal[A_MAZO] = 1; n++;
    return n;
}

static void tc_end_hand(tc_game *g, int winner, int pts)
{
    g->hand_over = 1;
    g->hand_winner = winner;
    g->truco_award = pts;
    tc_add_points(g, winner, pts);
}

static void tc_resolve_envido(tc_game *g, int accepted)
{
    g->env_pending = 0;
    g->env_done = 1;
    g->env_accepted = accepted;
    if (accepted) {
        int v = tc_env_accept_value(g);
        g->env_pts[0] = tc_envido(g->hand[0], 3);
        g->env_pts[1] = tc_envido(g->hand[1], 3);
        int w = g->env_pts[0] > g->env_pts[1] ? 0 :
                g->env_pts[1] > g->env_pts[0] ? 1 : g->mano;
        g->env_winner = w;
        g->env_award = v;
        tc_add_points(g, w, v);
    } else {
        g->env_winner = g->env_caller;
        g->env_award = tc_env_decline_value(g);
        tc_add_points(g, g->env_caller, g->env_award);
    }
}

/* Aplica una accion. Devuelve 1 si era legal. */
static int tc_apply(tc_game *g, int p, int a)
{
    uint8_t legal[A_COUNT];
    tc_legal(g, p, legal);
    if (a < 0 || a >= A_COUNT || !legal[a]) return 0;
    g->last_actor = p;
    g->last_action = a;

    /* senales para la IA */
    if (a <= A_PLAY2 && tc_env_can_start(g, p)) g->sig_env_pass[p] = 1;
    if (a == A_ENVIDO || a == A_REAL || a == A_FALTA) {
        if (!g->sig_env_call[p]) g->m_env_calls[p]++;
        g->sig_env_call[p] = 1;
    }
    if (a == A_NOQUIERO && g->env_pending) g->sig_env_decline[p] = 1;
    if (a == A_TRUCO) {
        if (!g->sig_truco_call[p]) g->m_truco_calls[p]++;
        g->sig_truco_call[p] = 1;
    }
    if (a == A_QUIERO && !g->env_pending) g->sig_truco_accept[p] = 1;

    switch (a) {
    case A_PLAY0: case A_PLAY1: case A_PLAY2: {
        int i = a - A_PLAY0;
        int t = g->trick;
        g->used[p][i] = 1;
        g->table[t][p] = g->hand[p][i];
        if (!tc_played_in(g, 1 - p, t)) { g->turn = 1 - p; break; }
        int pw0 = tc_power(g->table[t][0]), pw1 = tc_power(g->table[t][1]);
        int w = pw0 > pw1 ? 0 : pw1 > pw0 ? 1 : 2;
        g->trick_win[t] = (int8_t)w;
        int hw = tc_hand_winner(g->trick_win, t + 1, g->mano);
        if (hw >= 0) { tc_end_hand(g, hw, tc_truco_value(g->truco_level)); break; }
        g->trick = t + 1;
        g->turn = (w == 2) ? g->mano : w;
        break;
    }
    case A_ENVIDO: case A_REAL: case A_FALTA:
        g->env_chain[g->env_n++] = (uint8_t)a;
        g->env_caller = p;
        g->env_pending = 1;
        break;
    case A_QUIERO:
        if (g->env_pending) tc_resolve_envido(g, 1);
        else { g->truco_level = g->truco_prop; g->truco_prop = 0; g->truco_owner = p; }
        break;
    case A_NOQUIERO:
        if (g->env_pending) tc_resolve_envido(g, 0);
        else {
            g->noquiero_by = p;
            int pts = g->truco_prop;          /* = valor del nivel anterior */
            g->truco_prop = 0;
            tc_end_hand(g, g->truco_proposer, pts);
        }
        break;
    case A_TRUCO:
        if (g->truco_prop) {                 /* subir = querer + proponer */
            g->truco_level = g->truco_prop;
            g->truco_prop++;
        } else {
            g->truco_prop = g->truco_level + 1;
        }
        g->truco_proposer = p;
        break;
    case A_MAZO: {
        int pts = tc_truco_value(g->truco_level);
        if (g->trick == 0 && !g->env_n && !g->env_done) pts += 1;  /* envido no jugado */
        g->mazo_by = p;
        tc_end_hand(g, 1 - p, pts);
        break;
    }
    }
    return 1;
}

/* ================================================================== IA */

typedef struct {
    int samples;        /* manos rivales simuladas (Monte Carlo) */
    int env_call;       /* % minimo de ganar el envido para cantarlo */
    int env_raise;      /* % para subir el envido */
    int truco_call;     /* % de ganar la mano para cantar truco */
    int truco_raise;    /* % para retrucar / vale cuatro */
    int truco_accept;   /* % para querer el truco */
    int bluff;          /* % de mentir */
    int noise;          /* % de jugar una carta "a lo bruto" */
    int use_info;       /* usa los puntos de envido que mostro el rival */
    int peek;           /* % de simulaciones con tu mano real ("intuicion") */
} tc_ai_cfg;

#define TC_LEVELS 4
static tc_ai_cfg tc_ai_levels[TC_LEVELS] = {
    /* facil   */ {  12, 80, 95, 85, 95, 55,  0, 40, 0,  0 },
    /* normal  */ {  40, 64, 84, 68, 84, 42,  8, 10, 0,  0 },
    /* dificil */ { 120, 58, 78, 66, 82, 40,  6,  0, 1,  0 },
    /* experto */ { 120, 58, 78, 66, 82, 40,  6,  0, 1, 20 },
};

#define TC_MAX_SAMPLES 120

/* Que tan seguido canta un jugador "honesto" (calibrado en simulacion) */
#ifndef TC_NORMAL_TRUCO_PCT
#define TC_NORMAL_TRUCO_PCT 50
#endif
#ifndef TC_NORMAL_ENV_PCT
#define TC_NORMAL_ENV_PCT 35
#endif
#ifndef TC_LOOSE_MAX
#define TC_LOOSE_MAX 400
#endif

/* Mano rival simulada: cartas que todavia no jugo. */
typedef struct { uint8_t c[3]; uint8_t n; } tc_opp_sample;

/* Que tan creible es que el rival tenga esta mano (0..100), segun lo que
 * canto, quiso o no quiso. Solo lo usa el nivel dificil. */
/* Cuanto mas seguido canta el rival que lo "normal", menos le creo.
 * Devuelve un factor en % (100 = le creo, 400 = canta 4 veces de mas).
 * Arranca suponiendo 6 manos a la tasa normal, asi no saca conclusiones
 * apuradas en las primeras manos. */
static int tc_loose(int calls, int hands, int normal_pct)
{
    int rate = (100 * calls + normal_pct * 6) / (hands + 6);
    int lf = rate * 100 / normal_pct;
    return lf < 100 ? 100 : lf > TC_LOOSE_MAX ? TC_LOOSE_MAX : lf;
}

static int tc_believe(int w, int lf) { w = w * lf / 100; return w > 100 ? 100 : w; }

static int tc_sample_weight(const tc_game *g, int opp, const uint8_t full[3], int use_env)
{
    int w = 100;
    int env = tc_envido(full, 3);
    int lf_env = tc_loose(g->m_env_calls[opp], g->m_hands, TC_NORMAL_ENV_PCT);
    int lf_tru = tc_loose(g->m_truco_calls[opp], g->m_hands, TC_NORMAL_TRUCO_PCT);
    if (g->env_accepted && g->env_pts[opp] >= 0) {
        if (use_env && env != g->env_pts[opp]) return 0;     /* dato exacto */
    } else {
        if (g->sig_env_call[opp])    w = w * (env >= 29 ? 100 : env >= 27 ? tc_believe(70, lf_env) :
                                              env >= 24 ? tc_believe(35, lf_env) : tc_believe(12, lf_env)) / 100;
        if (g->sig_env_decline[opp]) w = w * (env <= 25 ? 100 : env <= 28 ? 35 : 8) / 100;
        if (g->sig_env_pass[opp])    w = w * (env <= 26 ? 100 : env <= 29 ? 45 : 20) / 100;
    }
    int p0 = tc_power(full[0]), p1 = tc_power(full[1]), p2 = tc_power(full[2]);
    int hi = p0, mid = p1;
    if (mid > hi) { int t = hi; hi = mid; mid = t; }
    if (p2 > hi) { mid = hi; hi = p2; } else if (p2 > mid) mid = p2;
    int top = hi + mid;
    if (g->sig_truco_call[opp])        w = w * (top >= 22 ? 100 : top >= 18 ? tc_believe(65, lf_tru) :
                                                top >= 14 ? tc_believe(35, lf_tru) : tc_believe(15, lf_tru)) / 100;
    else if (g->sig_truco_accept[opp]) w = w * (top >= 18 ? 100 : top >= 14 ? 65 : 35) / 100;
    return w;
}

static int tc_gen_samples(const tc_game *g, int me, const tc_ai_cfg *cfg,
                          int want_env_info, tc_opp_sample *out, int nwant)
{
    int opp = 1 - me;
    uint8_t seen[40];
    for (int i = 0; i < 40; i++) seen[i] = 0;
    for (int i = 0; i < 3; i++) seen[g->hand[me][i]] = 1;
    uint8_t opp_played[3]; int np = 0;
    for (int t = 0; t < 3; t++)
        if (g->table[t][opp] != TC_NONE) { seen[g->table[t][opp]] = 1; opp_played[np++] = g->table[t][opp]; }
    uint8_t pool[40]; int pn = 0;
    for (int i = 0; i < 40; i++) if (!seen[i]) pool[pn++] = (uint8_t)i;
    int k = 3 - np;

    for (int s = 0; s < nwant; s++) {
        tc_opp_sample smp, best; int best_w = -1;
        for (int tries = 0; tries < 40; tries++) {
            /* elegir k cartas distintas del pool */
            for (int j = 0; j < k; j++) {
                int r = j + (int)(tc_rand() % (uint32_t)(pn - j));
                uint8_t t = pool[j]; pool[j] = pool[r]; pool[r] = t;
                smp.c[j] = pool[j];
            }
            smp.n = (uint8_t)k;
            if (!cfg->use_info) { best = smp; break; }
            uint8_t full[3]; int fn = 0;
            for (int j = 0; j < np; j++) full[fn++] = opp_played[j];
            for (int j = 0; j < k; j++) full[fn++] = smp.c[j];
            int w = tc_sample_weight(g, opp, full, want_env_info);
            if (w > best_w) { best = smp; best_w = w; }
            if (tc_rand_pct() < w) { best = smp; break; }   /* muestreo por rechazo */
        }
        if (cfg->peek && tc_rand_pct() < cfg->peek) {   /* intuicion: mano real */
            int j = 0;
            for (int i = 0; i < 3; i++) if (!g->used[opp][i]) best.c[j++] = g->hand[opp][i];
            best.n = (uint8_t)j;
        }
        out[s] = best;
    }
    return nwant;
}

/* Estado minimo para resolver las bazas restantes con informacion perfecta. */
typedef struct {
    uint8_t c[2][3]; uint8_t n[2];
    int8_t tw[3];
    int trick, turn, mano;
    int lead_player; uint8_t lead_card;
} tc_ss;

static int tc_solve(const tc_ss *s);

static int tc_ss_play(const tc_ss *s, int idx)
{
    tc_ss t = *s;
    int p = t.turn;
    uint8_t card = t.c[p][idx];
    t.c[p][idx] = t.c[p][t.n[p] - 1];
    t.n[p]--;
    if (t.lead_player < 0) {
        t.lead_player = p; t.lead_card = card; t.turn = 1 - p;
        return tc_solve(&t);
    }
    int pl = tc_power(t.lead_card), pc = tc_power(card);
    int w = pl > pc ? t.lead_player : pc > pl ? p : 2;
    t.tw[t.trick] = (int8_t)w;
    int hw = tc_hand_winner(t.tw, t.trick + 1, t.mano);
    if (hw >= 0) return hw;
    t.trick++;
    t.lead_player = -1;
    t.turn = (w == 2) ? t.mano : w;
    return tc_solve(&t);
}

static int tc_solve(const tc_ss *s)
{
    int p = s->turn;
    for (int i = 0; i < s->n[p]; i++)
        if (tc_ss_play(s, i) == p) return p;
    return 1 - p;
}

static void tc_ss_from(const tc_game *g, int me, const tc_opp_sample *smp, tc_ss *s)
{
    int opp = 1 - me;
    s->n[me] = 0;
    for (int i = 0; i < 3; i++) if (!g->used[me][i]) s->c[me][s->n[me]++] = g->hand[me][i];
    s->n[opp] = smp->n;
    for (int i = 0; i < smp->n; i++) s->c[opp][i] = smp->c[i];
    for (int i = 0; i < 3; i++) s->tw[i] = g->trick_win[i];
    s->trick = g->trick; s->turn = g->turn; s->mano = g->mano;
    s->lead_player = -1; s->lead_card = TC_NONE;
    int t = g->trick;
    if (g->table[t][0] != TC_NONE) { s->lead_player = 0; s->lead_card = g->table[t][0]; }
    else if (g->table[t][1] != TC_NONE) { s->lead_player = 1; s->lead_card = g->table[t][1]; }
}

/* % de ganar las bazas (informacion perfecta por muestra). */
static int tc_ai_truco_pct(const tc_game *g, int me, const tc_opp_sample *smp, int ns)
{
    int wins = 0;
    for (int s = 0; s < ns; s++) {
        tc_ss st; tc_ss_from(g, me, &smp[s], &st);
        if (tc_solve(&st) == me) wins++;
    }
    return ns ? wins * 100 / ns : 50;
}

/* % de ganar el envido. */
static int tc_ai_env_pct(const tc_game *g, int me, const tc_opp_sample *smp, int ns)
{
    int opp = 1 - me;
    int mine = tc_envido(g->hand[me], 3);
    int wins = 0;
    for (int s = 0; s < ns; s++) {
        uint8_t full[3]; int fn = 0;
        for (int t = 0; t < 3; t++) if (g->table[t][opp] != TC_NONE) full[fn++] = g->table[t][opp];
        for (int j = 0; j < smp[s].n && fn < 3; j++) full[fn++] = smp[s].c[j];
        int theirs = tc_envido(full, 3);
        if (mine > theirs || (mine == theirs && g->mano == me)) wins++;
    }
    return ns ? wins * 100 / ns : 50;
}

/* Utilidad en puntos, con peso extra si gana o pierde el partido. */
static int tc_gain(const tc_game *g, int p, int pts)
{
    return g->score[p] + pts >= g->target ? 40 : pts;
}

/* Carta "a lo bruto": la mas baja que gana, o la mas baja. */
static int tc_ai_simple_card(const tc_game *g, int me)
{
    int opp = 1 - me, t = g->trick;
    int lowest = -1, lowest_win = -1;
    for (int i = 0; i < 3; i++) {
        if (g->used[me][i]) continue;
        int pw = tc_power(g->hand[me][i]);
        if (lowest < 0 || pw < tc_power(g->hand[me][lowest])) lowest = i;
        if (g->table[t][opp] != TC_NONE && pw > tc_power(g->table[t][opp]))
            if (lowest_win < 0 || pw < tc_power(g->hand[me][lowest_win])) lowest_win = i;
    }
    if (g->table[t][opp] != TC_NONE) return lowest_win >= 0 ? lowest_win : lowest;
    /* abriendo la baza: al azar */
    int opts[3], n = 0;
    for (int i = 0; i < 3; i++) if (!g->used[me][i]) opts[n++] = i;
    return opts[tc_rand() % (uint32_t)n];
}

static int tc_ai_best_card(const tc_game *g, int me, const tc_opp_sample *smp, int ns)
{
    int best = -1, best_w = -1;
    for (int i = 0; i < 3; i++) {
        if (g->used[me][i]) continue;
        int wins = 0;
        for (int s = 0; s < ns; s++) {
            tc_ss st; tc_ss_from(g, me, &smp[s], &st);
            /* indice de la carta i dentro de st.c[me] */
            int idx = 0;
            for (int k = 0; k < st.n[me]; k++) if (st.c[me][k] == g->hand[me][i]) idx = k;
            if (tc_ss_play(&st, idx) == me) wins++;
        }
        /* empate: guardar la carta mas alta, tirar la mas baja */
        if (wins > best_w || (wins == best_w &&
            tc_power(g->hand[me][i]) < tc_power(g->hand[me][best]))) {
            best = i; best_w = wins;
        }
    }
    return best;
}

/* Elige que canto de envido hacer (o -1 para no cantar). */
static int tc_ai_env_start(const tc_game *g, int me, const tc_ai_cfg *cfg, int pe, const uint8_t *legal)
{
    if (!legal[A_ENVIDO]) return -1;
    if (pe >= 92 && cfg->env_raise < 90 && tc_falta_value(g) <= 6 + g->score[1 - me] / 3) return A_FALTA;
    if (pe >= cfg->env_raise) return A_REAL;
    if (pe >= cfg->env_call) return A_ENVIDO;
    if (cfg->bluff && tc_rand_pct() < cfg->bluff) return A_ENVIDO;
    return -1;
}

static int tc_ai_decide(const tc_game *g, int me, int level)
{
    const tc_ai_cfg *cfg = &tc_ai_levels[level < 0 ? 0 : level >= TC_LEVELS ? TC_LEVELS - 1 : level];
    uint8_t legal[A_COUNT];
    if (!tc_legal(g, me, legal)) return -1;
    int opp = 1 - me;

    static tc_opp_sample smp[TC_MAX_SAMPLES];
    int ns = cfg->samples > TC_MAX_SAMPLES ? TC_MAX_SAMPLES : cfg->samples;

    /* ---- responder envido ---- */
    if (g->env_pending) {
        tc_gen_samples(g, me, cfg, 0, smp, ns);
        int pe = tc_ai_env_pct(g, me, smp, ns);
        if (pe >= cfg->env_raise || (cfg->bluff && tc_rand_pct() < cfg->bluff / 3)) {
            if (legal[A_REAL]) return A_REAL;
            if (legal[A_ENVIDO]) return A_ENVIDO;
            if (legal[A_FALTA] && pe >= 90) return A_FALTA;
        }
        int acc = tc_env_accept_value(g), dec = tc_env_decline_value(g);
        int ev_acc = pe * tc_gain(g, me, acc) - (100 - pe) * tc_gain(g, opp, acc);
        int ev_dec = -100 * tc_gain(g, opp, dec);
        int yes = ev_acc >= ev_dec;
        if (cfg->noise && tc_rand_pct() < cfg->noise / 2) yes = !yes;
        return yes ? A_QUIERO : A_NOQUIERO;
    }

    /* ---- responder truco ---- */
    if (g->truco_prop) {
        if (legal[A_ENVIDO]) {             /* el envido esta primero */
            tc_gen_samples(g, me, cfg, 0, smp, ns);
            int pe = tc_ai_env_pct(g, me, smp, ns);
            int e = tc_ai_env_start(g, me, cfg, pe, legal);
            if (e >= 0) return e;
        }
        tc_gen_samples(g, me, cfg, 1, smp, ns);
        int q = tc_ai_truco_pct(g, me, smp, ns);
        int L = g->truco_prop;
        if (legal[A_TRUCO] && (q >= cfg->truco_raise ||
            (cfg->bluff && q >= 30 && tc_rand_pct() < cfg->bluff / 2)))
            return A_TRUCO;
        int yes = q >= cfg->truco_accept;
        if (g->score[opp] + L >= g->target) yes = 1;        /* si no quiero, pierdo igual */
        if (cfg->noise && tc_rand_pct() < cfg->noise / 2) yes = !yes;
        return yes ? A_QUIERO : A_NOQUIERO;
    }

    /* ---- mi turno ---- */
    if (legal[A_ENVIDO]) {
        tc_gen_samples(g, me, cfg, 0, smp, ns);
        int pe = tc_ai_env_pct(g, me, smp, ns);
        int e = tc_ai_env_start(g, me, cfg, pe, legal);
        if (e >= 0) return e;
    }
    tc_gen_samples(g, me, cfg, 1, smp, ns);
    if (legal[A_TRUCO]) {
        int q = tc_ai_truco_pct(g, me, smp, ns);
        int thr = g->truco_level == 0 ? cfg->truco_call : cfg->truco_raise;
        int bluff = cfg->bluff && g->trick > 0 && tc_rand_pct() < cfg->bluff;
        if (q >= thr || bluff) return A_TRUCO;
    }
    int card;
    if (cfg->noise && tc_rand_pct() < cfg->noise) card = tc_ai_simple_card(g, me);
    else card = tc_ai_best_card(g, me, smp, ns);
    return A_PLAY0 + card;
}

#endif /* TRUCO_CORE_H */
