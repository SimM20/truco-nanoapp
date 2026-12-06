<div align="center">

# 🃏 Truco para iPod nano

**Truco argentino 1 vs 1 contra la CPU, en la palma de la mano.**

Una [NanoApp](https://github.com/nfzerox/NanoApps) para el iPod nano de 7.ª generación.

![Menú, tu turno y la CPU cantando truco](docs/banner.png)

</div>

---

## ¿Qué es?

Un truco "arcade" pensado para la pantallita del nano: tenés tus 3 cartas abajo,
tocás la que querés tirar y listo. Los botones de abajo cambian según el momento
de la mano, así que siempre ves solo lo que podés cantar o responder.

La CPU no juega al azar: imagina qué cartas podés tener, simula cómo terminaría
la mano y en base a eso decide si tirar, cantar, querer o mentir.

## Cómo se juega

| Querés… | Hacés… |
|---|---|
| Tirar una carta | Tocás la carta |
| Cantar | **ENVIDO**, **REAL ENVIDO**, **FALTA ENVIDO** o **TRUCO** |
| Subir la apuesta | Cuando te cantan aparecen **QUIERO / NO QUIERO** y el botón para subir (envido-envido, retruco, vale cuatro…) |
| Rendirte en la mano | **MAZO** |

Al terminar cada mano aparece un resumen con lo que se ganó por envido y por truco.
Las cartas de la CPU **solo se ven si las jugó, o sus tantos si ganó el envido**:
si no las mostró, te quedás con la duda, como en la vida real.

<p align="center">
  <img src="docs/cpu_canta_envido.png" width="200" alt="La CPU canta envido">
  &nbsp;&nbsp;
  <img src="docs/fin_de_mano.png" width="200" alt="Resumen de fin de mano">
</p>

## Reglas incluidas

- Mazo español de 40 cartas con la jerarquía del truco: ancho de espada, ancho de
  basto, 7 de espada, 7 de oro, treses, doses, anchos falsos, etc.
- **Envido**, envido-envido, **real envido** y **falta envido**, combinables como
  en el juego real (E, E-E, E-R, E-E-R, R, …-F).
- **Truco → retruco → vale cuatro.** Solo sube quien tiene el quiero.
- **"El envido está primero":** si te cantan truco en la primera baza, podés
  cantar envido antes de responder.
- **Irse al mazo** (en primera, sin envido jugado, son 2 puntos para el otro).
- Pardas, mano que alterna en cada ronda, partidos a **15** o a **30**.
- Sin flor, para mantenerlo simple.

## Dificultades

| Nivel | Cómo juega |
|---|---|
| 🟢 **Fácil** | Simula poco, se equivoca seguido al tirar cartas y casi no canta. |
| 🟡 **Normal** | Juega bien sus cartas, canta cuando tiene y miente de vez en cuando. |
| 🟠 **Difícil** | Además **lee tus cantos**: si cantaste truco supone que tenés cartas altas, si no quisiste el envido supone que tenés pocos puntos, y usa los tantos que mostraste para deducir qué te queda. Durante el partido aprende cuánto cantás: si mentís mucho, te cree menos. |
| 🔴 **Experto** | Todo lo de Difícil más **intuición**: en 1 de cada 5 simulaciones usa tus cartas reales. No te ve la mano, pero la "huele" bastante bien. |

Fácil, Normal y Difícil juegan limpio: solo usan lo que vería un jugador de carne y hueso.
Experto hace un poquito de trampa, a propósito.

**Resultados en partidos simulados a 30 puntos:**

| Partido | Gana el primero |
|---|---|
| Normal vs Fácil | 66 % |
| Difícil vs Normal | 70 % |
| Difícil vs Fácil | 87 % |
| Experto vs Normal | 89 % |
| Experto vs Difícil | 70 % |

### ¿Cómo piensa la CPU?

1. **Imagina tus cartas.** Reparte muchas manos posibles con las cartas que no
   vio (12 en Fácil, hasta 120 en Difícil y Experto). En Difícil, cada mano
   imaginada pesa más o menos según si encaja con lo que cantaste.
2. **Resuelve la mano.** Para cada una de esas manos calcula con minimax quién
   gana las bazas que quedan.
3. **Decide.** Con el porcentaje de manos que gana elige qué carta tirar y si le
   conviene cantar, querer, subir o irse al mazo. Si tiene poco, a veces miente.

Todo usa aritmética entera, sin coma flotante, para que corra liviano en el nano.

## Instalar en el iPod

Necesitás un iPod nano 7G que ya tenga [NanoApps](https://github.com/nfzerox/NanoApps) instalado.

1. Bajá `truco.zip` desde **[Releases](../../releases/latest)**.
2. Descomprimilo: adentro está la carpeta `Truco.nanoapp`.
3. Conectá el iPod y copiá `Truco.nanoapp` dentro de la carpeta `Apps` del iPod.
4. Expulsá el iPod y tocá el ícono **Truco**.

> El paquete está armado para la versión de NanoApps del iPod donde se probó. Si
> el tuyo tiene otra versión y no abre, compilalo desde el código (abajo).

## Compilar desde el código

El build usa el SDK del repo NanoApps (ARM GCC + LVGL), que corre en **Mac o Linux**
(en Windows, con WSL).

```sh
git clone https://github.com/nfzerox/NanoApps
cd NanoApps
git clone https://github.com/SimM20/truco-nanoapp apps/truco

./start build truco      # solo compilar
./start install truco    # compilar, empaquetar e instalar en el iPod conectado
```

### Pruebas en la PC

La lógica del juego no depende del iPod, así que se prueba con cualquier compilador de C:

```sh
cc -std=c11 -Wall -Wextra -O2 -o test_truco test_truco.c && ./test_truco
```

Verifican la jerarquía de cartas, el cálculo del envido, quién gana con pardas, las
cadenas de envido y truco, y juegan miles de partidos (IA contra IA y contra un
jugador al azar) controlando que nunca haya una jugada ilegal ni una mano trabada.

## Estructura

| Archivo | Qué es |
|---|---|
| [`truco.c`](truco.c) | La app: interfaz LVGL (menú, mesa, botones, resumen). |
| [`truco_core.h`](truco_core.h) | Reglas + IA, en C puro, sin libc y sin LVGL. |
| [`test_truco.c`](test_truco.c) | Pruebas y simulaciones para la PC (no entra en la app). |
| [`Info.plist`](Info.plist) | Nombre, ícono y color de la app. |
| [`Makefile`](Makefile) | Build, igual que las demás apps de NanoApps. |
| [`docs/`](docs) | Capturas para este README. |

### Para tocar algo

- **Hacer más fácil o más difícil un nivel:** la tabla `tc_ai_levels` en
  `truco_core.h` (simulaciones, cuándo canta, cuánto miente, intuición de Experto).
- **Cambiar colores o posiciones:** `truco.c`. La pantalla es de 240 × 432 y las
  fuentes son Montserrat 14–48, solo con caracteres ASCII (por eso "Facil" sin tilde).
- Después de cambiar la IA, corré `test_truco` para ver los nuevos porcentajes.

## Créditos

- Hecho sobre [NanoApps](https://github.com/nfzerox/NanoApps) y [LVGL](https://lvgl.io).
- Ícono: *hand-fist* de [Font Awesome](https://fontawesome.com) (Free).
