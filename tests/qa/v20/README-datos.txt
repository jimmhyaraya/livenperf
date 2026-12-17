QA 2.0 DATOS: "cada canción tiene que poder tener su batería" y qué guarda la canción de sus 16 lugares
(17-dic-2026, base origin/livenperf 108f41a). Solo pruebas: firmware/src no se toca, la flash es un arreglo en RAM.

CÓMO CORRER
  tests/qa/v20/run_datos.sh            todo, con ASan + UBSan (~75 s)
  QUICK=1 tests/qa/v20/run_datos.sh    rápido (~30 s; sin sanitizers, STAGE con PLAY solo i -> i+1)
  NO144=1 ...                          sin la base 1.4.4
  FORCE_V5_DRYRUN=1 ...                autocontrol: corre la parte 2 sobre v4 (debe dar V5_DRUM_OUT como NUEVA)
  Necesita build/gen (el script lo genera si falta). Registro: /tmp/qa-datos/datos.log; salidas en /tmp/qa-datos/run/.
  Sale 0 si toda FALLA está en datos_known.txt. La base 1.4.4 se arma con git archive v1.4.4 (+ assets) en
  /tmp/qa-datos/v144 y compila este mismo datos_test.c (solo FM-1: el SMK no tiene build de host en 1.4.4).

QUÉ HACE datos_test.c (tests/editor_host.c: firmware completo, FM-1 o SMK con -DBOARD_SMK37=1)
  today DIR   6 canciones en los 2 bancos (lugares 3, 10, 16, 21, 27, 13), cada una con su batería distinta:
              DR KIT A P4  kit 3,  ROCK,  nivel 90,  pan -20, REV 30, DLY 10, batería en el lugar 4
              DR KIT B P7  kit 5,  BALAD, nivel 60,  pan 30,  REV 5,  DLY 40, en el lugar 7 (convención MY ATUN)
              DR OFF P4    kit 9,  batería apagada en la PARTE 1 (silenciada), nivel 110
              SIN BATERIA  ningún lugar de batería (campo drum = 0xFF)
              DR KIT C P2  kit 12, HIPHOP, nivel 127, pan -64, en el lugar 2
              DR NO GROOVE kit 20, batería encendida sin groove, en el lugar 5
              y en los lugares 1-7 niveles / pan / mute distintos, 0-9 referencias en 8-16.
              Verifica: el campo drum; cada canción cargada da su batería exacta (kit, nivel, pan, REV, DLY, mute,
              groove y los pasos que escribe, lugar); todo par i -> j en STAGE parado, STAGE tocando (CUE, carga al
              STOP), SHOW (lnp_go) y SHOW por Program Change da la batería de j, igual sea cual sea i; SHOW no escribe
              la flash al cambiar de canción; SAVE de kit / mute / pasos; nivel/pan/mute de 1-7 en el registro;
              lugar 4 vs lugar 9: nivel 33 y pan -17 en la pista, SAVE, volver (lo que se pierde en 8-16).
              Escribe <placa>.img (la flash), .bk (respaldo del editor: BK_LIST/GET), .fp, .nfp.
  boot IMG FP NFP          encender con esa flash      take BK FP NFP     unidad nueva + respaldo (BK_PUT)
  retake BK BK_OUT FP NFP  take y luego su propio respaldo                 cap  tabla de capacidad
  v5 IMG_V4 NFP            (solo con -DQA_V20_CONTRACT_V5=1) conversión v4 -> v5 en el arranque
  .fp = el registro guardado campo por campo (lnp_csong_t: plc, arp, pref, drum, dkit, dp[64]) + la batería sonando;
  .nfp = normalizado v4/v5: la lista de sonidos en orden sin el lugar de batería, pat=, y la batería.
  run_datos.sh compara: FM-1 == SMK; guardar + encender; respaldo FM-1 -> FM-1/SMK y SMK -> FM-1/SMK;
  1.4.4 hace lo mismo; respaldo 1.4.4 -> 2.0 (FM-1 y SMK); flash de 1.4.4 encendida con 2.0; respaldo 2.0 -> 1.4.4.

RESULTADO HOY (formato v4; FM-1 y SMK; también idéntico en v1.4.4)
  Cumple: cada canción con batería trae SU kit, groove, nivel, pan, REV, DLY y lugar (4, 7, 2 o 5) al cambiar en
  STAGE, STAGE tocando, SHOW y SHOW por PC, y volver la restaura; guardar/encender, respaldo FM-1 <-> SMK y
  1.4.4 <-> 2.0 dan el mismo registro byte a byte. Nivel/pan/mute de 1-7 se conservan.
  Fallas (datos_known.txt; vienen de 1.4.x):
   DR_HISTORY_*      canción SIN batería: el carril DR queda con kit/nivel/pan/REV/DLY de la canción anterior (sin
                     pasos, no suena solo, pero pads / teclas en DR / MIDI de batería tocan el kit anterior, y la
                     franja de batería de 2.0 lo mostraría). lnp_parts.c lnp_load_now: lnp_drum_snd = 3 por omisión
                     y lnp_sound_put no hace nada si el lugar no es batería.
   DR_NONE_LEFTOVER  DR NO GROOVE, pasos dibujados en el GRID, ir a SIN BATERIA: siguen sonando esos pasos con el
                     kit anterior (lnp_scene_apply: sin groove pedido y ninguno escrito, "los pasos quedan").
   DR_MUTE_SAVED     batería silenciada (P_MUTE de DR) + SAVE: vuelve sonando. El "mute" de la batería por canción
                     es "drums on" de la PARTE 1 (lnp_scn.drum bit 0); lnp_snd_from no captura P_MUTE.
   DR_STEPS_SAVED    pasos dibujados + SAVE: se pierden; la canción guarda el número de groove (en la parte), no
                     los pasos (solo GROOVES > SAVE como USER los guarda). Es diseño, pero contradice "su patrón".
  Lugares 8-16 (INFO): nivel 33 / pan -17 en la pista + SAVE -> vuelve 50 / 10 (los del sonido). Lugar 4: 33 / -17.
   lnp_capture guarda solo lnp_tsnd < 7; lnp_ref_t (registro de trabajo) no tiene nivel/pan. El P_MUTE de pista no
   se guarda en ningún lugar (1-16).

CAPACIDAD (desde lnp_song4.h y ST_PAYLOAD_MAX = 3.840 B por banco; LNP_SONGS = 27, 2 bancos x 14 = 28)
  v4 = 274 B: cabecera 24 + pref 7 + drum 1 + plc 16 x 7 + arp 7 x 8 + batería 66 (kit, athi, 64) + libre 8.
  OJO: lnp_plc_t (7 B) YA tiene nivel, pan y mute (bit 7 de kind) para los 16 lugares; en 8-16 se escribe 0xFF / -128
  ("el del sonido"). Guardar la mezcla de 8-16 no cuesta bytes en v4: falta el registro de trabajo y la captura.
                                              16 lugares   15          14
  A nivel/pan/mute de N (como v4)              274 B / 14   267 B / 14  260 B / 14   -> 27 canciones en 2 bancos
  B A + ARP PAT (8) + patrón (1) para N        355 B / 10   339 B / 11  323 B / 11   -> 3 bancos (hoy 2)
  C todo de cada sonido (copia USER 90 B)     1555 B / 2  1464 B / 2  1373 B / 2   -> 14 bancos
  (cálculo: A = 24+7+1+7N+56+66+8; B = 24+N+1+7N+8N+66+8; C = 24+N+1+90N+66+8; canciones/banco = 3840 div tamaño)

PARTE 2: CONTRATO v5 (PENDIENTE CONTRATO hasta que firmware/src tenga LNP_SONG_V5, LNP_VER5 o "#define LNP_VER 5")
  Con v5 el script compila con -DQA_V20_CONTRACT_V5=1 y, partiendo de la flash y el respaldo de 1.4.4 (v4):
   V5_CONV_*            arranque: todas las canciones en v5; 2.º arranque sin escrituras y la flash igual
   V5_DRUM_OUT / V5_NO_HOLES  ningún lugar 1-16 de tipo batería; sin lugar vacío antes de uno usado
   V5_NOTHING_LOST      (FM-1; el SMK por respaldo) .nfp de 1.4.4 == .nfp tras convertir (sonidos en orden, niveles, pan, mute, pat=, batería)
   V5_POWER_CUT         corte en la escritura n (fl_fail_at = n: esa y la conversión se cortan; n = 1..todas,
                        en QUICK ~12) + arranque normal: canciones bien y batería exacta
   V5_BACKUP_144->20    respaldo 1.4.4 importado en 2.0 == .nfp v4
   V5_BACKUP_20->144    respaldo 2.0 importado en 1.4.4 == .nfp v4 salvo pat= (lo único que se documenta perder)
   V5_EXTRAS            patrón por USER: sin nombre en el contrato aún; definir QA_SX_GET(u) / QA_SX_SET(u, p)
  Supone que lnp_song_t sigue con snd[] / ref[] / pref[]; si el contrato lo cambia, la parte 2 no compila y hay que
  adaptar fp_write / v5_places. Sin v5 el script solo verifica que esa parte compile (-DQA_V5_DRYRUN).
