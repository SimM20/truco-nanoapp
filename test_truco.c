/*
 * test_truco.c — pruebas nativas (en la PC) de truco_core.h.
 *
 * No se compila en la app (el Makefile solo usa truco.c). Para correrlas:
 *   cc -std=c11 -Wall -Wextra -O2 -o test_truco apps/truco/test_truco.c && ./test_truco
 */
#include "truco_core.h"
#include <stdio.h>

static int g_fail = 0;
static void check(int cond, const char *what)
{
    if (!cond) { printf("FALLA: %s\n", what); g_fail++; }
}

/* carta a partir de numero y palo */
static uint8_t C(int num, int suit)
{
    for (int i = 0; i < 10; i++) if (tc_num_tab[i] == num) return (uint8_t)(suit * 10 + i);
    return TC_NONE;
}

static void test_power(void)
{
    check(tc_power(C(1, TC_ESPADA)) > tc_power(C(1, TC_BASTO)), "ancho espada > ancho basto");
    check(tc_power(C(1, TC_BASTO)) > tc_power(C(7, TC_ESPADA)), "ancho basto > 7 espada");
    check(tc_power(C(7, TC_ESPADA)) > tc_power(C(7, TC_ORO)), "7 espada > 7 oro");
    check(tc_power(C(7, TC_ORO)) > tc_power(C(3, TC_COPA)), "7 oro > 3");
    check(tc_power(C(3, TC_BASTO)) > tc_power(C(2, TC_ESPADA)), "3 > 2");
    check(tc_power(C(2, TC_ORO)) > tc_power(C(1, TC_COPA)), "2 > ancho falso");
    check(tc_power(C(1, TC_ORO)) == tc_power(C(1, TC_COPA)), "anchos falsos iguales");
    check(tc_power(C(1, TC_COPA)) > tc_power(C(12, TC_ESPADA)), "ancho falso > 12");
    check(tc_power(C(12, TC_ORO)) > tc_power(C(11, TC_ORO)), "12 > 11");
    check(tc_power(C(11, TC_ORO)) > tc_power(C(10, TC_ORO)), "11 > 10");
    check(tc_power(C(10, TC_ORO)) > tc_power(C(7, TC_COPA)), "10 > 7 falso");
    check(tc_power(C(7, TC_BASTO)) == tc_power(C(7, TC_COPA)), "7 falsos iguales");
    check(tc_power(C(7, TC_COPA)) > tc_power(C(6, TC_COPA)), "7 falso > 6");
    check(tc_power(C(5, TC_COPA)) > tc_power(C(4, TC_ESPADA)), "5 > 4");
}

static void test_envido(void)
{
    uint8_t h1[3] = { C(7, TC_ESPADA), C(6, TC_ESPADA), C(1, TC_ORO) };
    check(tc_envido(h1, 3) == 33, "envido 33");
    uint8_t h2[3] = { C(12, TC_COPA), C(11, TC_COPA), C(4, TC_ORO) };
    check(tc_envido(h2, 3) == 20, "dos figuras del mismo palo = 20");
    uint8_t h3[3] = { C(5, TC_ESPADA), C(7, TC_BASTO), C(2, TC_COPA) };
    check(tc_envido(h3, 3) == 7, "sin palo repetido = carta mas alta");
    uint8_t h4[3] = { C(10, TC_ESPADA), C(11, TC_BASTO), C(12, TC_COPA) };
    check(tc_envido(h4, 3) == 0, "solo figuras = 0");
    uint8_t h5[3] = { C(1, TC_ORO), C(2, TC_ORO), C(7, TC_ORO) };
    check(tc_envido(h5, 3) == 29, "tres del mismo palo = mejores dos");

    uint8_t ec[2];
    check(tc_envido_cards(h1, ec) == 2 && ec[0] == C(7, TC_ESPADA) && ec[1] == C(6, TC_ESPADA),
          "tantos 33 = 7 y 6 de espada");
    check(tc_envido_cards(h5, ec) == 2 && ec[0] == C(2, TC_ORO) && ec[1] == C(7, TC_ORO),
          "tantos 29 = 2 y 7 de oro");
    check(tc_envido_cards(h3, ec) == 1 && ec[0] == C(7, TC_BASTO), "sin palo: la carta mas alta");
    check(tc_envido_cards(h4, ec) == 1 && tc_env_value(ec[0]) == 0, "solo figuras: una figura");
}

static void test_hand_winner(void)
{
    int8_t a[3] = { 0, 0, -1 };  check(tc_hand_winner(a, 2, 1) == 0, "gana 2 bazas");
    int8_t b[3] = { 2, 1, -1 };  check(tc_hand_winner(b, 2, 0) == 1, "parda primera, define segunda");
    int8_t c[3] = { 1, 2, -1 };  check(tc_hand_winner(c, 2, 0) == 1, "parda segunda, gana el de primera");
    int8_t d[3] = { 0, 1, -1 };  check(tc_hand_winner(d, 2, 0) == -1, "1 a 1 sigue");
    int8_t e[3] = { 0, 1, 2 };   check(tc_hand_winner(e, 3, 1) == 0, "parda tercera, gana el de primera");
    int8_t f[3] = { 2, 2, 2 };   check(tc_hand_winner(f, 3, 1) == 1, "todas pardas, gana la mano");
    int8_t h[3] = { 2, 2, 0 };   check(tc_hand_winner(h, 3, 1) == 0, "dos pardas, define tercera");
}

static tc_game G;

static void setup_hand(uint8_t h0a, uint8_t h0b, uint8_t h0c,
                       uint8_t h1a, uint8_t h1b, uint8_t h1c, int mano)
{
    tc_new_match(&G, 30);
    G.mano = mano;
    tc_new_hand(&G);
    G.hand[0][0] = h0a; G.hand[0][1] = h0b; G.hand[0][2] = h0c;
    G.hand[1][0] = h1a; G.hand[1][1] = h1b; G.hand[1][2] = h1c;
}

static void test_envido_chain(void)
{
    /* Envido - Envido - Real - no quiero: 4 puntos al que canto real */
    setup_hand(C(7, 0), C(6, 0), C(4, 1), C(1, 2), C(2, 3), C(4, 3), 0);
    check(tc_apply(&G, 0, A_ENVIDO), "humano canta envido");
    check(!tc_apply(&G, 0, A_QUIERO), "no puede responder su propio canto");
    check(tc_apply(&G, 1, A_ENVIDO), "cpu envido envido");
    uint8_t l[A_COUNT]; tc_legal(&G, 0, l);
    check(!l[A_ENVIDO], "no hay tercer envido");
    check(l[A_REAL] && l[A_FALTA], "real y falta disponibles");
    check(tc_apply(&G, 0, A_REAL), "humano real envido");
    tc_legal(&G, 1, l);
    check(!l[A_REAL] && !l[A_ENVIDO] && l[A_FALTA], "tras real solo falta");
    check(tc_apply(&G, 1, A_NOQUIERO), "cpu no quiere");
    check(G.score[0] == 4, "E-E-R no querido = 4");
    check(tc_awaiting(&G) == 0, "vuelve el turno al mano");

    /* Envido querido: gana 33 contra 4, 2 puntos */
    setup_hand(C(7, 0), C(6, 0), C(4, 1), C(1, 2), C(12, 3), C(4, 3), 1);
    check(tc_apply(&G, 1, A_ENVIDO), "cpu envido");
    check(tc_apply(&G, 0, A_QUIERO), "humano quiere");
    check(G.score[0] == 2 && G.env_pts[0] == 33 && G.env_pts[1] == 24, "humano gana envido 33 a 24");

    /* Empate de envido: gana la mano */
    setup_hand(C(7, 0), C(4, 1), C(5, 2), C(7, 1), C(4, 2), C(5, 3), 1);
    tc_apply(&G, 1, A_REAL); tc_apply(&G, 0, A_QUIERO);
    check(G.score[1] == 3, "empate 7 a 7 gana la mano (cpu), real = 3");

    /* Falta envido: lo que le falta al que va ganando */
    setup_hand(C(7, 0), C(6, 0), C(4, 1), C(1, 2), C(12, 3), C(4, 3), 0);
    G.score[0] = 10; G.score[1] = 22;
    tc_apply(&G, 0, A_FALTA); tc_apply(&G, 1, A_QUIERO);
    check(G.score[0] == 18, "falta envido = 30-22 = 8");

    /* Envido no se puede despues de tirar carta */
    setup_hand(C(7, 0), C(6, 0), C(4, 1), C(1, 2), C(12, 3), C(4, 3), 0);
    tc_apply(&G, 0, A_PLAY0);
    tc_legal(&G, 1, l); check(l[A_ENVIDO], "el pie puede cantar envido antes de tirar");
    tc_apply(&G, 1, A_PLAY0);
    tc_legal(&G, 1, l); check(!l[A_ENVIDO], "en segunda baza no hay envido");
}

static void test_truco_chain(void)
{
    uint8_t l[A_COUNT];
    setup_hand(C(1, 0), C(1, 1), C(7, 0), C(4, 1), C(4, 2), C(5, 3), 0);
    check(tc_apply(&G, 0, A_TRUCO), "humano truco");
    tc_legal(&G, 1, l);
    check(l[A_ENVIDO], "envido esta primero");
    check(tc_apply(&G, 1, A_ENVIDO), "cpu canta envido sobre el truco");
    check(tc_apply(&G, 0, A_QUIERO), "humano quiere envido");
    check(tc_awaiting(&G) == 1, "cpu todavia debe responder el truco");
    check(tc_apply(&G, 1, A_TRUCO), "cpu retruco");
    check(G.truco_level == 1 && G.truco_prop == 2, "retruco implica truco querido");
    check(tc_apply(&G, 0, A_TRUCO), "humano vale cuatro");
    tc_legal(&G, 1, l); check(!l[A_TRUCO], "no hay mas despues de vale cuatro");
    int before = G.score[0];
    check(tc_apply(&G, 1, A_NOQUIERO), "cpu no quiere vale cuatro");
    check(G.score[0] - before == 3 && G.hand_over, "vale cuatro no querido = 3");

    /* Solo el que tiene el quiero puede subir */
    setup_hand(C(1, 0), C(1, 1), C(7, 0), C(4, 1), C(4, 2), C(5, 3), 0);
    tc_apply(&G, 0, A_TRUCO); tc_apply(&G, 1, A_QUIERO);
    tc_legal(&G, 0, l); check(!l[A_TRUCO], "el que canto no puede retrucar");
    tc_apply(&G, 0, A_PLAY0);
    tc_legal(&G, 1, l); check(l[A_TRUCO], "el que quiso puede retrucar");
    tc_apply(&G, 1, A_PLAY0); /* gana humano */
    tc_apply(&G, 0, A_PLAY1); tc_apply(&G, 1, A_PLAY1);
    check(G.hand_over && G.hand_winner == 0 && G.score[0] == 2, "truco querido vale 2");

    /* Mazo en primera sin envido: 2 puntos */
    setup_hand(C(1, 0), C(1, 1), C(7, 0), C(4, 1), C(4, 2), C(5, 3), 0);
    tc_apply(&G, 0, A_MAZO);
    check(G.score[1] == 2, "mazo en primera = 2");
}

/* ---- simulacion ---- */
static int rand_legal(const tc_game *g, int p)
{
    uint8_t l[A_COUNT]; int n = tc_legal(g, p, l);
    if (!n) return -1;
    /* el jugador al azar no se va al mazo tan seguido */
    int opts[A_COUNT], k = 0;
    for (int a = 0; a < A_COUNT; a++) if (l[a] && !(a == A_MAZO && tc_rand_pct() < 95)) opts[k++] = a;
    if (!k) return A_MAZO;
    return opts[tc_rand() % (uint32_t)k];
}

/* level < 0 = jugador al azar */
static int play_match(int lvl0, int lvl1, int target, long *actions)
{
    tc_game g; tc_new_match(&g, target);
    int hands = 0;
    while (!g.match_over) {
        int steps = 0;
        while (!g.hand_over) {
            int p = tc_awaiting(&g);
            if (p < 0) { check(0, "awaiting -1 con mano abierta"); return -1; }
            int lvl = p == 0 ? lvl0 : lvl1;
            int a = lvl < 0 ? rand_legal(&g, p) : tc_ai_decide(&g, p, lvl);
            if (!tc_apply(&g, p, a)) { check(0, "la IA eligio una accion ilegal"); return -1; }
            (*actions)++;
            if (++steps > 60) { check(0, "mano sin fin"); return -1; }
        }
        /* invariantes de la mano */
        int played = 0;
        for (int t = 0; t < 3; t++) for (int p = 0; p < 2; p++) played += g.table[t][p] != TC_NONE;
        check(played <= 6, "no mas de 6 cartas");
        check(g.score[0] <= g.target && g.score[1] <= g.target, "puntaje <= objetivo");
        if (!g.match_over) tc_next_hand(&g);
        if (++hands > 500) { check(0, "partido sin fin"); return -1; }
    }
    return g.match_winner;
}

static void run_series(const char *name, int a, int b, int n, int target)
{
    long actions = 0; int w0 = 0;
    for (int i = 0; i < n; i++) {
        /* alternar lados para no favorecer a nadie */
        if (i & 1) { if (play_match(b, a, target, &actions) == 1) w0++; }
        else       { if (play_match(a, b, target, &actions) == 0) w0++; }
    }
    printf("  %-26s %5.1f%% (%d partidos, %ld acciones)\n", name, 100.0 * w0 / n, n, actions);
}

int main(void)
{
    tc_seed(12345);
    test_power();
    test_envido();
    test_hand_winner();
    test_envido_chain();
    test_truco_chain();
    printf("Reglas: %s\n", g_fail ? "CON FALLAS" : "OK");

    printf("Simulacion (gana el primero):\n");
    run_series("azar vs azar", -1, -1, 4000, 30);
    run_series("facil vs azar", 0, -1, 1000, 30);
    run_series("normal vs azar", 1, -1, 1000, 30);
    run_series("dificil vs azar", 2, -1, 500, 30);
    run_series("normal vs facil", 1, 0, 1000, 30);
    run_series("dificil vs facil", 2, 0, 500, 30);
    run_series("dificil vs normal", 2, 1, 1000, 30);
    run_series("dificil vs normal (a 15)", 2, 1, 1000, 15);
    run_series("experto vs normal", 3, 1, 500, 30);
    run_series("experto vs dificil", 3, 2, 500, 30);

    printf("%s (%d fallas)\n", g_fail ? "FALLO" : "TODO OK", g_fail);
    return g_fail ? 1 : 0;
}
