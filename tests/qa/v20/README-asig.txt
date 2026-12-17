QA 2.0 "La pantalla principal muestra sonidos": asignación automática de sonidos a las pistas internas T1-T3
(host, sin hardware; nada aquí cambia el firmware). 17-dic-2026, base livenperf 108f41a.
Fuente: qa/v20/especificacion-regresion-2.0-es.txt punto 4 y 7; v20-sonidos/fase1-dependencias-T1T3-es.txt A1/A2;
v20-sonidos/modelo-datos-hechos-es.txt punto 7.

CÓMO CORRER
  QUICK=1 tests/qa/v20/run_asig.sh     CI (directed + self-test + fuzz 8 semillas x 600 por placa): ~1 min 40 s con 4
                                       núcleos (compila 10 binarios ASan en paralelo, JOBS=nproc)
  tests/qa/v20/run_asig.sh             largo: FUZZ_SEQ semillas desde FUZZ_FROM (40 desde 1000), FUZZ_ACT 1500: ~4 min
  ASIG_NEW=1 tests/qa/v20/run_asig.sh  las acciones nuevas también sin contrato (exploración, no línea base)
  Sale 0 si solo aparecen fallas conocidas (asig_known.txt; FUZZ-1..4 de fuzz_test.c contadas aparte).
  Necesita build/gen (python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()";
  el script lo genera si falta). Logs y binarios en /tmp/qa-asig/run (QA_ASIG_DIR).
  Una semilla que falla: $W/asig_fuzz_fm1 SEED NACT (la minimiza) y luego
  FUZZ_INLINE=1 FUZZ_TRACE=1 FUZZ_KEEP=i,j,.. $W/asig_fuzz_fm1 SEED NACT (traza).

ARCHIVOS
  asig_test.c    casos dirigidos (FM-1 y SMK-37, ASan+UBSan).
                 BASE B1-B8 (siempre; primitivas de hoy): tecla mantenida y cambio de pista/sonido (note-off en la
                 pista original), LATCH + cambio de canción, LATCH + SHOW entrar/salir, ARP+LATCH + STOP con canción en
                 cola, SHOW no escribe flash (elegir sonidos, LATCH, teclas, canciones, PLAY/STOP), batería nunca toma
                 un sonido de sinte, B8 = ASIG-1.
                 C1-C12 (solo con contrato): 1 sonido y teclas; 3 con LATCH en 3 pistas; el 4.º corta exactamente el
                 más antiguo (voces por pista de los otros 2 iguales); elegir uno que suena no duplica; las teclas tocan
                 el elegido; note-off en la pista original; pista libre primero y ARP/LATCH ocupan; batería nunca se
                 roba (ni al elegir el lugar 16); LINK ocupa 2 (PENDIENTE hasta que exista LINK por lugar: definir
                 ASIG_LINK(a,b)); 3 con LATCH + cambio de canción / SHOW / PLAY-STOP sin notas pegadas ni flash en SHOW.
  asig_fuzz.c    copia de tests/qa/fuzz_test.c + acciones 2.0 (PLACE elegir sonido n, SELECT, LATCH, SETSONG, SHOW
                 con HOME 3 s, SPAD pads del SMK) mezcladas con un flujo aleatorio propio: sin ellas (base) cada
                 semilla da exactamente la secuencia de fuzz_test.c. Arranca en MY ATUN + una 2.ª canción en el set.
                 Invariantes nuevas por cuadro: <=3 pistas de sinte con notas, la pista de batería sigue siendo batería
                 y nunca tiene el sonido de batería en T1-T3; con contrato: ningún sonido en 2 pistas sonando. Siguen las
                 de fuzz_test.c (ASan/UBSan, parámetros en rango, sin flash en SHOW, sin notas pegadas tras soltar todo).
  asig_mock.h    MODELO DE REFERENCIA del contrato sobre primitivas de hoy (no es el firmware). run_asig.sh lo usa
                 solo sin contrato para probar el arnés: el modelo correcto pasa C1-C12 y el fuzz; los bugs plantados
                 (1: el 4.º siempre a T1, 2: la carga corta todas las pistas, 3: duplica un sonido) se detectan.
  asig_known.txt fallas conocidas (patrón grep -E por línea). Hoy: ASIG-1.
  run_asig.sh    compila y corre todo; detecta el contrato con grep lnp_play_place en firmware/src.

CONTRATO SUPUESTO (ajustar las macros ASIG_* de asig_test.c / asig_fuzz.c, no los casos, si Core usa otros nombres)
  lnp_play_place(ASIG_PLACE_BASE + i): elegir el lugar i de la lista (0..14 sonidos, 15 batería); base 0 por defecto,
    -DASIG_PLACE_BASE=1 si Core numera 1..16.
  lnp_place_of(i): el sonido v4 (0..15) del lugar i. Un lugar suena en la pista t si lnp_tsnd[t] == lnp_place_of(i).
  ASIG_LATCHED(t) / ASIG_LATCH_ON() / ASIG_LATCH_OFF_ALL(): hoy LATCH es de una pista (lnp_latch); 2.0 "hasta 3"
    puede cambiar su representación: redefinir estas 3 macros.
  "Más antigua" = la elegida hace más tiempo; "libre" = sin notas, sin LATCH, sin ARP sonando.

FALLAS NUEVAS EN LA BASE
  ASIG-1 SHOW escribe flash: cambio de cabecera de SONG (BPM/NAME) pendiente al entrar a SHOW, luego cambio de
  canción en SHOW detenido -> lnp_load_now -> lnp_put_hdr (17 borrados+programas). B8; fuzz SMK 1015, 1032, FM-1 1031.
  Visto también (ya reportado, no nuevo): SMK-X1 eng_lofi.c:145 ARPS[-2] (SMK seed 1036); run_asig.sh reejecuta la
  semilla que cae y compara la línea del sanitizer con asig_known.txt.
