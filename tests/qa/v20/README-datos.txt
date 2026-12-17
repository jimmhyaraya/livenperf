QA 2.0 DATOS: "cada canción tiene que poder tener su batería", lo que la canción guarda de sus 16 lugares y el registro
v5 del contrato 2.0 (contrato-2.0-sonidos.txt v2, secciones 6 y 6b). Base: claude/v20-sounds 44b6ac3, 17-dic-2026.
Solo pruebas: firmware/src no se toca, la flash es un arreglo en RAM.

CÓMO CORRER
  tests/qa/v20/run_datos.sh            todo, con ASan + UBSan (~80 s)
  QUICK=1 tests/qa/v20/run_datos.sh    sin sanitizers (~45 s)
  NO144=1 ...                          sin la base 1.4.4 (la parte 2 no se mide)
  Registro: /tmp/qa-datos/datos.log; salidas en /tmp/qa-datos/run/. Sale 0 si toda FALLA está en datos_known.txt.
  La base 1.4.4 se arma con git archive v1.4.4 (+ assets) en /tmp/qa-datos/v144 y compila este mismo datos_test.c
  (solo FM-1: el SMK no tiene build de host en 1.4.4). Si firmware/src no tiene LNP_VER5: PENDIENTE CONTRATO.

datos_test.c (tests/editor_host.c: firmware completo, FM-1 o SMK con -DBOARD_SMK37=1; compila en 1.4.4 y en 2.0)
  today DIR    1.4.4: 6 canciones v4 (batería en el lugar 4, 7, 2, 5 o ninguna; PAT arp en 2 y 5; patrón de banco
               en 1, 3, 6; PARTE 1 con T1+T2 enlazados, T1..T3 enlazados, T1 en el lugar de batería).
               2.0: las mismas 6 hechas como v5 (16 lugares, huecos donde estaba la batería, nivel/pan/mute/patrón en
               los 16, LAYER 1<->10 y 3<->13, PAT arp en 2 y 11, "SIN BATERIA" = batería por defecto del registro) y
               guardadas con SAVE en la unidad. Ambos: cada par i -> j en STAGE parado, STAGE tocando (CUE), SHOW y SHOW
               por PC da la batería exacta de j sea cual sea i; SHOW no escribe; SAVE de mute / kit / pasos; nivel y
               pan de los lugares 4 y 9 cambiados en la pista + SAVE. 2.0: lista sin huecos, PARTE 1 en lugar vacío ->
               primer sonido, LAYER suena en 2 jugadores, mute de batería = dp[P_MUTE] (ensayo: se guarda; SHOW:
               momentáneo, vuelve al cambiar de canción, sin escribir).
  boot / take / retake   encender con esa flash / unidad nueva + respaldo (BK_PUT) / y su propio respaldo
  v4boot IMG4 DIR (2.0)  la flash de 1.4.4: arrancar NO escribe; cargar canciones no escribe; cada canción v4 suena
               como en 1.4.4 (lugares, nivel/pan/mute, patrón, PAT arp, batería desde su plc, enlaces -> LAYER mutuo,
               2 como máximo; lugar de batería vacío). Guardar: el registro v5 esperado se calcula aquí desde el texto
               del contrato (exp_v5) y se compara byte a byte (SONG/NAME = lnp_put_hdr, sin captura) o campo a campo
               (SAVE con captura); banco mixto v4/v5 (los v4 del banco intactos); PARTE 2..8 intactas, PARTE 1 solo
               .snd[0]. Escribe DIR/fm1_v5mix.img/.bk (canciones 3 y 16 en v5, el resto v4) para 1.4.4.
  v4take BK4 DIR (2.0)   lo mismo desde el respaldo de 1.4.4; BK_PUT de un banco v4 lo guarda v4 byte a byte.
  checks (2.0)           lnp_bk_bank_ok v5 por BK_PUT con registros malformados (f bits, kind 2/3, USER 0 y >
               UP_SLOTS_ANY, level 128/254, pan -65/64, patrón 25, layer a sí mismo / no mutuo / a vacío / 17 /
               cadena / en lugar vacío, arp repetido / en lugar vacío / 17) y los casos aceptados (USER = ANY, 127,
               0xFF, -128, -64/63, 24, layer mutuo, arp nuevo; motor >= NENGINES: se acepta y suena INIT de PHYS).
               Registro malformado escrito en la flash: se toca "hasta donde es sano"; luego SAVE y respaldo.
  down IMG DIR (1.4.4)   la flash de 2.0 (v4 + v5): las v5 se ven vacías, sus bytes intactos aun si 1.4.4 guarda
               otra canción del mismo banco.
  .fp = el registro campo a campo (v4 o v5 según su ver) + la batería sonando; .fp.raw = los 274 B de cada lugar;
  .nfp = cómo suena, igual en 1.4.4 y 2.0 (lugares, patrón, arp, layer, batería).

RESULTADO (44b6ac3; FM-1 y SMK)
  Cumple: canciones v5: batería exacta de cada canción en todos los cambios (DR_HISTORY y DR_MUTE_SAVED de 1.4.x ya
  no ocurren), los 16 lugares guardan nivel/pan/mute/patrón/layer (lugar 9 incluido), FM-1 == SMK, apagar/encender,
  respaldos FM-1 <-> SMK. v4 en 2.0: arranque sin escrituras, suena igual que 1.4.4, guardado v5 exacto según el
  contrato, banco mixto, BK_PUT v4 se queda v4, 1.4.4 ve vacías las v5 sin tocar sus bytes. Todas las reglas de
  lnp_bk_bank_ok v5.
  Fallas: ver datos_known.txt (V5_SAVE_NODRUMS_DEFAULT, V5_DR_NONE_LEFTOVER, CK_FLASH_ENGINE_GONE_PLAYS,
  CK_FLASH_BAD_SAVED_RESTORES; y las de la base 1.4.4).
  INFO (no falla de 2.0): DR_STEPS_SAVED (pasos dibujados no se guardan: diseño del contrato, el groove va en la
  PARTE 1); V4_DR_HISTORY (canción v4 sin batería no guardada en 2.0 suena con la batería anterior, como 1.4.x, I1);
  un respaldo de 2.0 con registros v5 restaurado en 1.4.4: 1.4.4 rechaza el banco entero (sus canciones v4 también);
  no hay control en la unidad para el mute de un lugar (solo el editor); arp[] con modo != PAT se rechaza (regla no
  listada en el contrato).
