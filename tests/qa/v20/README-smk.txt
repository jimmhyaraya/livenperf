QA LIVEnPERF 2.0 "La pantalla principal muestra sonidos": parte SMK-37 Pro / Elite (BOARD_SMK37=1)
Contrato: v20-sonidos/contrato-2.0-sonidos.txt (v2, 17-dic-2026), secciones 0, 2, 3, 5. Rama base claude/v20-sounds.

CÓMO CORRER
  tests/qa/v20/run_smk_v20.sh            corrida completa (cada pista, cada página, K5-K8 girados)
  QUICK=1 tests/qa/v20/run_smk_v20.sh    rápida (una pista de sinte; < 1 min)
  Salida 0 = solo fallas de smk_v20_known.txt. Log: /tmp/qa-smk20/cases.log; textos T1-T3: /tmp/qa-smk20/t123.txt
  (QA_SMK20_DIR cambia la carpeta). Como run_smk.sh: copia del árbol con dos sondas (gfx.c cv_text, editor_host.c
  fm1_wdt_feed), el main de tests/qa/smk_test.c renombrado solo en la copia. -DBOARD_SMK37=1 -DLNP_VIEW=1.
  Nada se escribe en hardware ni en firmware/src.
  La regresión fija tests/qa/run_smk.sh detecta 2.0 (lnp_play_place) y pone -DQA_SMK_V20=1: sus casos de los pads
  T1 T2 T3 DR y SOUNDS-en-T1 imprimen "SUPERSEDED 2.0 ... -> SMK20-.." y no corren; la fila A de fábrica de los faders
  y K7 (SND / DR) se esperan como 2.0.

ARCHIVOS
  smk_v20_test.c        main; incluye ../smk_test.c (frame, press, knob, pad_tap, fader, key_on, go_show, capture)
  smk_v20_test_cases.h  el adaptador del contrato (al inicio, todos los nombres en un lugar) y los casos
  smk_v20_known.txt     fallas esperadas: IDs y cada texto (T123|<ID>|<texto>)
  run_smk_v20.sh        construye, detecta el contrato, compara con known

DETECTOR
  run_smk_v20.sh busca lnp_play_place Y lnp_place_of en firmware/src -> -DQA_V20_CONTRACT=1. Sin contrato: SN ST SL LA
  CT FD-2 imprimen "PENDIENTE CONTRATO" y no fallan. Con contrato y nombres distintos: no compila -> salida 2.

ADAPTADOR (contrato v2)
  elegido = lnp_place (0..15, LNP_NONE); lista = lnp_nsounds / lnp_place_of(i) -> lugar / lnp_list_pos(lugar);
  lnp_play_place(lugar); lnp_sound_step (se detiene en los extremos); lnp_place_ringing; lnp_place_layer; lnp_ring_stop;
  lnp_drums_muted / lnp_drums_mute; lnp_view_sounds. Pads: SOUNDS pad n = lugar n (slot de hardware n, fila de arriba
  lugares 1-8); STAGE y SONG+TRACKS slots 8..11 = SOUND-, SOUND+, STOP >, DRUMS. K3 = SELECT, K4 = ALGORITHM (tempo).
  Canciones de prueba: 0 y 1 con 15 sonidos (lugares 1-15); 2 con huecos (lugares 2, 5, 6, 16 vacíos: 12 sonidos) y un
  LAYER 7 + 8 (escrita con lnp_wget / lnp_wput en el flash de RAM del arnés).

QUÉ PRUEBA (IDs SMK20-<área>-<n>)
 TX  ningún texto con T1/T2/T3 (o TRACK 1..3): TX-1 tips y guía, TX-2 GLO (ayuda, páginas), TX-3 BUTTON MAP, TX-4
     columnas K5-K8, TX-5 STAGE / SHOW, TX-6 páginas (pie), TX-7 faders, TX-8 mensajes, TX-10 filas; TX-11 tips/guía
     dicen K3 = sonido, K4 = tempo. Recorrido: STAGE con cada modo de pads (cada pad tocado), K1-K4, tips; cada página
     de cada familia con K3 y K5-K8; las 4 páginas de batería (lnp_drums_open) y ARP desde ellas; GLO > FADERS; SHOW.
 FD  FD-1 cada fader de fábrica mueve exactamente lo que dice su etiqueta en GLO > FADERS (QF-01); FD-2 "SND" mueve el
     reproductor del sonido elegido (puesto en un reproductor distinto del primero); FD-3 SHOW no deja nada (QF-05).
 SN  pads SOUNDS: SN-1 lista = lugares con sonido en orden (place_of / list_pos / lnp_view_sounds); SN-2 lugar vacío
     apagado; SN-3 con sonido encendido; SN-4 el elegido el más brillante; SN-5 el pad elige; SN-6 las teclas lo tocan;
     SN-7 lugar vacío no cambia nada y lo dice; SN-8 LATCH: el que sigue sonando parpadea; SN-9 SHOW igual; SN-10 SHOW
     no escribe flash; SN-11 pareja LAYER a media luz; SN-12 el LAYER suena con él; SN-13 la pareja no se marca ">".
 ST  pads STAGE y SONG+TRACKS (REH y SHOW): ST-1 SOUND-/SOUND+ = K3 en ambos sentidos; ST-2 se detienen en los extremos
     y el pad del extremo se apaga; ST-3 STOP > suelta el sonido que sigue sonando (LATCH), no el elegido ni el
     transporte; su pad encendido solo si algo suena solo; ST-4 DRUMS mute/unmute; ST-5 "MUTED" en pantalla; ST-6 LED
     más tenue y de vuelta; ST-7 nada más cambia; ST-8 SHOW; ST-9 SHOW: mute momentáneo (la canción siguiente trae el
     suyo, nada escrito, al salir de SHOW nada queda); ST-10 REH: el mute es de la canción (sin guardar); ST-11
     SONG+TRACKS: pad 13 LATCH, 14 apagado; ST-12 una nota soltada (solo su release) no cuenta como ">".
 TAP (2.1, Jim 2026-12-18) en STAGE el slot 10 (pad 11) es TAP, donde estaba STOP > (ST-3 y ST-12 quedan en
     SONG+TRACKS): SMK21-TAP-1 cinco toques a 480 ms = 125 BPM, nada más cambia, no queda "sin guardar" (REH y SHOW;
     SHOW sin flash: ST-9); TAP-2 el toque cuenta en el ms del golpe (HAL smk_pick_ms), no en el del cuadro; TAP-3
     mantenido: blanco; TAP-4 su luz es la de PLAY (lnp_pled): encendido en los tiempos, apagado entre ellos.
 SL  SL-1 K3 recorre la lista (con huecos) y se detiene en los extremos ("LAST SOUND"), las teclas tocan el elegido;
     SL-2 K4 = tempo +-1, nada más cambia; SL-3 / SL-4 lo mismo en SHOW.
 LA  LA-1..3 4 sonidos (el 1º con LATCH, 2º y 3º con tecla sostenida): máximo 3 sonando, el elegido hace más tiempo
     cortado, los otros siguen; LA-4 sin notas pegadas; LA-5 cambios rápidos con notas cortas no cortan el sonido con
     LATCH; LA-6 (QF-43 decidido: LATCH queda en el jugador donde se encendió) LATCH encendido y otro sonido elegido: su nota se corta al soltar y LATCH sigue encendido; de vuelta al primero, engancha.
 BPM SMK20-BPM-1 (QF-54) el tempo a la vista en STAGE, ensayo y SHOW, a 92, 106 y 140 BPM (K4 de a un paso): un
     texto dibujado con el BPM como palabra (el SMK no tiene lugar en el encabezado: va en la línea del tono).
 CT  CT-1 controlador (lnp_ctlh) TEXT 4 = "posición/total"; CT-2 su STATE byte 3 = lugar elegido (127 ninguno);
     CT-3 STATE de la app: 28 bytes, byte 0 = 1, 13 = song.sel, 21 elegido, 22 sonidos, 23 batería muda, 24-26 lugares
     sonando, 27 pareja LAYER + 1, todos de 7 bits.

KNOWN
  Dos niveles: el ID y cada texto. En la corrida completa el script avisa "no longer fails" / "gone": sacarlo de
  smk_v20_known.txt para que pase a ser obligatorio. Fallas nuevas del contrato no se agregan sin reportarlas.
