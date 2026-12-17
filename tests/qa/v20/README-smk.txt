QA LIVEnPERF 2.0 "La pantalla principal muestra sonidos": parte SMK-37 Pro / Elite (BOARD_SMK37=1)
Especificación: qa/v20/especificacion-regresion-2.0-es.txt; contrato de Core: v20-sonidos/fase1-dependencias-T1T3-es.txt
(A1-A2, sección B = SMK).

CÓMO CORRER
  tests/qa/v20/run_smk_v20.sh            corrida completa (cada pista, cada página, K5-K8 girados)
  QUICK=1 tests/qa/v20/run_smk_v20.sh    rápida (una pista de sinte y la batería; < 1 min)
  Salida 0 = solo fallas de smk_v20_known.txt. Log: /tmp/qa-smk20/cases.log; textos T1-T3: /tmp/qa-smk20/t123.txt
  (QA_SMK20_DIR cambia la carpeta). Requiere las cabeceras de build/gen (el script las genera si faltan).
  Como run_smk.sh: copia del árbol con dos sondas (gfx.c cv_text, editor_host.c fm1_wdt_feed) y, solo en la copia,
  el main de tests/qa/smk_test.c renombrado (el arnés SMK se reúsa tal cual). -DBOARD_SMK37=1 -DLNP_VIEW=1.
  Nada se escribe en hardware ni en firmware/src.

ARCHIVOS
  smk_v20_test.c              main; incluye ../smk_test.c (frame, press, knob, pad_tap, fader, key_on, go_show, capture)
  smk_v20_test_cases.h        los casos
  smk_v20_known.txt           fallas esperadas hoy: IDs y cada texto (T123|<ID>|<texto>)
  smk_v20_fake_contract.h     contrato de mentira SOLO para comprobar el detector (ver abajo)
  run_smk_v20.sh              construye, detecta el contrato, compara con known

QUÉ PRUEBA (IDs SMK20-<área>-<n>)
 1. HOY: textos con T1/T2/T3 (palabra suelta o "TRACK 1..3")                        corre siempre
    TX-1 tips y guía (LNP_TIPS, LNP_GD_*, con lnp_smk_words)    TX-2 ayuda GLO (lnp_glo_help, 6 estados de canales) y
    páginas GLO      TX-3 BUTTON MAP      TX-4 columnas K5-K8 (etiqueta + valor)      TX-5 STAGE / SHOW dibujados
    TX-6 páginas (pie, títulos)      TX-7 nombres de faders (LNP_FTN, LNP_FDN, GLO > FADERS)      TX-8 mensajes tras
    cada acción (pads, K1-K4)      TX-10 filas de listas (lnp_view.row)
    Recorrido: STAGE con cada pista y cada modo de pads (tocando cada pad), K1-K4, tocando, tips; cada página de cada
    familia (ARP, LFO, SEL, ENV, GLO, EDIT, FX, SAVE, SEQ) avanzando con K3; GLO > FADERS con cada pista; SHOW con
    cada modo de pads, K2-K4 y los pads inferiores.
 4. HOY: faders. FD-1: cada uno de los 8 de fábrica, su etiqueta leída de GLO > FADERS (DEST, TRACK) y barrido en
    STAGE: se mueve exactamente lo que dice la etiqueta y nada más (QF-01, códigos 2..6). FD-3: barridos en SHOW no
    quedan después ni dejan la canción "sin guardar" (QF-05). Con contrato además FD-2: un fader SEL/por sonido
    mueve la pista donde suena el sonido elegido.
 2. CONTRATO SN: pads SOUNDS = lista de la canción (SN-1 orden y sin batería; SN-2 pad sin sonido apagado; SN-3 con
    sonido encendido; SN-4 el elegido el más brillante; SN-5 tocar pad elige; SN-6 las teclas lo tocan; SN-7 pad
    vacío no cambia nada; SN-8 LATCH: el que sigue sonando se distingue de uno quieto; SN-9 en SHOW igual; SN-10
    SHOW no escribe flash).
 3. CONTRATO ST: pads de STAGE SOUND−, SOUND+ (ST-1, recorren igual que K4 en ambos sentidos), STOP ▶ (ST-3
    transporte), DRUMS (ST-4 mute/unmute, ST-5 "MUTED" en pantalla, ST-6 LED más tenue y de vuelta), ST-7 ningún
    otro efecto (elegido, transporte, mutes, LATCH, PUNCH, DROP, parte, canción), ST-8 todo en SHOW.
 5. CONTRATO SL: K4 recorre la lista (SL-1 ensayo, SL-3 SHOW), K3/SELECT igual (SL-2, SL-4); LA: LATCH y 4 sonidos
    con K4 + una tecla cada uno: LA-1 máximo 3 sonando, LA-2 cortado el más antiguo, LA-3 los otros 3 siguen,
    LA-4 sin notas pegadas al soltar LATCH.

CONTRATO (supuestos, todo en un lugar al inicio de smk_v20_test_cases.h; se cambian con QA_V20_DEFS="-D...")
  Detector: run_smk_v20.sh busca lnp_play_place Y lnp_place_of en firmware/src -> -DQA_V20_CONTRACT=1.
  Sin contrato: SN, ST, SL, LA, FD-2 imprimen "PENDIENTE CONTRATO: <prueba>" y no fallan.
  Con contrato y nombres distintos: no compila -> salida 2 con el aviso (no pasa en silencio).
  QA_V20_PLACE_SLOT(n)  lnp_place_of(n): lugar n (1..15, 16 batería) -> casilla v4 0..15 (>= LNP_SNDS: ninguno)
  QA_V20_PLAY_PLACE(n)  lnp_play_place(n): elegir el lugar n
  QA_V20_CHOSEN()       sonido elegido 1..15 (0 ninguno): campo "place" de lnp_vhead_t (lnp_view.h, lnp_view_head)
  QA_V20_SP_SNDM/SNDP/STOP/DRUMS  pads de STAGE (slots 8..11: donde hoy están T1 T2 T3 DR)
  QA_V20_SND_PAD(n)     pad SOUNDS del lugar n (slot n-1, como hoy)
  Pistas "sonando" = voces con gate (sounding) de la pista con lnp_tsnd == casilla del lugar.

COMPROBAR EL DETECTOR
  QA_V20_FAKE_CONTRACT=1 QUICK=1 tests/qa/v20/run_smk_v20.sh
  Agrega smk_v20_fake_contract.h al final de lnp_pads.c DE LA COPIA (no de firmware/src): el detector dice FOUND,
  los casos del contrato compilan y corren y fallan (el sustituto no implementa 2.0). Informativo, no es CI.

KNOWN Y CUANDO CORE ARREGLE
  Dos niveles: el ID (tipo de texto) y cada texto (T123|ID|texto). Un texto T1-T3 nuevo falla aunque su ID sea
  conocido. En la corrida completa el script avisa "no longer fails" / "gone": sacarlo de smk_v20_known.txt para
  que pase a ser obligatorio. Las fallas del contrato que aparezcan cuando Core lo entregue NO se agregan a known
  sin reportarlas primero.
