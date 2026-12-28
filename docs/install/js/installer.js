// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF's web installer (DevOps, Jim 2026-12-08): the FM-1, the SMK-37 Pro and the SMK-37 Elite over Web MIDI.
// Only the packages pinned in packages.json (size, SHA-256, identity, board) are ever written. The model is taken
// from what the unit reports when it already runs LIVEnPERF (or is in our update loader), and asked otherwise (a
// factory unit: an SMK-37 Elite with an older firmware reports itself as a Pro). A model whose package is not
// enabled in the manifest is never installed here ("with assistance only").

import { Updater, OUR_LOADER, FM1_PORT } from "./fm1ota.js?v=991b2ff1";
import { checkPackage, modelOf } from "./pkg.js?v=991b2ff1";
import * as EX from "./examples.js?v=991b2ff1";
import { Link, CMD, req, parse, bkList, bkRead, bkWrite } from "./proto.js?v=991b2ff1";
import { FM6 } from "./fm6.js?v=991b2ff1";

const $ = (id) => document.getElementById(id);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const IS_OTA = (id) => /^ota-/i.test(id.model);
const KEY = { "fm-1": "fm1", "smk-37 pro": "pro", "smk-37 elite": "elite" };
const keyOf = (model) => KEY[(model || "").toLowerCase()] || null;
const SMK_FAMILY = /^(SMK-37[ +].*|MKE-P37|STARRYKEY-37.*)$/i;
const EX_BASE = new URL("../samples/examples/", location.href).href;
// (Core 7a6c4b8, Jim 2026-12-12) LIVEnPERF's own FM6 voices: into the EMPTY B slots of the FM6 bank (backup object 8), never over one
const FM6_EX = new URL("../fm6/examples/livenperf-fm6.syx", location.href).href, FM6_ID = "fm6";   // (Core's build: index.json + one slot image per set)
const OURS = /^(FM-1|SMK-37 Pro|SMK-37 Elite)_(9\d\d|567\d{3}|568\d{3})$/i;   // LIVEnPERF (or SLOOP on the FM-1) running (1.1: _567XYZ; the Yei Edition: _568XYZ)

const T = {
  en: {
    other: "Español", title: "Install LIVEnPERF", rename26: "Version 2.6.1 fixes a fault of 2.6: changing the name or the TYPE of a USER sound made with a J engine changed the sound permanently. A sound already renamed is not repaired; it can be recovered from a backup made before.", lead: "Install or update LIVEnPERF on an M-VAVE FM-1, SMK-37 Pro or SMK-37 Elite, from this page. The package is checked byte by byte before anything is sent.",
    beforeT: "Before you start",
    b1: "Use Chrome or Edge on a computer, or Chrome on Android.",
    b2: "Connect the unit with a USB data cable straight to the computer: no hub, no adapter chain.",
    b3: "Connect only one unit, and close other apps that use MIDI (the editor too).",
    b4: "While it writes (a few minutes), do not unplug the cable, close this tab or let the computer sleep.",
    s1: "1. Find the unit", connect: "Connect", searching: "Looking for the unit…",
    s2: "2. Model", modelHelp: "Read the model on the label under the unit or on its box.",
    s3: "3. Install",
    go: (v, m) => `Install LIVEnPERF ${v} on the ${m}`, goResume: (m) => `Finish the interrupted update (${m})`, installed: "Installed",
    assisted: "Not available here yet: on this model, an install cut off halfway cannot be recovered from the browser. Install it only with assistance (see the manual).",
    soon: "only with assistance",
    compatT: "Beta firmware: compatibility may break.",
    compat: "LIVEnPERF and Yei Edition are in beta testing. We are making major changes to the sound engines, and some updates may not keep the sounds, songs or settings you saved with earlier versions. We need this freedom now so that old limits don't hold back future versions. Before you update, back up anything you want to keep, and note that older backups may not load in newer versions. We will clearly announce the first release that guarantees backward compatibility.",
    betaT: "Beta testers wanted: LIVEnPERF is new firmware. Install it, play it, and tell us what you find.",
    xiaoWarn: (m) => `Keep the ${m} connected directly to the computer (no USB hub) until the install finishes. If an install on an SMK-37 is cut off halfway, recovering the keyboard needs the XIAO rescue cable (a Seeed XIAO RP2040, a few dollars): it is recommended to have one.`,
    resumeWarn: (m) => `Keep the ${m} connected directly to the computer (no USB hub) until the install finishes. If it is cut off anyway, switch the keyboard off and on: it comes back in update mode, then press Connect and Install to finish. Last resort, if it does not come back: the XIAO rescue cable.`,
    fm1Beta: "FM-1: beta. Versions 1.1 and 1.2 have been tested on the SMK-37 Pro and Elite, not yet on a real FM-1. Back up your setup with the editor before updating, and tell us how it goes.",
    fm1NormalNote: "FM-1: this is the normal 1.0 build, not a -test one (the -test does not fit on the FM-1 yet). It has no battery log.",
    v14Note: "1.4 stores songs and USER sounds in a new format: they are converted the first time the unit starts. Going back to 1.3 or earlier afterwards leaves the songs and USER sounds empty. Before updating, save a full backup with the editor (Backup tab): it opens on any version.",
    usr3Note: "FM-1 from 0.8: user sample slot USR3 is now 76 KB (its last 4 KB keep the pattern bank). A USR3 sample longer than about 7 seconds stops playing after the update: back it up with the editor first and send it again shorter.",
    user27: "Before you update: USER has 42 fewer places in 2.7 (504 on the FM-1, 672 on the SMK-37). If you have presets in USER 505-546 (FM-1) or 673-714 (SMK-37), copy each one to a lower free place first, and put that copy in the banks that use it. After updating they are not erased, but they are not listed and cannot be played.",
    v27Note: "2.7 edits each J engine on its own panel. CHIP and OPS4 are retired, and WAVE too: their factory presets move to a near one of another engine. Your USER presets made with them play as a basic sound; the web editor converts the CHIP and OPS4 ones (Presets tab). In SHOW, tap SAVE and turn PRESETS for the drums' volume or ALGORITHM for the preset's (on the SMK-37, PARA, K3 and K4). Going back to 2.6: J-PRO and J-CZ1 USER presets saved in 2.7 show as empty and return when you install 2.7 again, unless something is saved over them.",
    v26Note: "2.6 renews the sound engines: seven are replaced by new ones (LADDER by J-MINI, DCO by J-106, FM6 by J-DX7, WHEEL by J-B3 and J-FISA...) and two are added, J-8 and J-OBX. Your USER presets are converted as they play: many of them will sound different, so listen to yours before a show. Going back to 2.5.1 or earlier: USER presets saved in 2.6 with J-MINI, J-PRO, J-106, J-C80, J-DX7, J-CZ1, J-8 or J-OBX show as empty, and return when you install 2.6 again. Those of J-B3 and J-FISA stay, as WHEEL. Do not save on 2.5.1 after using 2.6: a USER preset saved over a hidden one replaces it, a bank with factory presets of J-8, J-OBX or J-FISA loses them if you save it there, and sending any bank from the editor can erase them from your other banks too. Save a full backup with the editor first. Going back to 2.4 or earlier also erases the user drum kits. Coming from 2.3 or earlier: TUNE and DECAY now belong to each bank, and tunings made per kit are not carried over.",
    v25Note: "2.5 adds your own drum kits and room for one more language. Going back to 2.4 or earlier erases the user kits and the drum tuning of the banks that use them: save a full backup with the editor first. Coming from 2.3 or earlier: TUNE and DECAY now belong to each bank, and tunings made per kit are not carried over. If your keyboard has a language you loaded with 2.5, send it again from the editor (Device tab): until then a few new texts show in English.",
    v24Note: "Since 2.4 the drums' TUNE and DECAY belong to each bank. Tunings made per kit in 2.3 are not carried over: write them down first if you need them, and set them again in each bank.",
    v141Note: "1.4.1 stores songs as references to their sounds, in a new format: they are converted the first time the unit starts. Going back to 1.4 or an earlier version afterwards loses them: 1.4 erases, as soon as it starts and without asking, the 27 songs and the USER sounds past U336 (FM-1) or U504 (SMK-37); 1.3 and earlier show the songs empty. Before updating, save a full backup with the editor (Backup tab): it opens on any version.",
    olderPkg: (cur, pkg) => `The unit has ${cur}, newer than this package (${pkg}). Installing an older version can erase banks and USER presets when the unit starts (1.4 over 1.4.1 erases all 27 banks). Save a full backup with the editor (Backup tab) first.`,
    olderAck: "I have a backup, or I accept losing the banks and USER presets.",
    famSwitch: (cur, pkg) => pkg === "LIVEnPERF" ? `The unit runs ${cur}. This package is ${pkg}. The first time it starts, it shows OTHER DATA FOUND. HOME keeps what you saved with ${cur}, but nothing is saved while it is kept; holding PARA for 3 seconds erases it. Save a backup first. That backup only loads in ${cur}: keep it for when you go back.` : `The unit runs ${cur}. This package is ${pkg}. The first time it starts, ${pkg} erases what you saved with ${cur}: ${cur === "LIVEnPERF" ? "banks, presets and settings" : "presets and settings"}. Save a backup first. That backup only loads in ${cur}: keep it for when you go back.`,
    famLink: (cur) => `Open the ${cur} editor`,
    famAck: "I have a backup, or I accept losing that data.",
    xiaoLink: "Recovery", xiaoAck: "I understand, and I know where the recovery guide is.",
    found: (t) => `Found: <span class="dev">${t}</span>`,
    found1: (cur) => `It runs ${cur}.`, found2: "It runs another firmware (factory or third party).", onlySmk: "The Yei Edition is only for the SMK-37 Pro and the SMK-37 Elite. For an FM-1, install LIVEnPERF: ", foundFam: (cur, pkg) => `It runs ${cur}. This page installs ${pkg}: read the notice below.`,
    foundYei: "It runs LIVEnPERF Yei Edition: it will be updated with the package for its model.",
    foundOurs: "It runs LIVEnPERF (or SLOOP on an FM-1): it will be updated with the package for its model.",
    foundStock: "It runs another firmware (factory or third party). Choose the model in your hands.",
    foundLoader: "This update was interrupted. Finish it with LIVEnPERF first. Once the keyboard starts, you can go back to the factory firmware.",
    pickModel: "Choose the model.",
    otherSmk: (dev, want) => `The unit reports ${dev}. I checked the label: it is an ${want}. (An Elite with an older firmware reports itself as a Pro.)`,
    notFm1: (dev) => `The unit reports ${dev}: it is not an FM-1. Choose its model.`,
    fm1NotSmk: "The unit reports an FM-1. If it is an SMK-37 running an FM-1 firmware, do not install here: ask for assistance.",
    unknownModel: (dev) => `The unit reports ${dev}. This installer only knows the FM-1, the SMK-37 Pro and the SMK-37 Elite: ask for assistance.`,
    many: (list) => `More than one unit answered (${list}). Unplug all but one and press Connect again.`,
    busy: "Writing the firmware. Do not unplug the unit or close this tab.",
    leave: "The firmware is being written. Leaving now interrupts the update.",
    fetch: "Downloading and checking the package…", start: "Starting the update…", verify: "The unit checks the package…",
    loader: "Switching to update mode (the unit restarts)…", write: (p) => `Writing… ${p}%`, reboot: "Restarting…",
    knownT: "Known problems",
    relT: "2.7.2 release notes",
    macLock: "Keep the Mac unlocked during the installation and click Allow if macOS asks to connect the accessory. If the installer shows an error at the end, unlock the Mac and click Allow before reinstalling or disconnecting: the installation may already be complete.",
    mac: "On a Mac, if a window asks “Allow the accessory to connect?”, click Allow: the update waits for it.",
    exFind: "Waiting for the unit to be back…",
    done: (id) => `Done: the unit runs ${id}. You can unplug it.`,
    doneEx: (id) => `Done: the unit runs ${id}. Now the example samples: keep it connected.`,
    exOn: "Install examples (samples and FM6 voices)",
    exOff: "Without the example samples, the presets that use them (PIANO for GRAND PNO, BREAK for SLICE) play TINE EP and say NOT INSTALLED until you add them in the editor (Library).",
    exNote: "The factory recordings that some presets play (PIANO for GRAND PNO, BREAK for SLICE). They go after the firmware, only into empty sample slots: a sample already on the unit is never replaced. The FM6 voices are LIVEnPERF's own, for the FM6 bank's empty B slots: a voice already there is never replaced. You can also add them later in the editor (Library).",
    busyEx: "Writing the example samples. Do not unplug the unit or close this tab.",
    exWrite: (p) => `Writing the example samples… ${p}%`,
    exTitle: "Examples:",
    exOk: (n, k) => `${n}: written on USR${k + 1}`,
    fm6Item: (n) => `FM6 VOICES (${n})`,
    fm6Ok: (n, a, b) => `FM6 voices: ${n} written on ${a}${n > 1 ? "-" + b : ""}`,
    fm6Some: (n, m) => `FM6 voices: ${n} of ${m} written (the bank had only ${n} free slot${n === 1 ? "" : "s"}; yours were kept)`,
    fm6Full: "FM6 voices: none written (the FM6 bank has no free slot; yours were kept)",
    fm6Failed: (why) => `FM6 voices: not written (${why})`,
    exThere: (n, k) => `${n}: already on USR${k + 1}`,
    exNoSlot: (n) => `${n}: no free sample slot (free one in the editor, Library, then add it there)`,
    exFailed: (n, why) => `${n}: not written (${why})`,
    exSkipped: (n) => `${n}: not written (stopped before)`,
    exBadFile: "the file could not be downloaded whole",
    exPlaying: "the unit is playing: stop it",
    exShow: "the unit is in SHOW",
    exNoUnit: "The unit did not answer the editor after the update, so the examples were not written. The firmware is installed. Add them from the editor: Library (Example samples, FM6 bank > LIVEnPERF voices).",
    exLater: "You can add the missing ones from the editor: Library (Example samples, FM6 bank > LIVEnPERF voices).",
    exUnplug: "You can unplug the unit.",
    nomidi: "This browser has no Web MIDI. Open this page in Chrome or Edge on a computer, or Chrome on Android.",
    ios: "iPhone and iPad cannot install firmware (no Web MIDI there). Use a computer with Chrome or Edge, or an Android phone with Chrome.",
    firefox: "Firefox is not supported for installing. Open this page in Chrome or Edge.",
    insecure: "Open this page over https.",
    denied: "MIDI access with SysEx was not allowed. Allow MIDI in the site settings (the icon in the address bar) and press Connect again.",
    notfound: "No unit found. Check that the cable carries data, that no other app uses MIDI, and press Connect again.",
    model: "The connected unit is not the model chosen. Nothing was written.",
    lost: "The USB connection was lost. Plug it back in (same cable, straight to the computer; switch the unit off and on if it does not show up), press Connect, then Install: the update continues.",
    stopped: "The unit stopped answering. Plug it back in, press Connect, then Install: the update continues.",
    stopped1: "The unit stopped before writing anything. Press Connect and try again.",
    lost1: "The USB connection was lost before anything was written; the unit keeps its previous firmware. Plug it back in (same cable, straight to the computer), press Connect and try again.",
    finish: "This update was interrupted. Finish it with LIVEnPERF first. Once the keyboard starts, you can go back to the factory firmware. Nothing was written.",
    noloader: "The unit in update mode did not appear. Unplug it, plug it back in, press Connect, then Install: it stays in update mode until it is finished.",
    noreturn: "The unit did not come back after the write. On a Mac, unlock it and click Allow if macOS asks to connect the accessory, before reinstalling or disconnecting: the installation may already be complete. Press Connect to check; if the unit still does not show up, switch it off and on.",
    mismatch: (id) => `Written, but the unit reports ${id}. Press Connect to check, and ask for assistance if it repeats.`,
    foreign: (id) => `The unit is in the update mode of another firmware (${id}). Finish that update with its own updater first.`,
    badpkg: (why) => `The package did not pass the check (${why}). Nothing was sent. Reload the page; if it repeats, report it.`,
    badreq: "The unit asked for data outside the package. Nothing more was sent: ask for assistance.",
    error: "Error: ",
    editor: "Editor", manual: "Manual",
    beta: "LIVEnPERF is a community firmware, not made or supported by M-VAVE. Use it at your own risk.",
    credits: "Based on SLOOP by isod89 and Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments. GPL-3.0, no warranty. M-VAVE, FM-1 and SMK-37 are trademarks of their owners.",
  },
  es: {
    other: "English", title: "Instalar LIVEnPERF", rename26: "La versión 2.6.1 corrige una falla de la 2.6: cambiar el nombre o el TYPE de un sonido USER hecho con un motor J cambiaba el sonido de forma permanente. Un sonido ya renombrado no se repara; se puede recuperar desde un respaldo anterior.", lead: "Instala o actualiza LIVEnPERF en un M-VAVE FM-1, SMK-37 Pro o SMK-37 Elite desde esta página. El paquete se revisa byte por byte antes de enviar nada.",
    beforeT: "Antes de empezar",
    b1: "Usa Chrome o Edge en un computador, o Chrome en Android.",
    b2: "Conecta el equipo con un cable USB de datos directo al computador: sin hub ni cadenas de adaptadores.",
    b3: "Conecta un solo equipo y cierra otras apps que usen MIDI (también el editor).",
    b4: "Mientras escribe (unos minutos), no desconectes el cable, no cierres esta pestaña ni dejes que el computador se suspenda.",
    s1: "1. Buscar el equipo", connect: "Conectar", searching: "Buscando el equipo…",
    s2: "2. Modelo", modelHelp: "Lee el modelo en la etiqueta de abajo del equipo o en su caja.",
    s3: "3. Instalar",
    go: (v, m) => `Instalar LIVEnPERF ${v} en el ${m}`, goResume: (m) => `Terminar la actualización interrumpida (${m})`, installed: "Instalado",
    assisted: "Todavía no disponible aquí: en este modelo, una instalación cortada a medias no se puede recuperar desde el navegador. Instálalo solo con asistencia (ver el manual).",
    soon: "solo con asistencia",
    compatT: "Firmware en beta: la compatibilidad puede romperse.",
    compat: "LIVEnPERF y Yei Edition están en pruebas beta. Estamos haciendo cambios importantes en los motores de sonido, y algunas actualizaciones pueden no conservar los sonidos, canciones o ajustes que guardaste con versiones anteriores. Necesitamos esta libertad ahora para que las limitaciones de antes no frenen las versiones futuras. Antes de actualizar, respalda lo que quieras conservar, y ten en cuenta que los respaldos antiguos pueden no cargar en versiones nuevas. Avisaremos claramente cuál es la primera versión que garantiza la compatibilidad hacia atrás.",
    betaT: "Se buscan beta testers: LIVEnPERF es un firmware nuevo. Instálalo, tócalo y cuéntanos lo que encuentres.",
    xiaoWarn: (m) => `Mantén el ${m} conectado directo al computador (sin hub USB) hasta que termine la instalación. Si una instalación en un SMK-37 se corta a medias, recuperar el teclado requiere el cable de rescate XIAO (una Seeed XIAO RP2040, de pocos dólares): se recomienda tener uno.`,
    resumeWarn: (m) => `Mantén el ${m} conectado directo al computador (sin hub USB) hasta que termine la instalación. Si aun así se corta, apaga y enciende el teclado: vuelve en modo de actualización; presiona Conectar e Instalar para terminar. Último recurso, si no vuelve: el cable de rescate XIAO.`,
    fm1Beta: "FM-1: beta. Las versiones 1.1 y 1.2 se probaron en el SMK-37 Pro y Elite, pero aún no en un FM-1 real. Respalda tu configuración con el editor antes de actualizar y cuéntanos cómo te va.",
    fm1NormalNote: "FM-1: esta es la versión 1.0 normal, no una -test (la -test aún no cabe en el FM-1). No lleva registro de batería.",
    v14Note: "La 1.4 guarda las canciones y los sonidos USER en un formato nuevo: se convierten la primera vez que el equipo arranca. Volver después a la 1.3 o anterior deja las canciones y los sonidos USER vacíos. Antes de actualizar, guarda un respaldo completo con el editor (pestaña Respaldo): se abre en cualquier versión.",
    usr3Note: "FM-1 desde la 0.8: el espacio de sample USR3 ahora es de 76 KB (sus últimos 4 KB guardan el banco de patrones). Un sample en USR3 de más de unos 7 segundos deja de sonar tras actualizar: respáldalo antes con el editor y vuelve a enviarlo más corto.",
    user27: "Antes de actualizar: en la 2.7, USER tiene 42 lugares menos (504 en el FM-1, 672 en el SMK-37). Si tienes presets en USER 505 a 546 (FM-1) o 673 a 714 (SMK-37), cópialos primero a lugares libres más bajos y pon esas copias en los bancos que los usan. Después de actualizar no se borran, pero no aparecen en las listas ni se pueden tocar.",
    v27Note: "La 2.7 edita cada motor J en su propio panel. CHIP y OPS4 se retiran, y WAVE también: sus presets de fábrica pasan a uno cercano de otro motor. Tus presets USER hechos con ellos tocan un sonido básico; el editor web convierte los de CHIP y OPS4 (pestaña Presets). En SHOW, toca SAVE y gira PRESETS para el volumen de la batería o ALGORITHM para el del preset (en el SMK-37, PARA, K3 y K4). Si vuelves a la 2.6: los presets USER del J-PRO y J-CZ1 guardados en la 2.7 se ven vacíos y vuelven al instalar la 2.7 otra vez, salvo que guardes algo encima.",
    v26Note: "La 2.6 renueva los motores de sonido: siete se reemplazan por otros nuevos (LADDER por J-MINI, DCO por J-106, FM6 por J-DX7, WHEEL por J-B3 y J-FISA...) y se agregan dos, J-8 y J-OBX. Tus presets USER se convierten al tocarlos: muchos van a sonar distinto, así que escucha los tuyos antes de un show. Si vuelves a la 2.5.1 o anterior: los presets USER guardados en la 2.6 con J-MINI, J-PRO, J-106, J-C80, J-DX7, J-CZ1, J-8 o J-OBX se ven vacíos, y vuelven al instalar la 2.6 otra vez. Los de J-B3 y J-FISA se mantienen, como WHEEL. No guardes en la 2.5.1 después de usar la 2.6: un preset USER guardado sobre uno oculto lo reemplaza, un banco con presets de fábrica de J-8, J-OBX o J-FISA los pierde si lo guardas ahí, y enviar cualquier banco desde el editor puede borrarlos también de tus otros bancos. Guarda antes un respaldo completo con el editor. Volver a la 2.4 o anterior borra además los kits de batería de usuario. Si vienes de la 2.3 o anterior: TUNE y DECAY ahora son de cada banco, y las afinaciones hechas por kit no se conservan.",
    v25Note: "La 2.5 agrega kits de batería propios y espacio para un idioma más. Volver a la 2.4 o anterior borra los kits de usuario y la afinación de batería de los bancos que los usan: guarda antes un respaldo completo con el editor. Si vienes de la 2.3 o anterior: TUNE y DECAY ahora son de cada banco, y las afinaciones hechas por kit no se conservan. Si tu teclado tiene un idioma cargado con la 2.5, envíalo de nuevo desde el editor (pestaña Equipo): hasta entonces algunos textos nuevos salen en inglés.",
    v24Note: "Desde la 2.4, TUNE y DECAY de la batería pertenecen a cada banco. Las afinaciones por kit hechas en la 2.3 no se conservan: anótalas antes si las necesitas y vuelve a ajustarlas en cada banco.",
    v141Note: "La 1.4.1 guarda las canciones como referencias a sus sonidos, en un formato nuevo: se convierten la primera vez que el equipo arranca. Volver después a la 1.4 o a una versión anterior las pierde: la 1.4 borra, apenas arranca y sin preguntar, las 27 canciones y los sonidos USER sobre U336 (FM-1) o U504 (SMK-37); la 1.3 y anteriores muestran las canciones vacías. Antes de actualizar, guarda un respaldo completo con el editor (pestaña Respaldo): se abre en cualquier versión.",
    olderPkg: (cur, pkg) => `El equipo tiene ${cur}, más nueva que este paquete (${pkg}). Instalar una versión anterior puede borrar bancos y presets USER al arrancar (la 1.4 sobre la 1.4.1 borra los 27 bancos). Guarda antes un respaldo completo con el editor (pestaña Respaldo).`,
    olderAck: "Tengo un respaldo, o acepto perder los bancos y los presets USER.",
    famSwitch: (cur, pkg) => pkg === "LIVEnPERF" ? `El equipo tiene ${cur}. Este paquete es ${pkg}. Al arrancar por primera vez muestra OTHER DATA FOUND. HOME conserva lo que guardaste con ${cur}, pero mientras se conserve no se guarda nada; mantener PARA 3 segundos lo borra. Guarda antes un respaldo. Ese respaldo solo se carga en ${cur}: guárdalo para cuando vuelvas.` : `El equipo tiene ${cur}. Este paquete es ${pkg}. Al arrancar por primera vez, ${pkg} borra lo que guardaste con ${cur}: ${cur === "LIVEnPERF" ? "bancos, presets y ajustes" : "presets y ajustes"}. Guarda antes un respaldo. Ese respaldo solo se carga en ${cur}: guárdalo para cuando vuelvas.`,
    famLink: (cur) => `Abrir el editor de ${cur}`,
    famAck: "Tengo un respaldo, o acepto perder esos datos.",
    xiaoLink: "Recuperación", xiaoAck: "Entiendo, y sé dónde está la guía de recuperación.",
    found: (t) => `Encontrado: <span class="dev">${t}</span>`,
    found1: (cur) => `Tiene ${cur}.`, found2: "Tiene otro firmware (de fábrica o de terceros).", onlySmk: "La Yei Edition es solo para SMK-37 Pro y SMK-37 Elite. Para un FM-1, instala LIVEnPERF: ", foundFam: (cur, pkg) => `Tiene ${cur}. Esta página instala ${pkg}: lee el aviso de más abajo.`,
    foundYei: "Tiene LIVEnPERF Yei Edition: se actualizará con el paquete de su modelo.",
    foundOurs: "Tiene LIVEnPERF (o SLOOP en un FM-1): se actualizará con el paquete de su modelo.",
    foundStock: "Tiene otro firmware (de fábrica o de terceros). Elige el modelo que tienes en las manos.",
    foundLoader: "Esta actualización se interrumpió. Termínala primero con LIVEnPERF. Cuando el teclado encienda, puedes volver al firmware de fábrica.",
    pickModel: "Elige el modelo.",
    otherSmk: (dev, want) => `El equipo dice ${dev}. Revisé la etiqueta: es un ${want}. (Un Elite con firmware antiguo se presenta como Pro.)`,
    notFm1: (dev) => `El equipo dice ${dev}: no es un FM-1. Elige su modelo.`,
    fm1NotSmk: "El equipo dice FM-1. Si es un SMK-37 con firmware de FM-1, no instales aquí: pide asistencia.",
    unknownModel: (dev) => `El equipo dice ${dev}. Este instalador solo conoce el FM-1, el SMK-37 Pro y el SMK-37 Elite: pide asistencia.`,
    many: (list) => `Respondió más de un equipo (${list}). Deja uno solo conectado y presiona Conectar otra vez.`,
    busy: "Escribiendo el firmware. No desconectes el equipo ni cierres esta pestaña.",
    leave: "Se está escribiendo el firmware. Si sales ahora, la actualización se interrumpe.",
    fetch: "Descargando y revisando el paquete…", start: "Iniciando la actualización…", verify: "El equipo revisa el paquete…",
    loader: "Pasando a modo de actualización (el equipo se reinicia)…", write: (p) => `Escribiendo… ${p}%`, reboot: "Reiniciando…",
    knownT: "Problemas conocidos",
    relT: "Notas de la versión 2.7.2 (en inglés)",
    macLock: "Mantén el Mac desbloqueado durante la instalación y pulsa Permitir (Allow) si macOS pide conectar el accesorio. Si el instalador marca error al final, desbloquea el Mac y permite el accesorio antes de reinstalar o desconectar: puede que la instalación ya esté completa.",
    mac: "En un Mac, si aparece la ventana «¿Permitir que el accesorio se conecte?», presiona Permitir: la actualización lo espera.",
    exFind: "Esperando que el equipo vuelva…",
    done: (id) => `Listo: el equipo tiene ${id}. Ya puedes desconectarlo.`,
    doneEx: (id) => `Listo: el equipo tiene ${id}. Ahora los samples de ejemplo: mantenlo conectado.`,
    exOn: "Instalar ejemplos (samples y voces FM6)",
    exOff: "Sin los samples de ejemplo, los presets que los usan (PIANO para GRAND PNO, BREAK para SLICE) suenan como TINE EP y dicen NOT INSTALLED hasta que los agregues en el editor (Library).",
    exNote: "Las grabaciones de fábrica que tocan algunos presets (PIANO para GRAND PNO, BREAK para SLICE). Se escriben después del firmware y solo en espacios de sample vacíos: nunca se reemplaza un sample que ya esté en el equipo. Las voces FM6 son propias de LIVEnPERF y van a los espacios B vacíos del banco FM6: nunca se reemplaza una voz que ya esté ahí. También puedes agregarlos después en el editor (Library).",
    busyEx: "Escribiendo los samples de ejemplo. No desconectes el equipo ni cierres esta pestaña.",
    exWrite: (p) => `Escribiendo los samples de ejemplo… ${p}%`,
    exTitle: "Ejemplos:",
    exOk: (n, k) => `${n}: escrito en USR${k + 1}`,
    fm6Item: (n) => `VOCES FM6 (${n})`,
    fm6Ok: (n, a, b) => `Voces FM6: ${n} escrita${n > 1 ? "s" : ""} en ${a}${n > 1 ? "-" + b : ""}`,
    fm6Some: (n, m) => `Voces FM6: ${n} de ${m} escritas (el banco tenía solo ${n} espacio${n === 1 ? "" : "s"} libre${n === 1 ? "" : "s"}; las tuyas se conservaron)`,
    fm6Full: "Voces FM6: no se escribió ninguna (el banco FM6 no tiene espacios libres; las tuyas se conservaron)",
    fm6Failed: (why) => `Voces FM6: no se escribieron (${why})`,
    exThere: (n, k) => `${n}: ya estaba en USR${k + 1}`,
    exNoSlot: (n) => `${n}: no hay espacio de sample libre (libera uno en el editor, Library, y agrégalo ahí)`,
    exFailed: (n, why) => `${n}: no se escribió (${why})`,
    exSkipped: (n) => `${n}: no se escribió (se detuvo antes)`,
    exBadFile: "el archivo no se pudo descargar completo",
    exPlaying: "el equipo está tocando: detenlo",
    exShow: "el equipo está en SHOW",
    exNoUnit: "El equipo no respondió al editor después de la actualización, así que no se escribieron los ejemplos. El firmware quedó instalado. Agrégalos desde el editor: Library (Example samples, FM6 bank > LIVEnPERF voices).",
    exLater: "Puedes agregar los que faltan desde el editor: Library (Example samples, FM6 bank > LIVEnPERF voices).",
    exUnplug: "Ya puedes desconectar el equipo.",
    nomidi: "Este navegador no tiene Web MIDI. Abre esta página en Chrome o Edge en un computador, o en Chrome en Android.",
    ios: "En iPhone y iPad no se puede instalar firmware (no hay Web MIDI). Usa un computador con Chrome o Edge, o un Android con Chrome.",
    firefox: "Firefox no está soportado para instalar. Abre esta página en Chrome o Edge.",
    insecure: "Abre esta página por https.",
    denied: "No se permitió MIDI con SysEx. Permite MIDI en la configuración del sitio (el ícono de la barra de direcciones) y presiona Conectar otra vez.",
    notfound: "No se encontró el equipo. Revisa que el cable sea de datos, que ninguna otra app use MIDI, y presiona Conectar otra vez.",
    model: "El equipo conectado no es el modelo elegido. No se escribió nada.",
    lost: "Se perdió la conexión USB. Vuelve a conectarlo (mismo cable, directo al computador; apaga y enciende el equipo si no aparece), presiona Conectar y luego Instalar: la actualización continúa.",
    stopped: "El equipo dejó de responder. Vuelve a conectarlo, presiona Conectar y luego Instalar: la actualización continúa.",
    stopped1: "El equipo se detuvo antes de escribir nada. Presiona Conectar y vuelve a intentarlo.",
    lost1: "Se perdió la conexión USB antes de escribir nada; el equipo conserva su firmware anterior. Vuelve a conectarlo (mismo cable, directo al computador), presiona Conectar y vuelve a intentarlo.",
    finish: "Esta actualización se interrumpió. Termínala primero con LIVEnPERF. Cuando el teclado encienda, puedes volver al firmware de fábrica. No se escribió nada.",
    noloader: "No apareció el equipo en modo de actualización. Desconéctalo, vuelve a conectarlo, presiona Conectar y luego Instalar: se queda en modo de actualización hasta terminar.",
    noreturn: "El equipo no volvió después de escribir. En un Mac, desbloquéalo y permite el accesorio antes de reinstalar o desconectar: puede que la instalación ya esté completa. Presiona Conectar para revisar; si el equipo sigue sin aparecer, apágalo y enciéndelo.",
    mismatch: (id) => `Escrito, pero el equipo dice ${id}. Presiona Conectar para revisar y pide asistencia si se repite.`,
    foreign: (id) => `El equipo está en el modo de actualización de otro firmware (${id}). Termina primero esa actualización con su propio actualizador.`,
    badpkg: (why) => `El paquete no pasó la revisión (${why}). No se envió nada. Recarga la página; si se repite, avísalo.`,
    badreq: "El equipo pidió datos fuera del paquete. No se envió nada más: pide asistencia.",
    error: "Error: ",
    editor: "Editor", manual: "Manual",
    beta: "LIVEnPERF es un firmware comunitario, no hecho ni soportado por M-VAVE. Úsalo bajo tu propio riesgo.",
    credits: "Basado en SLOOP de isod89 y Felucca de Leo Kuroshita (@kurogedelic), Hügelton Instruments. GPL-3.0, sin garantía. M-VAVE, FM-1 y SMK-37 son marcas de sus dueños.",
  },
};

let lang = new URLSearchParams(location.search).get("lang") === "es" ? "es" : (localStorage.getItem("lnp-inst-lang") || "en");
const t = (k, ...a) => { const v = T[lang][k] ?? T.en[k]; return typeof v === "function" ? v(...a) : v; };

let manifest = null, access = null, up = null;
let dev = null;          // { text, model, loader } of the unit found
let chosen = null;       // "fm1" | "pro" | "elite"
let writing = false, wakeLock = null, blocked = false, finished = false;   // finished: this unit's install (and examples) ended, nothing left to press
let lastStatus = null, lastResult = null;
let exIndex = null, exWant = null, lastEx = null;   // the example sets (index.json), the ids ticked, the last outcome   // [key, args] to re-render on a language change

function render() {
  document.documentElement.lang = lang;
  $("lang").textContent = t("other");
  for (const el of document.querySelectorAll("[data-t]")) el.textContent = t(el.dataset.t);
  if (manifest) $("ver").textContent = "v" + manifest.version;
  $("betaBox").hidden = !(manifest && manifest.beta);
  renderModels();
  renderFound();
  if (lastStatus) showStatus();
  if (lastResult) showResult(...lastResult);
  $("busy").textContent = t($("busy").dataset.t);
  showEx(lastEx);
}

// while the unit restarts (loader, reboot, before the example samples) a Mac may hold it behind "Allow the
// accessory to connect?" (a new USB name, as 1.1's): after a few seconds the status adds how to answer it
const MAC_WAIT = new Set(["loader", "reboot", "exFind"]);
const BACK_MS = 180000;                                        // (instead of 60 s: the person may take a while to see the window)
let macTimer = 0, macShown = false;
function showStatus() { $("status").textContent = lastStatus ? t(...lastStatus) + (macShown ? " " + t("mac") : "") : ""; }
function setStatus(k, ...a) {
  clearTimeout(macTimer); macShown = false;
  lastStatus = k ? [k, ...a] : null;
  showStatus();
  if (MAC_WAIT.has(k)) macTimer = setTimeout(() => { macShown = true; showStatus(); }, 6000);
}
function showResult(kind, k, ...a) {
  lastResult = k ? [kind, k, ...a] : null;
  const r = $("result");
  r.hidden = !k;
  if (!k) return;
  r.className = "msg " + kind;
  r.textContent = t(k, ...a);
}
const bar = (p) => { $("bar").style.width = Math.max(0, Math.min(100, p)) + "%"; };

/* ------------------------------------------------------------------ browser --- */
function browserProblem() {
  const ua = navigator.userAgent;
  if (/iPad|iPhone|iPod/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1)) return "ios";
  if (!window.isSecureContext) return "insecure";
  if (/Firefox\//.test(ua)) return "firefox";
  if (!navigator.requestMIDIAccess) return "nomidi";
  return null;
}

/* ---------------------------------------------------------------- the unit --- */
function devKind() {
  if (!dev) return null;
  if (dev.loader) return OUR_LOADER({ text: dev.text }) ? "loader" : "foreign";
  if (OURS.test(dev.text)) return "ours";
  return "stock";
}

// (Auditor 1.4.1, P1) the version an identity names, as a number to compare (_567XYZ = X.Y.Z; _9XY = 0.X.Y), or -1
function verNum(text) {
  const m = /_(?:56[78](\d)(\d)(\d)|9(\d)(\d))$/.exec(text || "");
  return !m ? -1 : m[1] ? +m[1] * 100 + +m[2] * 10 + +m[3] : +m[4] * 10 + +m[5];
}
// the edition an identity belongs to: 567 LIVEnPERF (and _9XY: 1.0 or earlier), 568 the LIVEnPERF Yei Edition (their version numbers are not comparable), or null
const famOf = (text) => { const m = /_(?:(56[78])\d{3}|9\d\d)$/.exec(text || ""); return m ? m[1] || "567" : null; };
const famEditor = (f) => (f === "568" ? "https://livenperf.jimmhy.band/yei/editor/" : "https://livenperf.jimmhy.band/editor/");   // (a backup is made with the editor of what is on the unit)
const famName = (f) => (f === "568" ? "LIVEnPERF Yei Edition" : "LIVEnPERF");
const verText = (text) => { const n = verNum(text); return n < 0 ? text : `${Math.floor(n / 100)}.${Math.floor(n / 10) % 10}.${n % 10}`; };

function renderFound() {
  const f = $("found");
  if (!dev) { f.hidden = true; return; }
  f.hidden = false;
  const k = devKind();
  f.className = "msg" + (k === "foreign" ? " err" : "");
  const fd = famOf(dev.text), fp = famOf(((manifest && Object.values(manifest.models).find((m) => m.product)) || {}).product);   // (this page's edition)
  const note = k === "foreign" ? t("foreign", dev.text) : noFm1() && k !== "loader" ? (k === "ours" ? t("found1", famName(fd)) : t("found2")) : k === "ours" && fd && fp && fd !== fp ? t("foundFam", famName(fd), famName(fp)) : t({ ours: fd === "568" ? "foundYei" : "foundOurs", stock: "foundStock", loader: "foundLoader" }[k]);
  f.innerHTML = t("found", dev.text.replace(/</g, "&lt;")) + "<br>";
  f.append(note);
}

// (QW-27-10) an FM-1 with our firmware on the page of the edition that has no package for it
const noFm1 = () => !!(dev && manifest && !manifest.models.fm1 && devKind() !== "foreign" && modelOf(dev.text) === "FM-1");
// the model the unit decides by itself (our firmware or our loader), or null (ask)
function fixedModel() {
  const k = devKind();
  return k === "ours" || k === "loader" ? keyOf(modelOf(dev.text)) : null;
}

function renderModels() {
  const box = $("models");
  box.textContent = "";
  if (!manifest) return;
  const fixed = fixedModel();
  for (const [key, m] of Object.entries(manifest.models)) {
    const lab = document.createElement("label");
    const r = document.createElement("input");
    r.type = "radio"; r.name = "model"; r.value = key; r.checked = chosen === key;
    r.disabled = writing || installing || !dev || devKind() === "foreign" || (fixed && fixed !== key);
    r.onchange = () => { finished = false; chosen = key; $("other").checked = false; $("ack").checked = false; check(); };
    lab.append(r, document.createTextNode(m.name));
    if (!m.enabled) { const s = document.createElement("small"); s.textContent = t("soon"); lab.append(s); }
    if (r.disabled) lab.classList.add("dis");
    box.append(lab);
  }
  check();
}

// what stops the install with the chosen model, or null; sets the step 2 message and the button
function check() {
  if (installing) {                                            // (Auditor 3 B1: nothing else starts while one install runs)
    const cm = chosen && manifest && manifest.models[chosen];
    if (cm) $("go").textContent = t("go", manifest.version, cm.name);   // (QW-I11: the label still follows the language)
    $("go").disabled = true; return false;
  }
  const msg = $("modelMsg"), other = $("otherBox"), go = $("go");
  let why = null, warn = null;
  other.hidden = true;
  const m = chosen && manifest.models[chosen];
  const dm = dev ? modelOf(dev.text) : "";
  const k = devKind();
  if (!dev || blocked) why = null;
  else if (k === "foreign") why = t("foreign", dev.text);
  else if (noFm1()) why = t("onlySmk");
  else if (!m) why = t("pickModel");
  else if (chosen === "fm1" && dm !== "FM-1") why = SMK_FAMILY.test(dm) ? t("notFm1", dm) : t("unknownModel", dm);
  else if (chosen !== "fm1" && dm === "FM-1") why = t("fm1NotSmk");
  else if (chosen !== "fm1" && !keyOf(dm)) why = t("unknownModel", dm);
  else if (chosen !== "fm1" && keyOf(dm) !== chosen) {
    other.hidden = false;
    $("otherT").textContent = t("otherSmk", dm, m.name);
    if (!$("other").checked) why = "";
  }
  if (!why && m && !m.enabled) { why = t("assisted"); warn = true; }
  const wb = $("warnBox");
  // an older package than the unit's firmware: said, and ticked before it goes on (it can erase songs and USER sounds)
  const fd = dev && famOf(dev.text), fp = m && famOf(m.product);
  const switched = why === null && m && m.enabled && k === "ours" && fd && fp && fd !== fp;   // (the other edition: not an older or newer version)
  const older = why === null && m && m.enabled && k === "ours" && m.product && !switched && verNum(dev.text) > verNum(m.product) && verNum(m.product) >= 0;
  const from = k === "ours" && fd === "567" ? verNum(dev.text) : -1;
  if ($("note26")) $("note26").hidden = from !== 260;   // (2.6's USER > NAME notice: to a unit of 2.6.0 only; 2.6.1 fixed it)
  // the version's note tells what changes from an earlier X.Y: not to a unit that already has it (QA I261-2: 2.6 to 2.6.1),
  // nor to the other edition ("your presets stay" is not so from there)
  const had = k === "ours" && fd && fd === fp && Math.floor(verNum(dev.text) / 10) === Math.floor(verNum(m.product) / 10);
  // (2.7) USER has 42 places fewer: said first, only when a unit of before is updated to it
  const note = m && m.note && !had && !switched ? (m.note === "v27Note" && from >= 0 && from < 270 ? t("user27") + "\n\n" : "") + t(m.note) + (m.note === "v27Note" && from < 260 ? "\n\n" + t("v26Note") : "") : "";
  wb.hidden = !(why === null && m && m.enabled && (m.warn === "xiao" || m.warn === "resume" || note || older || switched));
  $("warnLink").hidden = !m || !m.warn;
  $("famBox").hidden = !switched;
  if (!wb.hidden && !m.warn) {                 // a note for this version only (packages.json "note": a key of T)
    $("ack").closest("label").hidden = true;
    $("warnT").textContent = note;
  } else if (!wb.hidden) {
    const must = m.warn === "xiao";            // "resume" (0.8): a cut install comes back by itself; the XIAO is the last resort
    $("ack").closest("label").hidden = !must;
    $("warnT").textContent = t(must ? "xiaoWarn" : "resumeWarn", m.name) + (note ? "\n\n" + note : "");   // (1.4: the version's note too)
    $("warnLink").textContent = t("xiaoLink");
    $("warnLink").href = (manifest.recovery || {})[lang] || "../manual/";
    $("ackT").textContent = t("xiaoAck");
    if (must && !$("ack").checked) why = "";
  }
  if (switched) {
    $("ack").closest("label").hidden = false;
    $("famT").textContent = t("famSwitch", famName(fd), famName(fp));
    $("famLink").textContent = t("famLink", famName(fd));
    $("famLink").href = famEditor(fd);
    $("ackT").textContent = t("famAck");
    if (!$("ack").checked) why = "";
  }
  if (older) {
    $("ack").closest("label").hidden = false;
    const was = $("warnT").textContent;
    $("warnT").textContent = t("olderPkg", verText(dev.text), verText(m.product)) + (was ? "\n\n" + was : "");
    $("ackT").textContent = m.warn === "xiao" ? t("olderAck") + " " + t("xiaoAck") : t("olderAck");
    if (!$("ack").checked) why = "";
  }
  msg.hidden = !why;
  msg.className = "msg" + (warn ? " warn" : " err");
  msg.textContent = why || "";
  if (why && noFm1()) { const a = document.createElement("a"); a.href = a.textContent = "https://livenperf.jimmhy.band/install/"; msg.append(a); }
  const ready = dev && m && why === null && !blocked;
  $("step2").classList.toggle("off", !dev);
  $("step3").classList.toggle("off", !ready);
  go.disabled = !ready || writing || installing || finished;
  renderEx();
  go.textContent = finished ? t("installed") : m ? (k === "loader" ? t("goResume", m.name) : t("go", manifest.version, m.name)) : t("go", manifest ? manifest.version : "", "…");
  return ready;
}

async function connect() {
  if (installing) return;                                       // (a Connect during the download or the write stops it)
  $("connect").disabled = true;
  showResult(null); setStatus(null); bar(0);
  const before = dev && { text: dev.text, chosen, other: $("other").checked, ack: $("ack").checked };
  finished = false; dev = null; chosen = null; $("other").checked = false; $("ack").checked = false;
  $("found").hidden = false; $("found").className = "msg"; $("found").textContent = t("searching");
  try {
    if (!access) {
      try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw Object.assign(new Error("denied"), { code: "denied" }); }
      up = new Updater(access);
    }
    const outs = [...access.outputs.values()];
    const answered = [];
    for (const input of [...access.inputs.values()].filter((i) => i.state !== "disconnected" && FM1_PORT.test(i.name || ""))) {
      const d = await up.probe(input, outs, null);
      if (d) { d.link.close(); answered.push(d.id); }
    }
    if (!answered.length) {                      // a loader with a generic port name (Windows)
      const d = await up.find(IS_OTA, true);
      if (d) { d.link.close(); answered.push(d.id); }
    }
    if (!answered.length) throw Object.assign(new Error("notfound"), { code: "notfound" });
    const texts = [...new Set(answered.map((i) => i.text))];
    if (texts.length > 1) { $("found").className = "msg err"; $("found").textContent = t("many", texts.join(", ")); return; }
    const id = answered[0];
    dev = { text: id.text, model: modelOf(id.text), loader: IS_OTA(id) };
    chosen = fixedModel();
    if (!chosen && before && before.text === dev.text) {   // the same unit again: keep what was chosen
      chosen = before.chosen; $("other").checked = before.other; $("ack").checked = before.ack;
    }
  } catch (e) {
    $("found").className = "msg err";
    $("found").textContent = errText(e);
    dev = null;
  } finally {
    $("connect").disabled = writing || installing;
    render();
  }
}

/* ---------------------------------------------------------------- writing --- */
async function wake() { try { wakeLock = await navigator.wakeLock?.request("screen"); } catch (_) { wakeLock = null; } }
function onLeave(e) { if (writing) { e.preventDefault(); e.returnValue = t("leave"); return t("leave"); } }
function lock(on, busy = "busy") {
  writing = on;
  $("busy").dataset.t = busy; $("busy").textContent = t(busy);
  document.body.classList.toggle("writing", on);
  $("busy").hidden = !on;
  $("connect").disabled = on || installing;
  if (on) wake(); else { try { wakeLock?.release(); } catch (_) {} wakeLock = null; }
  renderModels();
}
window.addEventListener("beforeunload", onLeave);
document.addEventListener("visibilitychange", () => { if (writing && document.visibilityState === "visible") wake(); });

function errText(e) {
  const c = e && e.code;
  if (c === "mismatch" || c === "foreign") return t(c, e.detail || "?");
  if (c === "badpkg") return t("badpkg", e.detail || e.message);
  if (c === "notfound") return t("notfound") + (up ? up.seen() : "");
  if (c && T.en[c]) return t(c);
  return t("error") + (e && e.message ? e.message : String(e));
}

// (Auditor 3 B1) set at once, before the first await: a double click, or Connect during the download, can not start
// a second session on the same MIDI input. Only the session that set it clears it.
let installing = false;
async function install() {
  if (installing || !check()) return;
  installing = true;
  $("go").disabled = true; $("connect").disabled = true;
  renderModels();
  try { await install1(); } finally { installing = false; $("connect").disabled = writing; render(); check(); }
}
async function install1() {
  const m = manifest.models[chosen];
  const resume = devKind() === "loader";
  const exSets = exPicked(), fm6 = fm6Picked();
  showResult(null); showEx(null); bar(0);
  let wrote = false;
  try {
    setStatus("fetch");
    const res = await fetch("firmware/" + m.file, { cache: "no-cache" });
    if (!res.ok) throw Object.assign(new Error(`HTTP ${res.status}`), { code: "badpkg", detail: `HTTP ${res.status}` });
    const { product, image } = await checkPackage(new Uint8Array(await res.arrayBuffer()), m);
    lock(true);
    const step = (k, n) => {
      if (k === "write") { wrote = true; const p = Math.min(99, Math.round((n || 0) * 512 * 100 / image.length)); bar(p); setStatus("write", p); }
      else if (k === "verify") setStatus("verify");
      else if (k === "start" || k === "loader" || k === "reboot") setStatus(k);
    };
    let got;
    if (resume) {
      if (!OURS.test(product)) throw Object.assign(new Error("finish"), { code: "finish" });   // (2.5: a cut update of ours is never finished with another firmware's package)
      const ota = await up.find(IS_OTA, true);
      if (!ota) throw Object.assign(new Error("noloader"), { code: "noloader" });
      if (!OUR_LOADER(ota.id) || keyOf(modelOf(ota.id.text)) !== chosen) { ota.link.close(); throw Object.assign(new Error("foreign"), { code: "foreign", detail: ota.id.text }); }
      const s = await up.write(ota, image, step);
      if (!s.finished) throw Object.assign(new Error("stopped"), { code: s.lost ? "lost" : "stopped" });
      step("reboot");
      await sleep(3000);
      const back = await up.waitFor((id) => !IS_OTA(id), BACK_MS);
      if (!back) throw Object.assign(new Error("noreturn"), { code: "noreturn" });
      back.link.close();
      if (back.id.text !== product) throw Object.assign(new Error("mismatch"), { code: "mismatch", detail: back.id.text });
      got = back.id.text;
    } else {
      got = await up.install(image, product, step, { sameKeyboard: $("other").checked, loaderMs: BACK_MS, backMs: BACK_MS });
    }
    bar(100);
    setStatus(null);
    lock(false);
    showResult("ok", exSets.length || fm6 ? "doneEx" : "done", got);
    finished = !(exSets.length || fm6);
    dev = { text: got, model: modelOf(got), loader: false };
    { const k = keyOf(modelOf(got)); if (k) chosen = k; }   // (QW-I3: the other models are not offered for a unit that now runs this one)
    renderFound(); renderModels();
    check();
    if (exSets.length || fm6) await exUpload(exSets, fm6);
  } catch (e) {
    lock(false);
    setStatus(null);
    const c = e && e.code;
    // "stopped" in step 1 (nothing written) reads differently from a stop during the write
    const shown = (c === "stopped" || c === "lost") && !wrote && !resume ? Object.assign(e, { code: c + "1" }) : e;
    lastResult = null;
    const r = $("result"); r.hidden = false; r.className = "msg err"; r.textContent = errText(shown);
    if (["lost", "stopped", "noloader", "noreturn", "mismatch"].includes(c)) { dev = null; render(); }
  }
}

/* -------------------------------------------------------- example samples --- */
// (PO / Jim 2026-12-11: the factory recordings left the firmware.) After the firmware, the sets ticked go into the
// unit's EMPTY sample slots by the editor protocol (SMP_INFO, SMP_BEGIN/WRITE/END; the unit checks the CRC at the
// end): the same code as the editor's Library > Example samples. A cut leaves that slot empty: Install again, or the editor.
const exBoard = () => (chosen === "fm1" ? 0 : 1);
const exSets = () => (exIndex && chosen ? EX.forBoard(exIndex, exBoard()) : []);
const exPicked = () => ($("exOn").checked ? exSets().filter((x) => exWant.has(x.id)) : []);
let fm6Voices = null;                                          // [packed 128] LIVEnPERF's voices, or null: not offered
const fm6Picked = () => !!(chosen && fm6Voices && $("exOn").checked && exWant.has(FM6_ID));

function renderEx() {
  const sets = exSets(), list = $("exList");
  $("exBox").hidden = !sets.length && !(chosen && fm6Voices);
  $("exOn").disabled = writing;
  list.hidden = !$("exOn").checked;
  $("exOff").hidden = $("exOn").checked || !sets.length;   // (DevOps, Elite: from 1.0.1 without them, SAMPLE sounds fall back to TINE EP)
  list.textContent = "";
  for (const x of sets) {
    const lab = document.createElement("label"), c = document.createElement("input"), sm = document.createElement("small");
    c.type = "checkbox"; c.value = x.id; c.checked = exWant.has(x.id); c.disabled = writing;
    c.onchange = () => { if (c.checked) exWant.add(x.id); else exWant.delete(x.id); };
    sm.textContent = Math.round(x.bytes / 1024) + " KB";
    lab.append(c, document.createTextNode(x.name), sm);
    list.append(lab);
  }
  if (chosen && fm6Voices) {
    const lab = document.createElement("label"), c = document.createElement("input"), sm = document.createElement("small");
    c.type = "checkbox"; c.value = FM6_ID; c.checked = exWant.has(FM6_ID); c.disabled = writing;
    c.onchange = () => { if (c.checked) exWant.add(FM6_ID); else exWant.delete(FM6_ID); };
    sm.textContent = "4 KB";
    lab.append(c, document.createTextNode(t("fm6Item", fm6Voices.length)), sm);
    list.append(lab);
  }
}

function exWhy(e) {
  if (e && e.file) return t("exBadFile");
  if (e && e.key === "playing") return t("exPlaying");
  if (e && e.key === "showMode") return t("exShow");
  return (e && e.message) || "?";
}
// out: {lines: [[key, ...args]], end: key, kind} | {msg: key} | null
function showEx(out) {
  lastEx = out;
  const r = $("exResult");
  r.hidden = !out;
  if (!out) return;
  if (out.msg) { r.className = "msg warn"; r.textContent = t(out.msg); return; }
  r.className = "msg " + out.kind;
  r.textContent = [t("exTitle"), ...out.lines.map((l) => t(...l)), t(out.end)].join("\n");
}

// the voices into the bank's empty slots, in order -> a result line
async function fm6Upload(rq) {
  try {
    const it = (await bkList(rq)).find((x) => x.id === 8);
    if (!it) throw new Error("no FM6 bank");
    const slots = FM6.bankUnobj(it.len ? await bkRead(rq, it) : new Uint8Array(0));
    if (!slots) throw new Error("FM6 bank not read");
    const free = slots.map((x, k) => (x ? -1 : k)).filter((k) => k >= 0).slice(0, fm6Voices.length);
    if (!free.length) return { ok: true, line: ["fm6Full"] };
    free.forEach((k, i) => { slots[k] = fm6Voices[i]; });
    await bkWrite(rq, 8, FM6.bankObj(slots));
    const n = free.length, m = fm6Voices.length;
    return { ok: true, line: n < m ? ["fm6Some", n, m] : ["fm6Ok", n, "B" + (free[0] + 1), "B" + (free[n - 1] + 1)] };
  } catch (e) {
    return { ok: false, line: ["fm6Failed", exWhy(e)] };
  }
}

async function exUpload(sets, fm6 = false) {
  let link = null, input = null;
  lock(true, "busyEx"); bar(0); setStatus("exFind");
  try {
    const d = await up.waitFor((id) => !IS_OTA(id), BACK_MS);
    if (!d) throw new Error("no unit");
    d.link.close();                                            // (the handshake's callback; the ports stay open)
    input = d.link.input;
    const output = d.link.output;
    link = new Link((b) => output.send(b), { timeout: 600 });
    input.onmidimessage = (e) => link.receive(e.data);
    const rq = (q, o) => link.request(q, o);
    let info = null;                                           // (just booted: the editor side may need a moment)
    for (const end = Date.now() + 15000; !info && Date.now() < end;) {
      try { info = parse[CMD.INFO](await rq(req.info(), { timeout: 800, retries: 0 })); } catch (_) { await sleep(500); }
    }
    if (!info) throw new Error("no answer");
    setStatus("exWrite", 0);
    const res = sets.length ? await EX.installSets(rq, exBoard(), EX_BASE, sets, new Set(sets.map((x) => x.id)),
      (p) => { const q = Math.min(99, Math.round(p * 100)); bar(q); setStatus("exWrite", q); }) : [];
    const f6 = fm6 ? await fm6Upload(rq) : null;
    const lines = res.map((q) => {
      if (q.why === "ok") return ["exOk", q.x.name, q.k];
      if (q.why === "there") return ["exThere", q.x.name, q.k];
      if (q.why === "noSlot") return ["exNoSlot", q.x.name];
      return q.err && q.err.skipped ? ["exSkipped", q.x.name] : ["exFailed", q.x.name, exWhy(q.err)];
    });
    if (f6) lines.push(f6.line);
    const all = res.every((q) => q.why === "ok" || q.why === "there") && (!f6 || f6.ok);
    bar(100);
    showEx({ kind: all ? "ok" : "warn", lines, end: all ? "exUnplug" : "exLater" });
    showResult("ok", "done", dev.text);                         // the one final message: the "keep it connected" line is replaced
    finished = true;
    check();
  } catch (_) {
    showEx({ msg: "exNoUnit" });
  } finally {
    if (link) link.close();
    if (input) input.onmidimessage = null;
    setStatus(null);
    lock(false);
  }
}

/* ------------------------------------------------------------------- start --- */
$("lang").onclick = () => { lang = lang === "es" ? "en" : "es"; localStorage.setItem("lnp-inst-lang", lang); render(); };
$("connect").onclick = connect;
$("go").onclick = install;
$("other").onchange = check;
$("ack").onchange = check;
$("exOn").onchange = renderEx;

(async () => {
  // (2.3.2, QA M-3) manifest.json, not packages.json: a page still cached from 2.3.1 or before (GitHub Pages keeps
  // index.html ~10 min) reads packages.json, where the FM-1 is off (publish.sh): its loader check does not know the
  // FM-1 2.3.2 loader's name (ota-FM-1_567232) and would stop half way
  try { manifest = await (await fetch("manifest.json", { cache: "no-cache" })).json(); } catch (_) { manifest = null; }
  try {                                                        // (no index yet: no example samples offered)
    exIndex = await EX.fetchIndex(EX_BASE);
    exWant = new Set(EX.forBoard(exIndex, 0).concat(EX.forBoard(exIndex, 1)).filter((x) => EX.DEFAULT_ON.includes(x.name)).map((x) => x.id));
  } catch (_) { exIndex = null; }
  if (!exWant) exWant = new Set();
  try {                                                        // (no bank file: no FM6 voices offered)
    const res = await fetch(FM6_EX, { cache: "no-cache" });
    if (!res.ok) throw new Error("HTTP " + res.status);
    const v = FM6.parseSysex(new Uint8Array(await res.arrayBuffer())).voices.filter((x) => !/^INIT VOICE/.test(x.name || ""));
    if (v.length) { fm6Voices = v.map((x) => FM6.pack(x.v)); exWant.add(FM6_ID); }   // (ticked: it only fills empty slots)
  } catch (_) { fm6Voices = null; }
  const p = browserProblem();
  if (p) { blocked = true; $("browser").hidden = false; $("browser").textContent = t(p); $("connect").disabled = true; }
  render();
  if (p) { const ob = new MutationObserver(() => { $("browser").textContent = t(p); }); ob.observe($("lang"), { childList: true }); }
})();
