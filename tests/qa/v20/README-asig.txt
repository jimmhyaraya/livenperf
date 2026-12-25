QA 2.0 "La pantalla principal muestra sonidos": asignación automática de los sonidos de la canción a los 3 jugadores
ocultos, sobre el FIRMWARE REAL (host, sin hardware; nada aquí cambia el firmware). 17-dic-2026, base
claude/v20-sounds 44b6ac3. Fuente: v20-sonidos/contrato-2.0-sonidos.txt (v2) punto 2; qa/v20 especificación punto 4 y 7.
El modelo de referencia asig_mock.h se retiró: la fuente de verdad es firmware/src/lnp_play.c y compañía.

CÓMO CORRER
  QUICK=1 tests/qa/v20/run_asig.sh     CI (dirigidos + fuzz 8 semillas x 600 por placa): ~1 min 20 s con 4 núcleos
  tests/qa/v20/run_asig.sh             largo: FUZZ_SEQ semillas desde FUZZ_FROM (60 desde 1000), FUZZ_ACT 1500: ~5 min
  Sale 0 si solo aparecen fallas conocidas (asig_known.txt; FUZZ-1..4 de fuzz_test.c contadas aparte).
  Detecta el contrato con grep lnp_play_place en firmware/src (-DQA_V20_CONTRACT=1); sin él, C0-C18 "PENDIENTE".
  Necesita build/gen (el script lo genera si falta). Logs y binarios en /tmp/qa-asig/run (QA_ASIG_DIR).
  Una semilla que falla: $W/asig_fuzz_fm1 SEED NACT (la minimiza) y luego
  FUZZ_INLINE=1 FUZZ_TRACE=1 FUZZ_KEEP=i,j,.. $W/asig_fuzz_fm1 SEED NACT (traza; con el contrato imprime después de
  cada acción qué lugar tiene cada jugador, mute, notas, sel, lnp_place, LATCH, link).

ARCHIVOS
  asig_test.c    dirigidos, FM-1 y SMK-37, ASan+UBSan.
                 BASE B1-B8 (primitivas 1.4): tecla mantenida y cambio de pista/sonido, LATCH + canción, LATCH + SHOW,
                 ARP+LATCH + STOP con canción en cola, SHOW no escribe flash, batería, B8 = ASIG-1.
                 Contrato (lugares 0..15, lnp_place, lnp_nsounds/lnp_place_of/lnp_list_pos):
                 C0 la lista; C1 un sonido, las teclas lo tocan; C2 tres sonando (LATCH, tecla mantenida, el elegido)
                 en 3 jugadores + marcas ▶; C3 el 4.º corta solo al elegido hace más tiempo (y su LATCH); C4 elegir
                 uno que ya está no duplica; C5 note-off en el jugador original; C6 "más antiguo" = elegido hace más
                 tiempo, no el que sonó primero; C7 tecla mantenida cuyo jugador fue tomado: nada colgado; C8 libre
                 primero, LATCH / notas / arp ocupan; C9 batería nunca tomada (lugar 16 = ranura de batería, vacío,
                 fuera de rango: no-op); C10 lnp_ring_stop; C11 lnp_sound_step se detiene en los extremos; C12 LAYER
                 (2 jugadores, mutuo, LATCH, ▶, STOP ▶; NOTA si el más antiguo es un LAYER y se corta solo una mitad:
                 el contrato no lo define); C13 canción (detenido), C14 PLAY + canción en cola + STOP, C15 STOP,
                 C16 SHOW sin flash ni notas pegadas; C17 SOUNDS: sonido escuchado con KNOB 1 y conservado al salir;
                 C18 SEQ mantenido + tecla (capa STAGE, 1..16 = sonidos) con las mismas reglas.
  asig_fuzz.c    copia de tests/qa/fuzz_test.c + acciones 2.0 (PLACE: 5 de 6 un lugar de la lista, si no 0..17;
                 SND-/+, STOP ▶, DRUMS mute, LATCH, SELECT, canciones del set, SHOW con HOME 3 s, pads del SMK).
                 Invariantes 2.0 por cuadro: <=3 jugadores con notas; la pista de batería sigue siendo batería; ningún
                 jugador con la ranura de batería; un lugar no suena en 2 jugadores; lnp_place es de la lista; LAYER
                 mutuo; un lugar en 2 jugadores sin mute con notas (ASIG-4/5
                 contadas aparte por su causa); 1 s seguido con el jugador de las teclas sin lnp_place = FAIL (1-2 cuadros de paso se cuentan).
                 Siguen las de fuzz_test.c (sanitizers, rangos, SHOW sin flash, sin notas tras soltar todo, pantalla).
  asig_known.txt fallas conocidas: ASIG-1 (SHOW escribe flash), ASIG-2 (LAYER + LATCH: una mitad), ASIG-3 (▶ en la
                 pareja LAYER del elegido), ASIG-4 (SOUNDS duplica un sonido), ASIG-5 (SEQ+tecla salta las
                 reglas de jugador); SMK-X1 (de otra área).
  run_asig.sh    compila y corre todo.

phys_qf59_test.c (17-dic-2026, QA QF-59; run_asig.sh lo construye con ASan + UBSan y lo corre como paso "phys_qf59"):
  PHYS STRING con 3 notas sostenidas en el último jugador (trk[2], el final del arreglo eng_arena) -> MODEL a SYMP ->
  otro sonido cargado mientras suenan (otro PHYS STRING, PHYS MODAL, TINE) o MODEL de vuelta a STRING. Antes de e6db836
  (ce4a24c) engines.c:107 phys_render_draws (desde fx.c:990 units_split) leía la ranura 3 de 2 grandes: ASan
  global-buffer-overflow "0 bytes after eng_arena" (UBSan: "insufficient space"); en los jugadores 0 y 1 leía en
  silencio la arena del siguiente. En 6bcb7b6: 4 de 4 limpias.
