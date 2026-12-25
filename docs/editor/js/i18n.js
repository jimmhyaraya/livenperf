// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the words, in English and Spanish (as the manual)
export const STR = {
  en: {
    title: "LIVEnPERF Editor", tagline: "Set up your live set on the computer, then save it to the FM-1.",
    connect: "Connect FM-1", emu: "Emulator", demo: "Demo", disconnect: "Disconnect",
    read: "Read from FM-1", send: "Save to FM-1", sendN: "Save to FM-1 ({n})", fillNeedsDrums: "FILL plays on the drums: turn the drums on first.", delPartQ: "Delete part {n}?",
    pedDup: "same code as another action", pedDupMsg: "{c} is used by two actions: only one of them will act. Give each action its own code.", saveFile: "Download file", openFile: "Open file",
    notConnected: "Not connected", connectedTo: "Connected: {name}", fromFile: "From a file", demoNote: "Demo: a simulated FM-1 with a sample set. Nothing leaves this page.",
    noMidi: "This browser has no Web MIDI, so it cannot talk to the FM-1. Use Chrome or Edge on a computer, or Chrome on Android. Safari, iPhone and iPad do not have it. You can still try the Demo and work with files.",
    denied: "MIDI access was refused. Allow MIDI (with SysEx) for this site in the browser settings and try again.",
    yeiUnit: "This unit runs the LIVEnPERF Yei Edition. Use its own editor: /yei/editor/ (the Yei installer can also return it to LIVEnPERF).",
    noDevice: "No FM-1 answered. Check the USB cable, that the FM-1 is on and runs LIVEnPERF, and close other apps that use its MIDI port.",
    firmwareOld: "This FM-1 runs firmware without the editor door (LIVEnPERF 0.5 or later is needed). Update the firmware.",
    editorOld: "The FM-1 has a newer firmware than this editor knows. Reload this page to update the editor.",
    playing: "The FM-1 is playing. Stop the music and save again: writing the memory cuts the sound for a moment.",
    showMode: "The FM-1 is in SHOW: nothing is saved there. Leave SHOW to save; your changes stay here.",
    changedOnDevice: "The FM-1 changed since the editor read it (something was saved on it). OK: overwrite it with the editor's version. Cancel: read the FM-1 again (your changes not saved are lost).",
    partial: "Saving stopped: {why} Written: {done}. Not written: {left}. The FM-1 is consistent; press Save to FM-1 again.",
    unreadable: "(unreadable)", fileMaps: "The file includes a pedal map and a MIDI remote map. OK: use the file's. Cancel: keep this FM-1's maps (the songs, parts and grooves still come from the file).", setObj: "the set (order, parts, grooves, pedals and play)", badObjects: "Some memory blocks have a size this editor does not know ({list}): they are left as they are on the FM-1 and are not saved. Update the editor (reload the page).",
    setTrimmed: "This firmware (before 2.4) does not take three options, left out: STOP on a NOTE from 64 up (it goes back to CC 80), the controller's KNOBS ABS and SAVING MANUAL.", rsTuning: "The drum tuning of a bank is kept in the unit, not in the backup: on another unit its drums may play untuned. Check them.", objectUnknown: "This unit's firmware does not have this setting. Update the firmware to use it.",
    langTrimmed: "The unit's language was left out: this firmware (before 2.5) is in English only.", kitsDown: "This firmware (before 2.5) has no user drum kits. These now play the factory kit theirs was copied from, without its changes: {list}.", kitsGone: "User drum kits left out: {n}.", kitsEmpty: "The backup has no kit for these, and this unit has none in that place: their drums play the 808 until you choose another. {list}.", kitsFull: "This unit's 16 user drum kits are all in use and the file brings another. Nothing changed: delete one on the unit and try again.", kitsReplQ: "The user drum kits of {to} are replaced. These are lost: {list}.", untunedList: "Drum tuning not carried, their drums play untuned: {list}.", oKits: "user drum kits", oTunes: "drum tuning", kitEmptyOpt: "K{n} EMPTY",
    invalid: "The FM-1 refused the data as invalid. Nothing was changed on it. Please report this.",
    stale: "The FM-1 changed while reading. Read again.", staleSend: "The FM-1 changed while saving (it saved something, or went into SHOW). Nothing more was written; check it and save again.", read_: "Reading failed: {d}", write: "Saving failed: {d}",
    popup: "The browser blocked the emulator's tab. Allow pop-ups for this site.", emuClosed: "The emulator tab was closed.",
    emuWaiting: "In the emulator's tab, press Power on. The editor connects by itself.",
    reading: "Reading...", sending: "Saving...", readOk: "Read: {songs} songs, {set} in the set.", sendOk: "Saved to your FM-1.",
    nothingToSend: "Nothing changed.", fileOk: "File loaded. Save to FM-1 writes it there.", badFile: "This is not a LIVEnPERF backup, or it is damaged.",
    unsaved: "There are changes not saved to the FM-1. Leave anyway?", confirmRead: "Reading replaces the changes you have not saved. Continue?",
    helpLabel: "Help", helpClose: "Close help",
    tabSet: "Set & songs", tabPedals: "Pedals & play", tabGrooves: "Grooves", tabPatterns: "Patterns", tabAbout: "Help",
    setlist: "Setlist", setEmpty: "The set is empty. Add songs from the library.", library: "Song library", slot: "Slot",
    add: "Add to set", remove: "Remove from set", up: "Up", down: "Down", newSong: "New song", duplicate: "Duplicate to...", erase: "Erase",
    eraseQ: "Erase song {name}? It leaves the set too.", empty: "(empty)", pickSlot: "Pick an empty slot", noEmpty: "No empty slot left.",
    song: "Song", name: "Name", bpm: "BPM", key: "Key", scale: "Scale", sig: "Time sig.", swing: "Swing",
    selectSong: "Pick a song in the setlist or the library.", sounds: "Sounds", soundsNote: "A song has up to 7 sounds; its parts choose which sound each track plays. Edit a sound and you hear it on the FM-1 while you change it; Done puts the FM-1 back as it was. Save to FM-1 writes the song with its sounds.",
    kind: ["empty", "synth", "drums"], parts: "Parts", addPart: "Add part", delPart: "Delete", part: "Part",
    track: "Track {n}", drums: "Drums", silent: "silent", own: "sound's own", arp: "Arp", noFx: "No FX", link: "Link", fill: "Fill", colour: "Colour", auto: "auto",
    pedals: "Pedal map and MIDI channels", chPlay: "PLAY channel (notes)", chPedal: "PEDAL channel (this map)", chCtrl: "CONTROL channel (the remote)", chMulti: "MULTI: each player (3 sounds + the drums) on its own channel", same: "SAME as PLAY", sameCtrl: "SAME as CONTROL", chNoDev: "Connect a device and press Read to see and change its MIDI channels.", chOnDevice: "The MIDI channels are set on the FM-1 (GLO > MIDI): this FM-1's firmware is older than the editor's channels page.", off: "OFF", pcOn: "Program Change picks the song", action: "Action", code: "Pedal sends",
    play: "Play", quant: "QUANT (parts and songs change on)", countIn: "COUNT IN", output: "Output", stereo: "STEREO", mono: "MONO",
    tipStar: "Star it (kept in this browser).", tipStarOnly: "Show only the starred sounds.", starsOnly: "Starred", viewCards: "Cards", viewList: "List", tipCards: "Switch between the list and the cards.",
    playTitle: "Play", playDemoMute: "Demo: no sound", playKeys: "Piano keyboard", playOctDn: "Octave down", playOctUp: "Octave up", playVel: "Velocity", playKeysHelp: "Computer keys: A-L (white), W-P (black), Z / X octave.", playNoBridge: "To hear it, the emulator has to be open (or connect it first).", playOpen: "Open emulator", playHere: "Sound in this page", playFramePower: "Press Power on in the small emulator below, then play.",

    pedHelp: { "SONG-": "previous song", "SONG+": "next song", "PART-": "previous part", "PART+": "next part", TAP: "tap tempo", "PART#": "part by value (CC 0-7) or by note (n..n+7)", "SND-": "previous sound", "SND+": "next sound", LATCH: "hold the notes", MUTE: "mute all", PUNCH: "punch-in effect while held", END: "end the song on the bar", DROP: "drop the drums while held" },
    grooves: "User grooves", groovesNote: "8 grooves of up to 16 steps, 6 drums each. Click a step: normal, hard, soft, off.",
    groove: "Groove {n}", steps: "Steps", div: "Step", sound: "Sound", clear: "Clear",
    help: "How it works", helpText: ["Connect: an FM-1 by USB (Chrome or Edge), the emulator in another tab, or the demo.", "Read from FM-1: the editor reads the set, the songs, the grooves and the pedal map.", "Edit here. Nothing changes on the FM-1 until you press Save to FM-1.", "Save to FM-1: only what changed is written, with the music stopped. Songs first, then the set.", "Download file keeps the set and the songs on your computer, to edit them offline or load them on another FM-1.", "Sounds (in each song): make or edit a sound while you hear it on the FM-1 or the emulator; Done leaves the FM-1 as it was, and Save to FM-1 stores the song with its sounds.", "Backup (tab): everything on the FM-1 in one file (sounds, samples and settings too), and restore it later to this or another FM-1."],
    lang: "ES",
  },
  es: {
    title: "Editor LIVEnPERF", tagline: "Arma tu set en vivo en el computador y guárdalo en el FM-1.",
    connect: "Conectar FM-1", emu: "Emulador", demo: "Demo", disconnect: "Desconectar",
    read: "Leer", send: "Guardar en el FM-1", sendN: "Guardar en el FM-1 ({n})", fillNeedsDrums: "FILL toca en la batería: primero enciende la batería.", delPartQ: "¿Borrar la parte {n}?",
    pedDup: "mismo código que otra acción", pedDupMsg: "{c} está en dos acciones: solo una va a actuar. Dale a cada acción su propio código.", saveFile: "Descargar archivo", openFile: "Abrir archivo",
    notConnected: "Sin conexión", connectedTo: "Conectado: {name}", fromFile: "Desde un archivo", demoNote: "Demo: un FM-1 simulado con un set de ejemplo. Nada sale de esta página.",
    noMidi: "Este navegador no tiene Web MIDI y no puede hablar con el FM-1. Usa Chrome o Edge en un computador, o Chrome en Android. Safari, iPhone y iPad no lo tienen. Igual puedes probar la Demo y trabajar con archivos.",
    denied: "Se rechazó el acceso MIDI. Permite MIDI (con SysEx) para este sitio en la configuración del navegador y vuelve a intentar.",
    yeiUnit: "Este equipo tiene la LIVEnPERF Yei Edition. Usa su propio editor: /yei/editor/ (el instalador de la Yei también puede devolverlo a LIVEnPERF).",
    noDevice: "Ningún FM-1 respondió. Revisa el cable USB, que el FM-1 esté encendido con LIVEnPERF y cierra otras apps que usen su puerto MIDI.",
    firmwareOld: "Este FM-1 tiene un firmware sin la puerta del editor (se necesita LIVEnPERF 0.5 o superior). Actualiza el firmware.",
    editorOld: "El FM-1 tiene un firmware más nuevo que este editor. Recarga la página para actualizar el editor.",
    playing: "El FM-1 está sonando. Detén la música y vuelve a guardar: escribir la memoria corta el sonido un instante.",
    showMode: "FM-1 en SHOW: ahí no se guarda nada. Sal de SHOW para guardar; tus cambios quedan aquí.",
    changedOnDevice: "El FM-1 cambió desde que el editor lo leyó (se guardó algo en él). Aceptar: sobrescribirlo con lo del editor. Cancelar: volver a leer el FM-1 (se pierden tus cambios sin guardar).",
    partial: "El guardado se detuvo: {why} Escrito: {done}. Sin escribir: {left}. El FM-1 queda coherente; presiona Guardar en el FM-1 de nuevo.",
    unreadable: "(ilegible)", fileMaps: "El archivo incluye un mapa de pedalera y uno de control remoto. Aceptar: usar los del archivo. Cancelar: conservar los de este FM-1 (las canciones, partes y grooves igual vienen del archivo).", setObj: "el set (orden, partes, grooves, pedalera y play)", badObjects: "Algunos bloques de memoria tienen un tamaño que este editor no conoce ({list}): quedan como están en el FM-1 y no se guardan. Actualiza el editor (recarga la página).",
    setTrimmed: "Este firmware (anterior a la 2.4) no acepta tres opciones, que quedaron fuera: STOP en una NOTE de 64 o más (vuelve a CC 80), KNOBS ABS del modo controlador y SAVING MANUAL.", rsTuning: "La afinación de batería de un banco se guarda en el equipo, no en el respaldo: en otro equipo su batería puede sonar sin afinar. Revísala.", objectUnknown: "El firmware de este equipo no tiene este ajuste. Actualiza el firmware para usarlo.",
    langTrimmed: "El idioma del equipo quedó fuera: este firmware (anterior a la 2.5) solo está en inglés.", kitsDown: "Este firmware (anterior a la 2.5) no tiene kits de batería de usuario. Estos ahora tocan el kit de fábrica del que se copió el suyo, sin sus cambios: {list}.", kitsGone: "Kits de batería de usuario que quedaron fuera: {n}.", kitsEmpty: "El respaldo no trae el kit de estos y este equipo no tiene ninguno en ese lugar: su batería toca el 808 hasta que elijas otro. {list}.", kitsFull: "Los 16 kits de batería de usuario de este equipo están ocupados y el archivo trae otro. No cambió nada: borra uno en el equipo y prueba de nuevo.", kitsReplQ: "Se reemplazan los kits de batería de usuario de {to}. Estos se pierden: {list}.", untunedList: "Afinación de batería que no pasó, su batería suena sin afinar: {list}.", oKits: "kits de batería de usuario", oTunes: "afinación de batería", kitEmptyOpt: "K{n} VACÍO",
    invalid: "El FM-1 rechazó los datos por inválidos. No se cambió nada en él. Por favor avísalo.",
    stale: "El FM-1 cambió mientras se leía. Vuelve a leer.", staleSend: "El FM-1 cambió mientras se guardaba (guardó algo o entró a SHOW). No se escribió nada más; revísalo y vuelve a guardar.", read_: "Falló la lectura: {d}", write: "Falló el guardado: {d}",
    popup: "El navegador bloqueó la pestaña del emulador. Permite ventanas emergentes para este sitio.", emuClosed: "Se cerró la pestaña del emulador.",
    emuWaiting: "En la pestaña del emulador, presiona Power on. El editor se conecta solo.",
    reading: "Leyendo...", sending: "Guardando...", readOk: "Leído: {songs} canciones, {set} en el set.", sendOk: "Guardado en tu FM-1.",
    nothingToSend: "No hay cambios.", fileOk: "Archivo cargado. Guardar en el FM-1 lo escribe ahí.", badFile: "No es un respaldo de LIVEnPERF, o está dañado.",
    unsaved: "Hay cambios sin guardar en el FM-1. ¿Salir igual?", confirmRead: "Leer reemplaza los cambios que no has guardado. ¿Continuar?",
    helpLabel: "Ayuda", helpClose: "Cerrar ayuda",
    tabSet: "Set y canciones", tabPedals: "Pedalera y play", tabGrooves: "Grooves", tabPatterns: "Patrones", tabAbout: "Ayuda",
    setlist: "Setlist", setEmpty: "El set está vacío. Agrega canciones desde la biblioteca.", library: "Biblioteca de canciones", slot: "Espacio",
    add: "Agregar al set", remove: "Quitar del set", up: "Subir", down: "Bajar", newSong: "Canción nueva", duplicate: "Duplicar en...", erase: "Borrar",
    eraseQ: "¿Borrar la canción {name}? También sale del set.", empty: "(vacío)", pickSlot: "Elige un espacio vacío", noEmpty: "No quedan espacios vacíos.",
    song: "Canción", name: "Nombre", bpm: "BPM", key: "Tono", scale: "Escala", sig: "Compás", swing: "Swing",
    selectSong: "Elige una canción del setlist o de la biblioteca.", sounds: "Sonidos", soundsNote: "Los sonidos se hacen en el FM-1 (SOUNDS). Aquí puedes renombrarlos. Una canción nueva parte con los sonidos de la canción elegida; si no hay ninguna, usa lo que el FM-1 esté tocando hasta que la guardes ahí.",
    kind: ["vacío", "sinte", "batería"], parts: "Partes", addPart: "Agregar parte", delPart: "Borrar", part: "Parte",
    track: "Pista {n}", drums: "Batería", silent: "en silencio", own: "la del sonido", arp: "Arp", noFx: "Sin FX", link: "Link", fill: "Fill", colour: "Color", auto: "auto",
    pedals: "Pedalera y canales MIDI", chPlay: "Canal PLAY (notas)", chPedal: "Canal PEDAL (este mapa)", chCtrl: "Canal CONTROL (el remoto)", chMulti: "MULTI: cada reproductor (3 sonidos + la batería) en su propio canal", same: "IGUAL que PLAY", sameCtrl: "IGUAL que CONTROL", chNoDev: "Conecta un equipo y aprieta Leer para ver y cambiar sus canales MIDI.", chOnDevice: "Los canales MIDI se ajustan en el FM-1 (GLO > MIDI): el firmware de este FM-1 es anterior a la página de canales del editor.", off: "OFF", pcOn: "Program Change elige la canción", action: "Acción", code: "El pedal manda",
    play: "Play", quant: "QUANT (partes y canciones cambian en)", countIn: "COUNT IN", output: "Salida", stereo: "STEREO", mono: "MONO",
    tipStar: "Márcalo con estrella (se guarda en este navegador).", tipStarOnly: "Mostrar solo los sonidos con estrella.", starsOnly: "Con estrella", viewCards: "Tarjetas", viewList: "Lista", tipCards: "Cambiar entre lista y tarjetas.",
    playTitle: "Tocar", playDemoMute: "Demo: sin sonido", playKeys: "Teclado de piano", playOctDn: "Octava abajo", playOctUp: "Octava arriba", playVel: "Velocidad", playKeysHelp: "Teclas del ordenador: A-L (blancas), W-P (negras), Z / X octava.", playNoBridge: "Para oírlo hace falta el emulador abierto (o conectarlo antes).", playOpen: "Abrir emulador", playHere: "Sonar en esta página", playFramePower: "Pulsa Power on en el emulador pequeño de abajo y toca.",

    pedHelp: { "SONG-": "canción anterior", "SONG+": "canción siguiente", "PART-": "parte anterior", "PART+": "parte siguiente", TAP: "tap tempo", "PART#": "parte por valor (CC 0-7) o por nota (n..n+7)", "SND-": "sonido anterior", "SND+": "sonido siguiente", LATCH: "mantener las notas", MUTE: "silenciar todo", PUNCH: "efecto punch-in mientras se pisa", END: "terminar la canción en el compás", DROP: "sacar la batería mientras se pisa" },
    grooves: "Grooves propios", groovesNote: "8 grooves de hasta 16 pasos, 6 tambores cada uno. Clic en un paso: normal, fuerte, suave, nada.",
    groove: "Groove {n}", steps: "Pasos", div: "Paso", sound: "Sonido", clear: "Limpiar",
    help: "Cómo funciona", helpText: ["Conecta: un FM-1 por USB (Chrome o Edge), el emulador en otra pestaña, o la demo.", "Leer del FM-1: el editor lee el set, las canciones, los grooves y la pedalera.", "Edita aquí. Nada cambia en el FM-1 hasta que presiones Guardar en el FM-1.", "Guardar en el FM-1: se escribe solo lo que cambió, con la música detenida. Primero las canciones, después el set.", "Descargar archivo deja el set y las canciones en tu computador, para editarlos sin conexión o cargarlos en otro FM-1.", "Sonidos (en cada canción): crea o edita un sonido mientras lo escuchas en el FM-1 o el emulador; Listo deja el FM-1 como estaba, y Guardar en el FM-1 escribe la canción con sus sonidos.", "Respaldo (pestaña): todo lo del FM-1 en un archivo (también sonidos, samples y ajustes), para restaurarlo después en este u otro FM-1."],
    lang: "EN",
  },
};

// the full backup (js/backup.js)
Object.assign(STR.en, {
  tabBackup: "Backup",
  emuRestarted: "The emulator started again (reloaded or reset): its memory may have changed. Read from it before you save.",
  rsPlaying: "The FM-1 is playing. Stop the music and restore again.", rsShow: "The FM-1 is in SHOW: nothing is saved there. Leave SHOW and restore again.",
  mvSave: "Download as a file (to share)", mvOpen: "Or open a file from someone...", mvSaved: "Saved. Whoever opens it here (this page, Backup tab) can send it to their unit: their faders, pedals and remote stay.",
  mvOpened: "{name} opened. Connect the unit and press Save to FM-1.",
  rsNoSlot: "Not on this unit (it has fewer sample or USER slots): {list}.",
  mvTitle: "Move to another unit",
  mvText: "Set it up on one unit, play it on another (an {fm1} and an SMK-37 take the same songs and sounds). 1: take everything from this unit. 2: disconnect, connect the other unit (this page stays open). 3: send it there. Its settings, calibration and, unless you say so, its pedal map, MIDI remote map and faders stay as they are.",
  mvTake: "1. Take everything from this FM-1", mvTaking: "Reading everything from the FM-1...",
  mvTaken: "Taken from the {from}. Now press Disconnect, connect the other unit and press Save to FM-1.",
  mvHave: "From the {from}, {at}: {n} songs, the setlist, parts, grooves, pattern bank, sounds; samples: {smp}.",
  mvSamples: "Also the samples (USR slots)", mvMaps: "Also the {from}'s pedal map, MIDI remote map, channels and faders",
  mvSend: "3. Send to this {to}", mvSendOther: "3. Send to the other unit", mvDiscard: "Discard",
  mvConnectOther: "2. Connect the other unit (Connect device above).", mvNext: "Sending replaces this unit's songs, setlist and sounds.",
  mvConfirm: "Replace the songs, setlist, parts, grooves, pattern bank and sounds of this {to} with the {from}'s?",
  mvMapsKept: "The {to}'s pedal map, MIDI remote map, channels and faders stay.", mvMapsFrom: "The {from}'s pedal map, MIDI remote map, channels and faders replace the {to}'s.",
  userOverQ: "{n} USER sounds (U{first}..U{last}) do not fit in this {to}: they will not be written, and songs or favorites that point at them will be silent.",
  userReused: "No empty place was free of songs: {list} had songs that still point at it, and now play this sound.",
  mvLost: "Not here: {list} (the {to} has no such slot, or it is shorter). Sounds that play them will be silent.",
  mvSending: "Sending to the {to}...", mvOk: "Done: the {to} has it ({list}).", mvLostDone: "Not copied: {list}.",
  bkTitle: "Full backup of the FM-1",
  bkText: "Saves everything on the FM-1 in one file on this computer: songs, setlist, parts, grooves, pedals and the remote's map, your sound presets and favourites, the FM6 bank, the SYN kits, the samples USR1-USR3 and the settings.",
  bkBtn: "Back up to a file", bkNeedsDevice: "Connect the FM-1 (or the emulator) first.",
  bkDirty: "The editor has changes not saved yet. The backup holds what the FM-1 has now. Back up anyway? (Cancel, then Save to FM-1, to include them.)",
  bkReading: "Reading everything from the FM-1...", bkOk: "Backup saved: {n} memory blocks, {kb} KB.",
  rsTitle: "Restore a backup to the FM-1",
  rsText: "Choose a backup file, tick what to restore and press Restore. What you tick replaces what the FM-1 has, empty slots included. The FM-1 checks every block before it keeps it. Stop the music and leave SHOW first.",
  rsChoose: "Choose a backup file", rsFile: "{name} · made {date} · {n} memory blocks", rsSetOnly: "This file has the set and the songs only (made with Save file).",
  gSongs: "Songs and setlist (parts, grooves, pedals, MIDI channels, the remote's map)",
  gSounds: "Sounds: user presets, FM6 bank, SYN kits, LIBRARY favourites", gSamples: "Samples USR1-USR3 (the slowest: can take minutes)",
  gProjects: "SLOOP projects A-D", gGlobal: "This unit's settings: CLICK, TUNE, DUCK, key velocity, MIDI LEARN, colours, theme (and, in a backup made before 2.3, the panel calibration)",
  rsGlobalNote: "A backup made on a 2.3 unit keeps this unit's panel calibration when the settings come back. With an older backup, leave the settings off when moving to another FM-1: its panel calibration belongs to each unit.",
  rsNone: "not in this file", rsEmpty: "empty", rsBtn: "Restore",
  rsConfirm: "Replace on the FM-1: {list}? This cannot be undone. If unsure, make a backup of the FM-1 first.",
  rsDirty: "The editor's changes not saved will be lost.", rsRunning: "Restoring... keep the FM-1 connected and stopped.",
  rsOk: "Restored: {list}.", rsSkipped: "Left as it was (this firmware does not have it): {list}.", rsFailed: "Refused by the FM-1 (left as it was): {list}.",
  rsSetSkipped: "The setlist was not written because a song bank was refused.",
  fileSongsNewer: "This file's songs come from firmware {fw} or later, and this unit has an older one: update the unit first, then open the file again.",
  rsSettingsNewer: "The unit's settings were not written: they come from firmware 1.4.2 or later (the knobs SELECT and PRESETS swapped), and this unit has an older one. Update it, then restore again.", gSongsNotSongs: "the pattern bank (not the songs nor the setlist)", rsSongsNewerQ: "The songs and the setlist (with the pedals, MIDI channels and the remote's map) will not be written: they come from firmware {fw} or later, and this unit has an older one.", rsBadSongs: "The songs and the setlist were not written: a song bank in the file has a length no firmware uses (the file is damaged or not from LIVEnPERF). The rest was restored.", rsSongsNewer: "The songs and the setlist were not written: they come from firmware {fw} or later, and this unit has an older one. Update the unit, then restore again.",
  rsStopped: "Restore stopped at {at}: {why} Restored before that: {done}.", rsNothing: "nothing",
  busyNow: "The music started or the FM-1 went into SHOW during the transfer. Stop it, leave SHOW and restore again.",
  fileFull: "This is a full backup: the editor opened its songs and set. To restore the sounds and samples too, use the Backup tab.",
  oSettings: "settings", oProject: "project {x}", oPresets: "user presets {n}", oFm6: "FM6 bank", oSyn: "SYN kits", oMidi: "MIDI LEARN", oTheme: "theme", oPat: "pattern bank", oFav: "LIBRARY favourites",
});
Object.assign(STR.es, {
  tabBackup: "Respaldo",
  emuRestarted: "El emulador se reinició (recarga o RESET): su memoria pudo cambiar. Léelo antes de guardar.",
  rsPlaying: "El FM-1 está sonando. Detén la música y restaura de nuevo.", rsShow: "El FM-1 está en SHOW: ahí no se guarda nada. Sal de SHOW y restaura de nuevo.",
  mvSave: "Descargar como archivo (para compartir)", mvOpen: "O abrir un archivo de alguien...", mvSaved: "Guardado. Quien lo abra aquí (esta página, pestaña Backup) puede enviarlo a su equipo: sus faders, pedalera y remoto se conservan.",
  mvOpened: "{name} abierto. Conecta el equipo y presiona Guardar en el FM-1.",
  rsNoSlot: "No están en este equipo (tiene menos espacios de sample o USER): {list}.",
  mvTitle: "Pasar a otro equipo",
  mvText: "Ármalo en un equipo y tócalo en otro (un {fm1} y un SMK-37 aceptan las mismas canciones y sonidos). 1: toma todo de este equipo. 2: desconéctalo y conecta el otro (esta página queda abierta). 3: envíalo ahí. Sus ajustes, calibración y, salvo que lo pidas, su mapa de pedalera, mapa del control remoto MIDI y faders no cambian.",
  mvTake: "1. Tomar todo de este FM-1", mvTaking: "Leyendo todo del FM-1...",
  mvTaken: "Tomado del {from}. Ahora presiona Desconectar, conecta el otro equipo y presiona Guardar en el FM-1.",
  mvHave: "Del {from}, {at}: {n} canciones, setlist, partes, grooves, banco de patrones, sonidos; samples: {smp}.",
  mvSamples: "También los samples (espacios USR)", mvMaps: "También el mapa de pedalera, mapa del remoto MIDI, canales y faders del {from}",
  mvSend: "3. Enviar a este {to}", mvSendOther: "3. Enviar al otro equipo", mvDiscard: "Descartar",
  mvConnectOther: "2. Conecta el otro equipo (Conectar equipo, arriba).", mvNext: "Enviar reemplaza las canciones, el setlist y los sonidos de este equipo.",
  mvConfirm: "¿Reemplazar las canciones, setlist, partes, grooves, banco de patrones y sonidos de este {to} con los del {from}?",
  mvMapsKept: "El mapa de pedalera, mapa del remoto MIDI, canales y faders del {to} se conservan.", mvMapsFrom: "El mapa de pedalera, mapa del remoto MIDI, canales y faders del {from} reemplazan los del {to}.",
  userOverQ: "{n} sonidos USER (U{first}..U{last}) no caben en este {to}: no se escribirán, y las canciones o favoritos que los usan quedarán en silencio.",
  userReused: "No quedó un lugar vacío sin canciones: {list} tenía canciones que aún lo usan, y ahora tocan este sonido.",
  mvLost: "No caben aquí: {list} (el {to} no tiene ese espacio, o es más corto). Los sonidos que los usan quedarán en silencio.",
  mvSending: "Enviando al {to}...", mvOk: "Listo: el {to} ya lo tiene ({list}).", mvLostDone: "No se copiaron: {list}.",
  bkTitle: "Respaldo completo del FM-1",
  bkText: "Guarda todo lo del FM-1 en un archivo en este computador: canciones, setlist, partes, grooves, pedalera y mapa del remoto, tus presets de sonido y favoritos, el banco FM6, los kits SYN, los samples USR1-USR3 y los ajustes.",
  bkBtn: "Respaldar a un archivo", bkNeedsDevice: "Conecta primero el FM-1 (o el emulador).",
  bkDirty: "El editor tiene cambios sin guardar. El respaldo guarda lo que el FM-1 tiene ahora. ¿Respaldar igual? (Cancela y luego Guardar en el FM-1 para incluirlos.)",
  bkReading: "Leyendo todo del FM-1...", bkOk: "Respaldo guardado: {n} bloques de memoria, {kb} KB.",
  rsTitle: "Restaurar un respaldo en el FM-1",
  rsText: "Elige un archivo de respaldo, marca lo que quieres restaurar y presiona Restaurar. Lo marcado reemplaza lo que tiene el FM-1, incluidos los espacios vacíos. El FM-1 revisa cada bloque antes de guardarlo. Detén la música y sal de SHOW antes.",
  rsChoose: "Elegir archivo de respaldo", rsFile: "{name} · hecho {date} · {n} bloques de memoria", rsSetOnly: "Este archivo tiene solo el set y las canciones (hecho con Descargar archivo).",
  gSongs: "Canciones y setlist (partes, grooves, pedalera, canales MIDI, mapa del remoto)",
  gSounds: "Sonidos: presets de usuario, banco FM6, kits SYN, favoritos de LIBRARY", gSamples: "Samples USR1-USR3 (lo más lento: puede tardar minutos)",
  gProjects: "Proyectos SLOOP A-D", gGlobal: "Ajustes de este equipo: CLICK, TUNE, DUCK, velocidad de teclas, MIDI LEARN, colores, tema (y, en un respaldo hecho antes de la 2.3, la calibración del panel)",
  rsGlobalNote: "Un respaldo hecho en un equipo 2.3 conserva la calibración del panel de este equipo al volver los ajustes. Con un respaldo anterior, deja los ajustes sin marcar al pasar a otro FM-1: su calibración del panel es de cada equipo.",
  rsNone: "no está en este archivo", rsEmpty: "vacío", rsBtn: "Restaurar",
  rsConfirm: "¿Reemplazar en el FM-1: {list}? No se puede deshacer. Si tienes dudas, respalda antes el FM-1.",
  rsDirty: "Se perderán los cambios del editor que no guardaste.", rsRunning: "Restaurando... mantén el FM-1 conectado y detenido.",
  rsOk: "Restaurado: {list}.", rsSkipped: "Quedó como estaba (este firmware no lo tiene): {list}.", rsFailed: "Rechazado por el FM-1 (quedó como estaba): {list}.",
  rsSetSkipped: "El setlist no se escribió porque se rechazó un banco de canciones.",
  fileSongsNewer: "Las canciones de este archivo vienen del firmware {fw} o posterior y este equipo tiene uno anterior: actualiza el equipo y vuelve a abrir el archivo.",
  rsSettingsNewer: "Los ajustes del equipo no se escribieron: vienen del firmware 1.4.2 o posterior (perillas SELECT y PRESETS intercambiadas) y este equipo tiene uno anterior. Actualízalo y vuelve a restaurar.", gSongsNotSongs: "el banco de patrones (no las canciones ni el setlist)", rsSongsNewerQ: "Las canciones y el setlist (con pedalera, canales MIDI y mapa del remoto) no se escribirán: vienen del firmware {fw} o posterior y este equipo tiene uno anterior.", rsBadSongs: "Las canciones y el setlist no se escribieron: un banco de canciones del archivo tiene un largo que ningún firmware usa (el archivo está dañado o no es de LIVEnPERF). Lo demás se restauró.", rsSongsNewer: "Las canciones y el setlist no se escribieron: vienen del firmware {fw} o posterior y este equipo tiene uno anterior. Actualiza el equipo y vuelve a restaurar.",
  rsStopped: "La restauración se detuvo en {at}: {why} Restaurado antes: {done}.", rsNothing: "nada",
  busyNow: "La música empezó o el FM-1 entró en SHOW durante la transferencia. Detenla, sal de SHOW y restaura de nuevo.",
  fileFull: "Este es un respaldo completo: el editor abrió sus canciones y su set. Para restaurar también sonidos y samples, usa la pestaña Respaldo.",
  oSettings: "ajustes", oProject: "proyecto {x}", oPresets: "presets de usuario {n}", oFm6: "banco FM6", oSyn: "kits SYN", oMidi: "MIDI LEARN", oTheme: "tema", oPat: "banco de patrones", oFav: "favoritos de LIBRARY",
});

// the sounds (js/sound.js)
Object.assign(STR.en, {
  soundsNoteOff: "A song has up to 7 sounds; its parts choose which sound each track plays. To make or edit a sound, connect the FM-1 or the emulator: you hear the sound on it while you edit.",
  soundNeedsDevice: "Connect the FM-1 or the emulator to make or edit sounds: they play on it while you edit.",
  newSound: "New sound", newDrums: "Drum kit", editSound: "Edit", deleteSound: "Delete sound",
  deleteSoundQ: "Delete sound {n}? {uses}. A track that plays it goes silent (its place stays empty).",
  usedBy: "used by {list}", notPlayed: "no track plays it when the song loads", soundsNote11: "A song has up to 16 sounds (7 of its own and 9 by reference); there are no parts: the sounds are picked on the unit (SOUNDS). Edit a sound and you hear it on the unit while you change it; Done puts the unit back as it was. Save to FM-1 writes the song with its sounds.", notUsed: "not used by any part", noSounds: "This song has no sounds yet.", freeSlots: "{n} free sound slot(s).",
  soundN: "Sound {n}", soundLive: "Playing on the FM-1, track {t}. Done puts that track back as it was. The FM-1 shows its red unsaved mark meanwhile: do not hold SAVE there, or this sound goes into the song loaded on it.", soundLoading: "Loading the sound on the FM-1...",
  engine: "Engine", preset: "Start from preset", playsOn: "Hear it on", revert: "Undo changes", done: "Done",
  soundShow: "The FM-1 is in SHOW: sounds are not edited there. Leave SHOW to edit sounds.",
  gEngine: "Engine", gEnv: "Envelope", gLfo: "LFO", gArp: "Arpeggiator", gVoice: "Voice", gSlicer: "Slicer", gFx: "Effects", gMix: "Level and pan", gKit: "Kit",
});
Object.assign(STR.es, {
  soundsNote: "Una canción tiene hasta 7 sonidos; sus partes eligen qué sonido toca cada pista. Al editar un sonido lo escuchas en el FM-1 mientras lo cambias; Listo deja el FM-1 como estaba. Guardar en el FM-1 escribe la canción con sus sonidos.",
  soundsNoteOff: "Una canción tiene hasta 7 sonidos; sus partes eligen qué sonido toca cada pista. Para crear o editar un sonido, conecta el FM-1 o el emulador: lo escuchas ahí mientras lo editas.",
  soundNeedsDevice: "Conecta el FM-1 o el emulador para crear o editar sonidos: suenan ahí mientras los editas.",
  newSound: "Sonido nuevo", newDrums: "Kit de batería", editSound: "Editar", deleteSound: "Borrar sonido",
  deleteSoundQ: "¿Borrar el sonido {n}? {uses}. La pista que lo toque queda en silencio (su lugar queda vacío).",
  usedBy: "lo usa {list}", notPlayed: "ninguna pista lo toca al cargar la canción", soundsNote11: "Una canción tiene hasta 16 sonidos (7 propios y 9 por referencia); no hay partes: los sonidos se eligen en el equipo (SOUNDS). Al editar un sonido lo escuchas en el equipo mientras lo cambias; Listo lo deja como estaba. Guardar en el FM-1 escribe la canción con sus sonidos.", notUsed: "ninguna parte lo usa", noSounds: "Esta canción todavía no tiene sonidos.", freeSlots: "{n} espacio(s) libre(s) para sonidos.",
  soundN: "Sonido {n}", soundLive: "Sonando en el FM-1, pista {t}. Listo deja esa pista como estaba. Mientras tanto el FM-1 muestra su marca roja de sin guardar: no mantengas SAVE ahí, o este sonido quedará en la canción cargada en el equipo.", soundLoading: "Cargando el sonido en el FM-1...",
  engine: "Motor", preset: "Partir de preset", playsOn: "Escucharlo en", revert: "Deshacer cambios", done: "Listo",
  soundShow: "El FM-1 está en SHOW: ahí no se editan sonidos. Sal de SHOW para editarlos.",
  gEngine: "Motor", gEnv: "Envolvente", gLfo: "LFO", gArp: "Arpegiador", gVoice: "Voz", gSlicer: "Slicer", gFx: "Efectos", gMix: "Nivel y paneo", gKit: "Kit",
});

// PAT (the arpeggiator's fixed notes)
Object.assign(STR.en, {
  patBank: "This sound plays the unit's bank pattern P{n}. The notes below are its own 16 and do not sound while it uses the bank's: change the pattern on the unit.",
  patTitle: "Pattern (ARP MODE PAT)", patOn: "MODE is PAT: the arpeggiator plays this pattern, a column a step of RATE ({r}), whatever key you press. OCT moves each pass up.",
  patOff: "A pattern plays only when the arpeggiator's MODE is PAT.", patUse: "Use the pattern",
  patLive: "", patEmpty: "", patNote: "Note", patAddNote: "Note",
  patOct: "Rows", patUp: "An octave up", patDown: "An octave down", patRest: "Rest", patTie: "Longer", patUndo: "Undo", patCancel: "Cancel",
  patCount: "{n}/{m} events · {s} steps", patRate: "a step = {r}", patLen: "Steps", patStepLen: "New note, steps",
  patPlay: "Listen", patStop: "Stop", patPlayTip: "Plays the pattern here with a plain sound, at the song's tempo and RATE. The unit plays it with the sound once the song is saved.",
  patRec: "Record", patRecTip: "Play the notes one after the other: each goes on the next step. Starts a new pattern (Cancel brings the old one back).",
  patRecOn: "Recording, step {n}.", patRecHelp: "Play a note on a MIDI keyboard, the piano below or the computer's keys (A W S E D F T G Y H U J K, Z/X octave). Space = rest, - = the last note one step longer, Backspace = undo.",
  patGridHelp: "Click a square: a note on that step (drag right to make it longer). Click its start again to take it out. One note per step. The keys on the left and the piano play a note.",
  patPianoRec: "Each note you play goes on the marked step, as long as \"New note, steps\".",
  patHear: "Hear this note", patTooMany: "The unit keeps up to 16 events (a note, a longer note's hold or a run of rests each count): join or take out a note.",
  patTooLong: "The pattern is 128 steps at most.", patOutside: "{n} note(s) outside these rows: move them with ▲ ▼.",
  patTooMany64: "That would make more than {n} events, the most a pattern holds (each note, a longer note's hold and each run of rests count one): join notes or take one out.",
  patFull: "Full: {n} of {n} events. Each note counts one, and so does each gap of rests (and the rest after the last note). To add more: put notes next to each other, make some longer instead of leaving a gap, or lower Steps so the pattern ends at its last note.",
  patFull64: "Full: {n} of {n} events, the most a pattern holds. Put notes next to each other or lower Steps to make room.",
  patInBank: "More than 16 events: kept in the unit's pattern bank as P{n} (the song keeps its first 16 too).",
  patShared: "{c} other sound(s) play P{n} too: a change here goes to a slot of its own.",
  patBankFull: "The unit's pattern bank has no free slot: clear a pattern there, or keep this one to 16 events.",
  patEmptyIt: "Clear", patSum: "{n} events · {s} steps", patNoBank: "Patterns need a unit with firmware 0.9 or later, read with Read: connect it and read first.",
  patRefSound: "Sounds 8-16 of a song play their preset's or USER sound's arpeggiator; a pattern goes on sounds 1-7.",
  patWhich: "Pattern", patNone: "— none —", patEmptySlot: "empty", patNew: "New pattern", patCopyMine: "A copy for this sound",
  patCopyTip: "Other sounds play this pattern too: make a copy that only this sound plays.", patAll: "All patterns...",
  patShared2: "{c} other sound(s) play {p} too: a change here changes it for them as well.",
  patNoneNote: "This sound plays no pattern. Pick one of the unit's patterns, or New pattern.",
  patsTitle: "Patterns (P01-{p})", patsNote: "The unit's arpeggiator patterns: up to {n} events and 128 steps each. A song's sound plays one when its arpeggiator MODE is PAT (pick it in the sound). Changes go to the unit with Save to FM-1.",
  patEditBtn: "Edit", copy: "Copy", patCopyTip2: "Copy to the first free slot.", patClearTip: "Clear this pattern.",
  patClearQ: "Clear {p}?", patClearUsedQ: "Clear {p}? {c} sound(s) play it: they will play no pattern.",
  patEditing: "Editing {p}", patUsedBy: "Played by: {u}.",
  midImport: "Import MIDI", midTip: "A .mid file: one of its tracks onto the grid, a note a step (the highest of a chord), from the bar of its first note. Replaces this pattern.",
  midFrom: "From {f}:", midTrack: "Track", midStep: "A step =", midNone: "That MIDI file has no notes.", midBad: "That is not a MIDI file this can read (.mid, ticks per beat).",
  midCut: "The MIDI part is {all} steps: only its first {s} fit ({n} events, 128 steps at most). A longer step (1/8) fits more.",
  junoTitle: "Juno patches (DCO)", junoOpen: "Open juno_patches.h", junoOpenTip: "The Jr-106 project's firmware/src/juno_patches.h, downloaded from its page: its patches become USER sounds on the DCO engine.",
  junoNote1: "Juno-106 and Juno-60 patches from the", junoNote2: "project (GPL-3.0): download its firmware/src/juno_patches.h and open it here. The editor reads it on this computer and makes the ones you tick into USER sounds on the DCO engine (KEYBOARD follow, PWM ENV and the VCA GATE have no match; LIVEnPERF does not include these patches).",
  junoNoDco: "This unit has no DCO engine: update its firmware first.", junoBad: "That file has no Juno patches (JUNO_PRESETS) this can read.",
  junoFrom: "{f}: {n} patches. {free} USER slots free.", junoWrite: "Make {n} USER sounds", junoFew: "Only {n} USER slots are free for {m} patches: make the first {n}?",
  junoOk: "{n} Juno patch(es) are USER sounds now ({first}-{last}), on the DCO engine.",
  arpOff: "MODE OFF: the arpeggiator does not play. Pick a mode to use it (PAT plays the pattern below).",
});
Object.assign(STR.es, {
  patBank: "Este sonido toca el patrón P{n} del banco del equipo. Las notas de abajo son sus 16 propias y no suenan mientras use el del banco: cambia el patrón en el equipo.",
  patTitle: "Patrón (ARP MODE PAT)", patOn: "MODE está en PAT: el arpegiador toca este patrón, una columna por paso de RATE ({r}), sin importar la tecla que toques. OCT sube cada vuelta.",
  patOff: "El patrón suena solo cuando el MODE del arpegiador es PAT.", patUse: "Usar el patrón",
  patLive: "", patEmpty: "", patNote: "Nota", patAddNote: "Nota",
  patOct: "Filas", patUp: "Una octava arriba", patDown: "Una octava abajo", patRest: "Silencio", patTie: "Alargar", patUndo: "Deshacer", patCancel: "Cancelar",
  patCount: "{n}/{m} eventos · {s} pasos", patRate: "un paso = {r}", patLen: "Pasos", patStepLen: "Nota nueva, pasos",
  patPlay: "Escuchar", patStop: "Detener", patPlayTip: "Toca el patrón aquí con un sonido simple, al tempo de la canción y a su RATE. El equipo lo toca con el sonido cuando se guarda la canción.",
  patRec: "Grabar", patRecTip: "Toca las notas una tras otra: cada una va en el paso siguiente. Empieza un patrón nuevo (Cancelar recupera el anterior).",
  patRecOn: "Grabando, paso {n}.", patRecHelp: "Toca una nota en un teclado MIDI, en el piano de abajo o en el teclado del computador (A W S E D F T G Y H U J K, Z/X octava). Espacio = silencio, - = la última nota un paso más larga, Retroceso = deshacer.",
  patGridHelp: "Haz clic en un cuadro: una nota en ese paso (arrastra a la derecha para alargarla). Clic otra vez en su inicio la quita. Una nota por paso. Las teclas de la izquierda y el piano tocan la nota.",
  patPianoRec: "Cada nota que tocas va en el paso marcado, tan larga como \"Nota nueva, pasos\".",
  patHear: "Escuchar esta nota", patTooMany: "El equipo guarda hasta 16 eventos (cada nota, la prolongación de una nota larga o una tanda de silencios cuenta uno): junta o quita una nota.",
  patTooLong: "El patrón tiene como máximo 128 pasos.", patOutside: "{n} nota(s) fuera de estas filas: muévete con ▲ ▼.",
  patTooMany64: "Quedaría con más de {n} eventos, el máximo de un patrón (cada nota, la prolongación de una nota larga y cada tanda de silencios cuenta uno): junta notas o quita una.",
  patFull: "Lleno: {n} de {n} eventos. Cada nota cuenta uno, y también cada espacio de silencios (y el silencio después de la última nota). Para agregar más: pon notas seguidas, alarga algunas en vez de dejar un espacio, o baja Pasos para que el patrón termine en su última nota.",
  patFull64: "Lleno: {n} de {n} eventos, el máximo de un patrón. Pon notas seguidas o baja Pasos para hacer espacio.",
  patInBank: "Más de 16 eventos: se guarda en el banco de patrones del equipo como P{n} (la canción guarda también los primeros 16).",
  patShared: "{c} sonido(s) más tocan P{n}: un cambio aquí va a un espacio propio.",
  patBankFull: "El banco de patrones del equipo no tiene espacio libre: borra un patrón ahí, o deja este en 16 eventos.",
  patEmptyIt: "Vaciar", patSum: "{n} eventos · {s} pasos", patNoBank: "Los patrones necesitan un equipo con firmware 0.9 o superior, leído con Leer: conéctalo y lee primero.",
  patRefSound: "Los sonidos 8-16 de una canción tocan el arpegiador de su preset o sonido USER; un patrón va en los sonidos 1-7.",
  patWhich: "Patrón", patNone: "— ninguno —", patEmptySlot: "vacío", patNew: "Patrón nuevo", patCopyMine: "Una copia para este sonido",
  patCopyTip: "Otros sonidos tocan este patrón: haz una copia que toque solo este sonido.", patAll: "Todos los patrones...",
  patShared2: "{c} sonido(s) más tocan {p}: un cambio aquí también les cambia a ellos.",
  patNoneNote: "Este sonido no toca ningún patrón. Elige uno de los patrones del equipo, o Patrón nuevo.",
  patsTitle: "Patrones (P01-{p})", patsNote: "Los patrones del arpegiador del equipo: hasta {n} eventos y 128 pasos cada uno. Un sonido de canción toca uno cuando el MODE de su arpegiador es PAT (se elige en el sonido). Los cambios van al equipo con Guardar en el FM-1.",
  patEditBtn: "Editar", copy: "Copiar", patCopyTip2: "Copiar al primer espacio libre.", patClearTip: "Vaciar este patrón.",
  patClearQ: "¿Vaciar {p}?", patClearUsedQ: "¿Vaciar {p}? {c} sonido(s) lo tocan: quedarán sin patrón.",
  patEditing: "Editando {p}", patUsedBy: "Lo tocan: {u}.",
  midImport: "Importar MIDI", midTip: "Un archivo .mid: una de sus pistas a la grilla, una nota por paso (la más aguda de un acorde), desde el compás de su primera nota. Reemplaza este patrón.",
  midFrom: "De {f}:", midTrack: "Pista", midStep: "Un paso =", midNone: "Ese archivo MIDI no tiene notas.", midBad: "Ese no es un archivo MIDI que se pueda leer (.mid, pulsos por negra).",
  midCut: "La parte MIDI tiene {all} pasos: solo caben los primeros {s} (máximo {n} eventos y 128 pasos). Con un paso más largo (1/8) cabe más.",
  junoTitle: "Parches Juno (DCO)", junoOpen: "Abrir juno_patches.h", junoOpenTip: "El firmware/src/juno_patches.h del proyecto Jr-106, bajado de su página: sus parches pasan a ser sonidos USER con el motor DCO.",
  junoNote1: "Parches de Juno-106 y Juno-60 del proyecto", junoNote2: "(GPL-3.0): baja su firmware/src/juno_patches.h y ábrelo aquí. El editor lo lee en este computador y convierte los que marques en sonidos USER con el motor DCO (el seguimiento de teclado, PWM ENV y el GATE del VCA no tienen equivalente; LIVEnPERF no incluye estos parches).",
  junoNoDco: "Este equipo no tiene el motor DCO: actualiza su firmware primero.", junoBad: "Ese archivo no tiene parches Juno (JUNO_PRESETS) que se puedan leer.",
  junoFrom: "{f}: {n} parches. {free} espacios USER libres.", junoWrite: "Crear {n} sonidos USER", junoFew: "Solo hay {n} espacios USER libres para {m} parches: ¿crear los primeros {n}?",
  junoOk: "{n} parche(s) Juno ya son sonidos USER ({first}-{last}), con el motor DCO.",
  arpOff: "MODE OFF: el arpegiador no toca. Elige un modo para usarlo (PAT toca el patrón de abajo).",
});

// the SMK-37's faders (setlist object V5)
Object.assign(STR.en, {
  fadTitle: "Faders (SMK-37)", fadNote: "The 4 faders, in 2 banks (FADER BANK switches them): what each position moves, for every song. A fader does nothing after a song, sound or bank change until it crosses its value (pickup).",
  fadPos: "Fader", fadDest: "Moves", fadTrack: "Applies to", fadArg: "Number", fadFactory: "factory", fadReset: "Factory",
  fadParam: "Sound parameter", fadCc: "MIDI CC", fadSel: "Chosen sound", fadDrums: "Drums",
});
Object.assign(STR.es, {
  fadTitle: "Faders (SMK-37)", fadNote: "Los 4 faders, en 2 bancos (FADER BANK los cambia): qué mueve cada posición, para todas las canciones. Tras cambiar de canción, sonido o banco, un fader no actúa hasta cruzar su valor (pickup).",
  fadPos: "Fader", fadDest: "Mueve", fadTrack: "Aplica a", fadArg: "Número", fadFactory: "fábrica", fadReset: "Fábrica",
  fadParam: "Parámetro del sonido", fadCc: "MIDI CC", fadSel: "Sonido elegido", fadDrums: "Batería",
});

// the sound's AFTERTOUCH (P_AT, 0.6): the SMK-37's pad pressure
Object.assign(STR.en, { gAt: "Pad pressure (aftertouch)", atSens: "Sensitivity", atDest: "Moves", atAmt: "Amount" });
Object.assign(STR.es, { gAt: "Presión de los pads (aftertouch)", atSens: "Sensibilidad", atDest: "Mueve", atAmt: "Cantidad" });

// sounds to share (.lnpsound) and the unit's USER presets
Object.assign(STR.en, {
  tabUsers: "User sounds", usersTitle: "User sounds", usersTitleN: "User sounds (USER 1-{n})", usersLoading: "Reading the user sounds...",
  usersNote: "The sounds saved on the unit as USER (SAVE > USER). Export one or several to share them as a .lnpsound file; Import puts a file's sounds in free USER slots.",
  usersNeedsDevice: "Connect the FM-1 or the emulator to see its user sounds.", usersNone: "No user sounds yet.", usersFree: "{n} free USER slot(s).",
  exportSound: "Export", exportSoundT: "Save this sound as a .lnpsound file, to share it", exportSel: "Export selected ({n})",
  importSound: "Import sound", reload: "Read again",
  toUser: "Save as USER", toUserT: "Save this sound in a free USER slot of the unit",
  mixOnlyNote: "The song keeps only this sound's level and pan (and its arp in MODE PAT); the rest comes from its preset. Shape it here and press Done: to keep the changes, it is saved as a USER sound that the song then plays.",
  mixOnlyUser: "The song keeps only this sound's level and pan (and its arp in MODE PAT); the rest comes from {u} as it is now.",
  mixOnlyQ: "The song keeps only the level and pan of this sound: the other changes would be lost.\n\nOK: save it as a USER sound and have the song play it.\nCancel: keep only the level and pan.",
    toUserName: "Name of the sound in USER {n} (up to 12 characters):", toUserOk: "Saved as USER {n}: {name}.",
  toUserQ: "Write {n} sound(s) to USER {list}?", importUserOk: "{n} sound(s) saved as USER.", userFull: "Every USER slot is used: delete one first.",
  deleteUser: "Delete user sound", deleteUserQ: "Delete USER {n} ({name}) from the unit?", deleteUserOk: "USER {n} deleted.",
  exportOk: "Exported {n} sound(s).", exportNeeds: "Exported {n} sound(s). They use {list} of this unit: that does not travel in the file.",
  importMixLost: "{n} sound(s) could not be saved as USER sounds (no free place, or no unit connected): a 1.4.1 song keeps only the preset, the level and the pan, so they will come back as the engine's preset 1. Connect the unit and free a USER place, then import again.",
  importSongOk: "{n} sound(s) added to this song: Edit to hear them, Save to FM-1 to keep them.",
  importNeeds: "The file says the sound uses {list} of the unit it came from: here it plays whatever this unit has there.",
  importMayNeed: "A sound that uses a sample, a drum kit or a FM6 voice plays what this unit has in that place.",
  importDrumsHas: "{name}: this song already has drums.", importFull: "{n} sound(s) did not fit: no free slot.", importNoDrumsUser: "Drum sounds cannot be USER sounds: they were left out.",
  soundNoVint: "{name}: VINTAGE {v} left out, this firmware does not have it.", vintLeft: "Without their VINTAGE, which this firmware does not have: {list}. The file keeps it.", soundBad: "{name}: damaged, left out.", soundNoEngine: "{name}: this firmware has no {engine} engine, left out.", soundNewerParams: "{name}: made with a newer firmware; parameters this one lacks were left out.", soundNewerEngine: "{name}: made with firmware 2.6 or later. Here it plays on {engine} without the newer settings, so it may sound different.",
  soundPressure: "Pad pressure comes from an SMK-37: kept, but the {fm1} does not use it.",
  badSound: "This file is not a LIVEnPERF sound.", soundNewer: "This sound file is from a newer editor: reload the page to update it.",
});
Object.assign(STR.es, {
  tabUsers: "Sonidos USER", usersTitle: "Sonidos de usuario", usersTitleN: "Sonidos de usuario (USER 1-{n})", usersLoading: "Leyendo los sonidos de usuario...",
  usersNote: "Los sonidos guardados en el equipo como USER (SAVE > USER). Exporta uno o varios para compartirlos como archivo .lnpsound; Importar pone los sonidos de un archivo en espacios USER libres.",
  usersNeedsDevice: "Conecta el FM-1 o el emulador para ver sus sonidos de usuario.", usersNone: "Todavía no hay sonidos de usuario.", usersFree: "{n} espacio(s) USER libre(s).",
  exportSound: "Exportar", exportSoundT: "Guardar este sonido como archivo .lnpsound, para compartirlo", exportSel: "Exportar selección ({n})",
  importSound: "Importar sonido", reload: "Leer de nuevo",
  toUser: "Guardar como USER", toUserT: "Guardar este sonido en un espacio USER libre del equipo",
  mixOnlyNote: "La canción guarda solo el nivel y el paneo de este sonido (y su arpegio en MODE PAT); el resto viene de su preset. Dale forma aquí y presiona Listo: para conservar los cambios se guarda como sonido USER, y la canción toca ese.",
  mixOnlyUser: "La canción guarda solo el nivel y el paneo de este sonido (y su arpegio en MODE PAT); el resto viene de {u} tal como está.",
  mixOnlyQ: "La canción guarda solo el nivel y el paneo de este sonido: los demás cambios se perderían.\n\nAceptar: guardarlo como sonido USER y que la canción toque ese.\nCancelar: conservar solo el nivel y el paneo.",
    toUserName: "Nombre del sonido en USER {n} (hasta 12 caracteres):", toUserOk: "Guardado como USER {n}: {name}.",
  toUserQ: "¿Escribir {n} sonido(s) en USER {list}?", importUserOk: "{n} sonido(s) guardado(s) como USER.", userFull: "Todos los espacios USER están ocupados: borra uno primero.",
  deleteUser: "Borrar sonido de usuario", deleteUserQ: "¿Borrar USER {n} ({name}) del equipo?", deleteUserOk: "USER {n} borrado.",
  exportOk: "{n} sonido(s) exportado(s).", exportNeeds: "{n} sonido(s) exportado(s). Usan {list} de este equipo: eso no viaja en el archivo.",
  importMixLost: "{n} sonido(s) no se pudieron guardar como sonidos USER (sin lugar libre, o sin equipo conectado): una canción 1.4.1 guarda solo el preset, el nivel y el paneo, así que volverán como el preset 1 del motor. Conecta el equipo, libera un lugar USER y vuelve a importar.",
  importSongOk: "{n} sonido(s) agregado(s) a esta canción: Editar para oírlos, Guardar en el FM-1 para conservarlos.",
  importNeeds: "El archivo indica que el sonido usa {list} del equipo de origen: aquí suena lo que este equipo tenga en ese lugar.",
  importMayNeed: "Un sonido que usa un sample, un kit de batería o una voz FM6 suena con lo que este equipo tenga en ese lugar.",
  importDrumsHas: "{name}: esta canción ya tiene batería.", importFull: "{n} sonido(s) no cupieron: no hay espacio libre.", importNoDrumsUser: "Los sonidos de batería no pueden ser USER: se omitieron.",
  soundNoVint: "{name}: quedó sin su VINTAGE {v}, este firmware no lo tiene.", vintLeft: "Quedaron sin su VINTAGE, que este firmware no tiene: {list}. El archivo lo conserva.", soundBad: "{name}: dañado, se omitió.", soundNoEngine: "{name}: este firmware no tiene el motor {engine}, se omitió.", soundNewerParams: "{name}: hecho con un firmware más nuevo; se omitieron parámetros que este no tiene.", soundNewerEngine: "{name}: hecho con el firmware 2.6 o posterior. Aquí suena en {engine} sin los ajustes nuevos, así que puede sonar distinto.",
  soundPressure: "La presión de pads viene de un SMK-37: se conserva, pero el {fm1} no la usa.",
  badSound: "Este archivo no es un sonido de LIVEnPERF.", soundNewer: "Este archivo de sonido es de un editor más nuevo: recarga la página para actualizarlo.",
});

// the library: samples (USR), the FM6 bank, what travels with a sound
Object.assign(STR.en, {
  tabUsers: "Library", exportNeeds: "They use {list} of this unit, which stays here.", exportTook: "With them: {list}.", theirs: "their samples and FM6 voices",
  attachQ: "This sound uses {list} of this unit. Put it in the file too, so whoever gets it hears the same?",
  attachNoDevice: "{from} came with the file: connect the unit to place it.", attachBad: "{from} in the file is damaged: left out.",
  emptySlot: "(empty)", attachSkipped: "{from} was not placed: the sound plays what this unit has there.", attachToF1: "{from} was not placed: the sound plays the unit's F1 instead.",
  attachSampleQ: "The sound brings its sample {name} (it was {from}). Which USR slot does it go to?\n{list}\n\nSlot number (cancel: leave it out):",
  attachFm6Q: "The sound brings its FM6 voice {name} (it was {from}). Which bank slot (B1-B27) does it go to?\n{list}\n\nSlot number (cancel: leave it out):",
  attachReplace: "{slot} is used. Replace it with {name}?", attachPlaced: "{name} placed in {to}.",
  exTitle: "Example samples", exNote: "The recordings that used to come inside the firmware (piano, bass, vibes...). The factory sounds that use them find them by name in any USR slot. Only empty slots are used: to replace one of your samples, delete it above first.",
  exLoading: "Reading the list of example samples...", exNone: "No example samples for this version yet.", exThere: "on USR{k}", exNoSlot: "no free slot it fits",
  exInstall: "Install selected ({n})", exFree: "Delete a sample above to make room.", exQ: "Write these example samples: {list}?", exOk: "Example samples installed: {n}.", exBadFile: "{name} could not be downloaded whole ({why}); nothing was written for it. Try again later.",
  exCheck: "Written, but the unit does not show: {list}. Press Read again; if it stays, install them again.", tipExPick: "Install this example sample in a free USR slot.",
  tipExInstall: "Write the ticked example samples into the free USR slots shown (never over one of your samples).",
  smpTitle: "Samples (USR)", smpNote: "Your own samples, played by SAMPLE, GRAIN, SLICE and the drum kits USR. WAV or AIFF (or any file the browser plays): made mono at 22,050 Hz, normalised and with the silence cut; up to {s} s a slot ({n} slot(s)). Factory samples are never touched.",
  smpLoop: "Loop while the key is held (else one shot)", smpUpload: "Upload audio", smpReplace: "Replace", smpErase: "Erase sample",
  smpSendQ: "Send {name} ({s} s) to USR{k}?", smpReplaceQ: "USR{k} has {old}. Replace it with {name} ({s} s)? Sounds that play USR{k} will play the new one.",
  smpUsr3: "(USR3: up to {s} s.)", attachTooBig: "{name} is longer than {to} takes: not sent. Pick another slot.",
  smpCut: "It is longer than a slot: only the first {s} s go.", smpSent: "USR{k}: {s} s sent.", smpBadFile: "{name}: this audio file could not be read.",
  smpEraseQ: "Erase USR{k} ({name}) from the unit? Sounds that play it go silent.", smpErased: "USR{k} erased.",
  fm6Title: "FM6 bank (B1-B27)", fm6Import: "Load voices from a .syx", fm6ExportBank: "Export bank (.syx)",
  fm6Note: "A voice alone is not a sound you can pick: a sound on FM6 chooses it with PTCH. Each row below says which sounds play that voice.",
  fm6Empty: "The bank is empty.", fm6Free: "{n} free slot(s).", fm6Clear: "Clear slot", fm6ClearQ: "Clear B{k}? Sounds that play it will play the init voice.", fm6Cleared: "B{k} cleared.",
  fm6NoVoice: "{name}: no DX7 / FM6 voice found.", fm6Full: "The bank is full: clear a slot, or import a bank to replace it.",
  fm6WholeQ: "The file has {n} voices. OK: replace the bank with the first {m} (B1 onwards). Cancel: only into free slots.",
  fm6FreeQ: "Write {n} voice(s) to {list}?", fm6Sent: "{n} FM6 voice(s) written.",
  fm6ExBtn: "Load LIVEnPERF voices", tipFm6Ex: "LIVEnPERF's own FM6 voices (27): pick the ones you want for the free B slots", fm6ExName: "LIVEnPERF voices", fm6ExNote: "Ticked: the ones that fit the {n} free B slot(s), in order. A voice already in the bank is never replaced unless you choose its slot. Hear one before writing.", fm6ExNone: "The LIVEnPERF voices could not be downloaded. Check the connection and try again.",
    fm6FromFile: "{name}: {n} voice(s) to load into B1-B27", fm6PickNote: "Tick the voices you want: each becomes a USER sound, ready to play, and its voice goes to the next free place of the FM6 bank (change it in its list). Press Hear to play one on the unit's track before writing it; play the keys to hear it.",
  fm6BadSum: "{n} message(s) with a wrong checksum: read anyway.", fm6Short: "{n} message(s) cut short: their whole voices read.", fm6Dirty: "{n} message(s) with stray bytes: read whole.",
  fm6Skipped: "Not DX7 6-operator voices, left out: {list}.", fm6Alg: "ALG {a}", fm6Over: "replaces it", tipFm6To: "The bank slot this voice goes to.",
  fm6HearBtn: "Hear", fm6Hearing: "playing", tipFm6Hear: "Play this voice on the unit's track (FM6) without writing it. Done or Discard gives the track back.",
  fm6HearOn: "Hear on", tipFm6Track: "The track the voices play on while you choose.", fm6StopHear: "Stop (give the track back)",
  fm6Hear: "{name} on track {t}: play the keys.", fm6NoEngine: "This unit has no FM6 engine.", fm6TickFit: "Tick as many as fit", fm6TickAll: "Tick all", tipFm6TickFit: "Tick voices in order, one per free slot", tipFm6TickAll: "Tick every voice (up to 27): the free slots first, then B1 onwards (those replace what is there; asked before writing)", fm6NoFree: "The bank has no free slot: Tick all, or tick a voice and choose its slot (it replaces what is there), or clear slots in the FM6 bank above.", fm6Untick: "Untick all", fm6UsedBy: "(used by {n} sound(s): {list})", fm6MkUser: "Make each voice a USER sound, ready to play", fm6MakesUsers: "Each one becomes a USER sound, ready to play (Library > USER sounds).", fm6FewUsers: "Only {n} free USER place(s): the first {n} of the {m} become USER sounds; the rest only go to the bank.", fm6UsersOk: "Voices written in the FM6 bank ({b1}-{b2}) and {n} USER sound(s) made that play them: {first}-{last} (Library > USER sounds).", fm6FreeB: "Nothing else plays the voice B{k} {name}. Clear it from the FM6 bank too?", fm6ClearBtn: "Clear",
  fm6WriteBtn: "Write {n} to the bank", fm6WholeBtn: "Replace the bank with these {m}", tipFm6Whole: "B1 onwards, in the file's order; the slots after them stay.",
  fm6PickSome: "Tick at least one voice.", fm6Twice: "Two voices go to B{k}: change one.",
  fm6WriteQ: "Write {n} voice(s): {list}?", fm6Replaces: "This replaces: {list}.", fm6WholeQ2: "Replace B1-B{m} with the file's first {m} voices?",
});
Object.assign(STR.es, {
  tabUsers: "Biblioteca", exportNeeds: "Usan {list} de este equipo, que se queda aquí.", exportTook: "Van con ellos: {list}.", theirs: "sus samples y voces FM6",
  attachQ: "Este sonido usa {list} de este equipo. ¿Lo incluyo en el archivo, para que quien lo reciba escuche lo mismo?",
  attachNoDevice: "{from} vino con el archivo: conecta el equipo para ubicarlo.", attachBad: "{from} está dañado en el archivo: se omitió.",
  emptySlot: "(vacío)", attachSkipped: "{from} no se ubicó: el sonido toca lo que este equipo tenga ahí.", attachToF1: "{from} no se ubicó: el sonido toca la F1 del equipo en su lugar.",
  attachSampleQ: "El sonido trae su sample {name} (era {from}). ¿En qué espacio USR va?\n{list}\n\nNúmero de espacio (cancelar: omitirlo):",
  attachFm6Q: "El sonido trae su voz FM6 {name} (era {from}). ¿En qué espacio del banco (B1-B27) va?\n{list}\n\nNúmero de espacio (cancelar: omitirlo):",
  attachReplace: "{slot} está ocupado. ¿Reemplazarlo por {name}?", attachPlaced: "{name} quedó en {to}.",
  exTitle: "Samples de ejemplo", exNote: "Las grabaciones que antes venían dentro del firmware (piano, bajo, vibráfono...). Los sonidos de fábrica que las usan las encuentran por nombre en cualquier espacio USR. Solo se usan espacios vacíos: para reemplazar uno de tus samples, bórralo antes arriba.",
  exLoading: "Leyendo la lista de samples de ejemplo...", exNone: "Todavía no hay samples de ejemplo para esta versión.", exThere: "en USR{k}", exNoSlot: "no hay espacio libre donde quepa",
  exInstall: "Instalar los elegidos ({n})", exFree: "Borra un sample arriba para hacer espacio.", exQ: "¿Escribir estos samples de ejemplo: {list}?", exOk: "Samples de ejemplo instalados: {n}.", exBadFile: "{name} no se pudo descargar completo ({why}); no se escribió nada para él. Inténtalo más tarde.",
  exCheck: "Se escribieron, pero el equipo no muestra: {list}. Aprieta Leer de nuevo; si sigue igual, instálalos otra vez.", tipExPick: "Instalar este sample de ejemplo en un espacio USR libre.",
  tipExInstall: "Escribe los samples de ejemplo marcados en los espacios USR libres indicados (nunca sobre uno de tus samples).",
  smpTitle: "Samples (USR)", smpNote: "Tus propios samples, los tocan SAMPLE, GRAIN, SLICE y los kits de batería USR. WAV o AIFF (o cualquier audio que el navegador reproduzca): se pasan a mono a 22.050 Hz, se normalizan y se corta el silencio; hasta {s} s por espacio ({n} espacio(s)). Los samples de fábrica no se tocan.",
  smpLoop: "Repetir mientras se mantiene la tecla (si no, una vez)", smpUpload: "Subir audio", smpReplace: "Reemplazar", smpErase: "Borrar sample",
  smpSendQ: "¿Enviar {name} ({s} s) a USR{k}?", smpReplaceQ: "USR{k} tiene {old}. ¿Reemplazarlo por {name} ({s} s)? Los sonidos que tocan USR{k} tocarán el nuevo.",
  smpUsr3: "(USR3: hasta {s} s.)", attachTooBig: "{name} es más largo de lo que cabe en {to}: no se envió. Elige otro espacio.",
  smpCut: "Es más largo que un espacio: solo van los primeros {s} s.", smpSent: "USR{k}: {s} s enviados.", smpBadFile: "{name}: no se pudo leer este audio.",
  smpEraseQ: "¿Borrar USR{k} ({name}) del equipo? Los sonidos que lo tocan quedan en silencio.", smpErased: "USR{k} borrado.",
  fm6Title: "Banco FM6 (B1-B27)", fm6Import: "Cargar voces de un .syx", fm6ExportBank: "Exportar banco (.syx)",
  fm6Note: "Una voz sola no es un sonido que puedas elegir: un sonido en FM6 la elige con PTCH. Cada fila dice qué sonidos tocan esa voz.",
  fm6Empty: "El banco está vacío.", fm6Free: "{n} espacio(s) libre(s).", fm6Clear: "Vaciar espacio", fm6ClearQ: "¿Vaciar B{k}? Los sonidos que lo tocan tocarán la voz inicial.", fm6Cleared: "B{k} vaciado.",
  fm6NoVoice: "{name}: no tiene voces DX7 / FM6.", fm6Full: "El banco está lleno: vacía un espacio o importa un banco para reemplazarlo.",
  fm6WholeQ: "El archivo trae {n} voces. Aceptar: reemplazar el banco con las primeras {m} (desde B1). Cancelar: solo en espacios libres.",
  fm6FreeQ: "¿Escribir {n} voz/voces en {list}?", fm6Sent: "{n} voz/voces FM6 escritas.",
  fm6ExBtn: "Cargar voces LIVEnPERF", tipFm6Ex: "Las voces FM6 propias de LIVEnPERF (27): elige las que quieras para los espacios B libres", fm6ExName: "Voces LIVEnPERF", fm6ExNote: "Marcadas: las que caben en los {n} espacio(s) B libres, en orden. Una voz que ya está en el banco nunca se reemplaza, salvo que elijas su espacio. Escucha una antes de escribir.", fm6ExNone: "No se pudieron descargar las voces LIVEnPERF. Revisa la conexión e inténtalo de nuevo.",
    fm6FromFile: "{name}: {n} voz/voces para cargar en B1-B27", fm6PickNote: "Marca las voces que quieras: cada una queda como sonido USER, listo para tocar, y su voz va al siguiente espacio libre del banco FM6 (cámbialo en su lista). Aprieta Escuchar para tocar una en la pista del equipo antes de escribirla; toca las teclas para oírla.",
  fm6BadSum: "{n} mensaje(s) con checksum incorrecto: leídos igual.", fm6Short: "{n} mensaje(s) cortados: se leyeron sus voces completas.", fm6Dirty: "{n} mensaje(s) con bytes sueltos: leídos completos.",
  fm6Skipped: "No son voces DX7 de 6 operadores, quedan fuera: {list}.", fm6Alg: "ALG {a}", fm6Over: "lo reemplaza", tipFm6To: "El espacio del banco al que va esta voz.",
  fm6HearBtn: "Escuchar", fm6Hearing: "sonando", tipFm6Hear: "Toca esta voz en la pista del equipo (FM6) sin escribirla. Al terminar o descartar se devuelve la pista.",
  fm6HearOn: "Escuchar en", tipFm6Track: "La pista donde suenan las voces mientras eliges.", fm6StopHear: "Detener (devolver la pista)",
  fm6Hear: "{name} en la pista {t}: toca las teclas.", fm6NoEngine: "Este equipo no tiene el motor FM6.", fm6TickFit: "Marcar las que caben", fm6TickAll: "Marcar todas", tipFm6TickFit: "Marca voces en orden, una por espacio libre", tipFm6TickAll: "Marca todas las voces (hasta 27): primero los espacios libres, luego desde B1 (esas reemplazan lo que hay; se pregunta antes de escribir)", fm6NoFree: "El banco no tiene espacios libres: usa Marcar todas, o marca una voz y elige su espacio (reemplaza lo que hay), o borra espacios en el banco FM6 de arriba.", fm6Untick: "Desmarcar todas", fm6UsedBy: "(la usan {n} sonido(s): {list})", fm6MkUser: "Dejar cada voz como sonido USER, listo para tocar", fm6MakesUsers: "Cada una queda como sonido USER, listo para tocar (Library > USER sounds).", fm6FewUsers: "Solo hay {n} lugar(es) USER libres: las primeras {n} de las {m} quedan como sonidos USER; el resto solo va al banco.", fm6UsersOk: "Voces escritas en el banco FM6 ({b1}-{b2}) y {n} sonido(s) USER creados que las tocan: {first}-{last} (Library > USER sounds).", fm6FreeB: "Ningún otro sonido toca la voz B{k} {name}. ¿La borro también del banco FM6?", fm6ClearBtn: "Borrar",
  fm6WriteBtn: "Escribir {n} en el banco", fm6WholeBtn: "Reemplazar el banco con estas {m}", tipFm6Whole: "Desde B1, en el orden del archivo; los espacios siguientes quedan.",
  fm6PickSome: "Marca al menos una voz.", fm6Twice: "Dos voces van a B{k}: cambia una.",
  fm6WriteQ: "¿Escribir {n} voz/voces: {list}?", fm6Replaces: "Esto reemplaza: {list}.", fm6WholeQ2: "¿Reemplazar B1-B{m} con las primeras {m} voces del archivo?",
});

// (Jim 2026-12-10: every main button says what it is for, as a tooltip; "tip" keys, and the header's help line)
Object.assign(STR.en, {
  saveFile: "Download file", openFile: "Open file",
  rsSetOnly: "This file has the set and the songs only (made with Download file).",
  headHelp: "Read / Save to FM-1: bring the unit's songs and setlist here, and write your changes back. Download / Open file: keep the songs and setlist in a file on this computer (not a full backup: that is in the Backup tab).",
  tipConnect: "Connect the unit by USB (Chrome or Edge), then press Read to see its songs and setlist here.",
  tipEmu: "Open the LIVEnPERF emulator in another tab and connect to it: try the editor without a unit.",
  tipDemo: "Load example songs without a unit, just to look around. Nothing is sent anywhere.",
  tipDisconnect: "Close the connection with the unit. What you edited stays on this page.",
  tipRead: "Bring the songs, parts and setlist from the unit into the editor. Changes not saved yet are replaced.",
  tipSend: "Write your changes (songs, parts, setlist, pedals) to the unit. Only what changed is written.",
  tipSave: "Download the songs, parts and setlist you see here in a .json file on this computer, to keep working later or to share them. Sounds, samples and settings are not in it: for everything, use Backup.",
  tipOpen: "Open a set file (.json) made with Download file, or a backup, in the editor. Nothing reaches the unit until you press Save to FM-1.",
  tipLang: "Cambiar a español / switch to English",
  tipTabSet: "Your songs, the order you play them in (setlist), and each song's sounds and parts.",
  tipTabPedals: "What each footswitch and MIDI control does, and the MIDI channels.",
  tipTabGrooves: "Drum grooves you can give to songs.",
  tipTabPatterns: "The unit's arpeggiator patterns (P01-P24) that sounds play in MODE PAT.",
  tipTabUsers: "What is stored on the unit: USER sounds, your samples and the FM6 voice bank.",
  tipTabBackup: "Save everything on the unit to a file and restore it, or move your work to another unit.",
  tipTabHelp: "How the editor works.",
  tipAddSet: "Add this song at the end of the setlist.", tipNewSong: "Create a new song in a free slot.",
  tipErase: "Delete this song from the editor (and from the setlist). The unit changes when you press Save to FM-1.",
  tipDup: "Copy this song to a free slot, to make a version of it.",
  tipEditSound: "Open this sound on the unit to change its settings while you hear it.",
  tipNewSound: "Add a synth sound to this song.", tipNewDrums: "Add a drum kit to this song.",
  tipRevert: "Put the sound back as it was when you opened it.", tipDone: "Keep your changes in the song and give the unit's track back as it was.",
  tipAddPart: "Add a part (verse, chorus...): which sounds play while you are in it.",
  tipFadReset: "Back to the factory assignment.", tipClearGroove: "Empty this groove.", tipClearPat: "Empty this pattern.",
  tipReloadUsers: "Read the list again from the unit.", tipExportSel: "Save the selected sounds in one .lnpsound file, to share or keep them.",
  tipImportUser: "Put the sounds of a .lnpsound file in free USER slots of the unit.", tipImportSong: "Add the sounds of a .lnpsound file to this song.",
  tipSmpUpload: "Send an audio file (WAV, AIFF...) to this sample slot. It is converted to the unit's format.",
  tipSyx: "Download this voice as a DX7 .syx file.", tipFm6Import: "Add DX7 voices (.syx) to the unit's FM6 bank.",
  tipFm6Export: "Download the whole FM6 bank as a DX7 .syx file.",
  tipBk: "Read everything from the unit (songs, setlist, sounds, samples, settings) into one file on this computer. Keep it: it brings the unit back as it is now.",
  tipRsChoose: "Pick a backup file. You choose what to restore before anything is written.",
  tipRs: "Write the groups you ticked from the backup to the unit, replacing what it has.",
  tipMvTake: "Read the songs, sounds and samples of this unit, to send them to another unit next.",
  tipMvOpen: "Open a file someone sent you (made with Download as a file), to send it to the unit connected.",
  tipMvSend: "Write what you took to the unit connected now. Its own pedal and remote maps and faders stay, unless you tick the box.",
  tipMvSave: "Save what you took in a file, to send it to someone or to move it later.", tipMvDiscard: "Forget what you took.",
});
Object.assign(STR.es, {
  saveFile: "Descargar archivo", openFile: "Abrir archivo",
  rsSetOnly: "Este archivo tiene solo el set y las canciones (hecho con Descargar archivo).",
  headHelp: "Leer / Guardar en el FM-1: traer aquí las canciones y el setlist del equipo, y escribir tus cambios en él. Descargar / Abrir archivo: guardar las canciones y el setlist en un archivo en este computador (no es un respaldo completo: ese está en la pestaña Respaldo).",
  tipConnect: "Conecta el equipo por USB (Chrome o Edge) y luego aprieta Leer para ver aquí sus canciones y su setlist.",
  tipEmu: "Abre el emulador de LIVEnPERF en otra pestaña y se conecta a él: prueba el editor sin equipo.",
  tipDemo: "Carga canciones de ejemplo sin equipo, solo para mirar. No se envía nada.",
  tipDisconnect: "Cierra la conexión con el equipo. Lo que editaste sigue en esta página.",
  tipRead: "Trae al editor las canciones, partes y setlist del equipo. Los cambios aún no guardados se reemplazan.",
  tipSend: "Escribe tus cambios (canciones, partes, setlist, pedalera) en el equipo. Solo se escribe lo que cambió.",
  tipSave: "Descarga las canciones, partes y setlist que ves aquí en un archivo .json en este computador, para seguir después o compartirlos. No lleva sonidos, samples ni ajustes: para todo, usa Respaldo.",
  tipOpen: "Abre en el editor un archivo de set (.json) hecho con Descargar archivo, o un respaldo. Nada llega al equipo hasta que aprietes Guardar en el FM-1.",
  tipLang: "Cambiar a español / switch to English",
  tipTabSet: "Tus canciones, el orden en que las tocas (setlist) y los sonidos y partes de cada una.",
  tipTabPedals: "Qué hace cada pedal y cada control MIDI, y los canales MIDI.",
  tipTabGrooves: "Grooves de batería que puedes dar a las canciones.",
  tipTabPatterns: "Los patrones del arpegiador del equipo (P01-P24) que los sonidos tocan en MODE PAT.",
  tipTabUsers: "Lo guardado en el equipo: sonidos USER, tus samples y el banco de voces FM6.",
  tipTabBackup: "Guarda todo el equipo en un archivo y restáuralo, o pasa tu trabajo a otro equipo.",
  tipTabHelp: "Cómo funciona el editor.",
  tipAddSet: "Agrega esta canción al final del setlist.", tipNewSong: "Crea una canción nueva en un espacio libre.",
  tipErase: "Borra esta canción del editor (y del setlist). El equipo cambia cuando aprietas Guardar en el FM-1.",
  tipDup: "Copia esta canción a un espacio libre, para hacer una versión.",
  tipEditSound: "Abre este sonido en el equipo para cambiar sus ajustes mientras lo escuchas.",
  tipNewSound: "Agrega un sonido de sintetizador a esta canción.", tipNewDrums: "Agrega una batería a esta canción.",
  tipRevert: "Deja el sonido como estaba al abrirlo.", tipDone: "Guarda tus cambios en la canción y devuelve la pista del equipo como estaba.",
  tipAddPart: "Agrega una parte (estrofa, coro...): qué sonidos suenan mientras estás en ella.",
  tipFadReset: "Vuelve a la asignación de fábrica.", tipClearGroove: "Vacía este groove.", tipClearPat: "Vacía este patrón.",
  tipReloadUsers: "Lee de nuevo la lista desde el equipo.", tipExportSel: "Guarda los sonidos elegidos en un archivo .lnpsound, para compartirlos o guardarlos.",
  tipImportUser: "Pone los sonidos de un archivo .lnpsound en espacios USER libres del equipo.", tipImportSong: "Agrega a esta canción los sonidos de un archivo .lnpsound.",
  tipSmpUpload: "Envía un archivo de audio (WAV, AIFF...) a este espacio de sample. Se convierte al formato del equipo.",
  tipSyx: "Descarga esta voz como archivo .syx de DX7.", tipFm6Import: "Agrega voces de DX7 (.syx) al banco FM6 del equipo.",
  tipFm6Export: "Descarga todo el banco FM6 como archivo .syx de DX7.",
  tipBk: "Lee todo el equipo (canciones, setlist, sonidos, samples, ajustes) a un archivo en este computador. Guárdalo: deja el equipo como está ahora.",
  tipRsChoose: "Elige un archivo de respaldo. Antes de escribir nada eliges qué restaurar.",
  tipRs: "Escribe en el equipo los grupos marcados del respaldo, reemplazando lo que tiene.",
  tipMvTake: "Lee las canciones, sonidos y samples de este equipo, para enviarlos después a otro.",
  tipMvOpen: "Abre un archivo que te mandaron (hecho con Descargar como archivo), para enviarlo al equipo conectado.",
  tipMvSend: "Escribe lo que tomaste en el equipo conectado ahora. Sus mapas de pedalera y remoto y sus faders se mantienen, salvo que marques la casilla.",
  tipMvSave: "Guarda lo que tomaste en un archivo, para mandarlo a alguien o pasarlo después.", tipMvDiscard: "Olvida lo que tomaste.",
});

// (Jim 2026-12-11) the community library of sounds
Object.assign(STR.en, {
  tabCommunity: "Community", tipTabCommunity: "Sounds shared by other musicians: find one and save it on your unit, or share yours.",
  share: "Share", tipShare: "Share this sound with the community (Community tab): anyone can then find it and save it on their unit.",
  cmTitle: "Community sounds", cmSoon: "Coming soon: here you will find sounds shared by other LIVEnPERF musicians, and share yours.",
  cmNote: "Sounds anyone can save on their unit. To share yours, sign in with Google: only the name you pick is shown, never your e-mail.",
  cmSignIn: "Sign in with Google", tipSignIn: "Sign in to share sounds. The page goes to Google and comes back here; anything not saved to the unit is lost.",
  cmSignOut: "Sign out", tipSignOut: "Sign out of the community on this computer.", cmSignedAs: "Signed in as {name}",
  cmPickName: "Your name in the community, shown next to your sounds (2-24 letters, digits, space . _ -)", cmSaveName: "Save name", tipCmName: "The name shown next to the sounds you share.",
  cmBadName: "The name: 2 to 24 letters, digits, spaces, dots, dashes or underscores.", cmNameOk: "Name saved.", cmNameTaken: "That name is taken: pick another.",
  cmNameFirst: "Pick your name above first.", cmSignInToShare: "Sign in (above) to share a sound.",
  cmHow1: "Sign in with Google (once on this computer). Only the name you pick is shown, never your e-mail.",
  cmHow2: "Pick the sound here (from your songs or USER), or press Share next to it in a song or in Library. A .lnpsound file works too.",
  cmFrom: "Pick a sound to share...", tipCmFrom: "The sounds of the songs and USER sounds read from the unit (or the emulator).",
  cmHow3: "Check the name, add a note if you like, and press Share with the community.",
  cmSignInShare: "Sign in with Google to share it", cmShareThis: "Share \"{name}\"", cmSoundName: "Name in the community",
  cmFromFile: "file", cmFromWhere: "From {from}", cmOther: "or pick another sound",
  tipCmSearch: "Type a word and press Enter: searches names, engines and notes.", tipCmEngine: "Only the sounds made with this engine.",
  cmNameEg: "e.g. Ana Keys", cmNoSoundName: "Give the sound a name.",
  cmShareTitle: "Share a sound", cmShareNote: "Press Share next to a sound in a song or in Library (USER), or pick a .lnpsound file. One sound at a time; up to 10 a day.",
  cmPickFile: "Pick a .lnpsound file", tipCmPick: "A sound saved with Export: share it as it is.", cmOrShare: "Tip: make or edit the sound first (in a song, with the unit or the emulator connected), then share it here.",
  cmNotes: "Notes (optional, up to {n} characters): how to play it, which song, what it uses...",
  cmLicence: "Shared sounds are under CC BY 4.0: anyone may use them, naming you. They are public; you can delete yours at any time.",
  cmShareBtn: "Share with the community", tipCmShare: "Publish this sound with your name, its engine and the notes.",
  cmShared: "Shared. It is in the list below.", cmOneSound: "That file has several sounds: share them one at a time.",
  cmTooBig: "This sound is too big to share ({kb} KB; its sample makes it big): try a shorter sample.",
  cmListTitle: "Sounds", tipCmReload: "Read the list again.", cmSearch: "Search name, engine, notes...", cmAllEngines: "All engines",
  cmMine: "Only mine", cmHiddenOnly: "Hidden only", cmBy: "by {name}", cmHidden: "hidden", cmLoading: "Reading the community's sounds...",
  cmEmpty: "No sounds here yet.", cmOut: "{n} sounds of the {e} engine are not shown: this unit's firmware no longer has it. They need firmware 2.7 or earlier.", cmOut1: "1 sound of the {e} engine is not shown: this unit's firmware no longer has it. It needs firmware 2.7 or earlier.", cmMore: "More...", cmFailed: "The community did not answer: {why}", cmOffline: "Could not reach the community. Check your connection and press Read again.",
  cmRefused: "Not allowed: signed out, blocked, or 10 sounds shared today already.",
  tipCmUser: "Save this sound in a free USER slot of the unit connected.", tipCmDownload: "Download the sound's file (.lnpsound) to keep or edit.",
  cmReport: "Report", tipCmReport: "Tell the admins this sound is spam or offensive. Three reports hide it until they look.",
  cmReportQ: "Report \"{name}\" as spam or offensive?", cmReported: "Reported. Thank you.",
  cmHide: "Hide", cmShow: "Show", tipCmHide: "Hide this sound from everyone (admin).", tipCmShow: "Show this sound again and clear its reports (admin).",
  cmBan: "Ban", tipCmBan: "Stop this person from sharing (admin). Their sounds stay until you delete them.", cmBanQ: "Stop {name} from sharing sounds?", cmBanned: "Banned.",
  tipCmDelete: "Delete this sound from the community.", cmDeleteQ: "Delete \"{name}\" from the community?", cmDeleted: "Deleted.",
});
Object.assign(STR.es, {
  tabCommunity: "Comunidad", tipTabCommunity: "Sonidos compartidos por otros músicos: busca uno y guárdalo en tu equipo, o comparte los tuyos.",
  share: "Compartir", tipShare: "Comparte este sonido con la comunidad (pestaña Comunidad): cualquiera podrá encontrarlo y guardarlo en su equipo.",
  cmTitle: "Sonidos de la comunidad", cmSoon: "Muy pronto: aquí vas a encontrar sonidos compartidos por otros músicos de LIVEnPERF, y compartir los tuyos.",
  cmNote: "Sonidos que cualquiera puede guardar en su equipo. Para compartir los tuyos, inicia sesión con Google: solo se muestra el nombre que elijas, nunca tu correo.",
  cmSignIn: "Iniciar sesión con Google", tipSignIn: "Inicia sesión para compartir sonidos. La página va a Google y vuelve aquí; lo que no hayas guardado en el equipo se pierde.",
  cmSignOut: "Cerrar sesión", tipSignOut: "Cierra la sesión de la comunidad en este computador.", cmSignedAs: "Sesión de {name}",
  cmPickName: "Tu nombre en la comunidad, junto a tus sonidos (2-24 letras, números, espacio . _ -)", cmSaveName: "Guardar nombre", tipCmName: "El nombre que aparece junto a los sonidos que compartes.",
  cmBadName: "El nombre: de 2 a 24 letras, números, espacios, puntos, guiones o guiones bajos.", cmNameOk: "Nombre guardado.", cmNameTaken: "Ese nombre ya existe: elige otro.",
  cmNameFirst: "Primero elige tu nombre (arriba).", cmSignInToShare: "Inicia sesión (arriba) para compartir un sonido.",
  cmHow1: "Inicia sesión con Google (una vez en este computador). Solo se muestra el nombre que elijas, nunca tu correo.",
  cmHow2: "Elige el sonido aquí (de tus canciones o USER), o aprieta Compartir junto a él en una canción o en Biblioteca. También sirve un archivo .lnpsound.",
  cmFrom: "Elige un sonido para compartir...", tipCmFrom: "Los sonidos de las canciones y los USER leídos del equipo (o del emulador).",
  cmHow3: "Revisa el nombre, agrega una nota si quieres y aprieta Compartir con la comunidad.",
  cmSignInShare: "Inicia sesión con Google para compartirlo", cmShareThis: "Compartir \"{name}\"", cmSoundName: "Nombre en la comunidad",
  cmFromFile: "archivo", cmFromWhere: "De {from}", cmOther: "o elige otro sonido",
  tipCmSearch: "Escribe una palabra y aprieta Enter: busca en nombres, motores y notas.", tipCmEngine: "Solo los sonidos hechos con este motor.",
  cmNameEg: "ej. Ana Teclados", cmNoSoundName: "Ponle un nombre al sonido.",
  cmShareTitle: "Compartir un sonido", cmShareNote: "Aprieta Compartir junto a un sonido de una canción o de Biblioteca (USER), o elige un archivo .lnpsound. Un sonido a la vez; hasta 10 al día.",
  cmPickFile: "Elegir archivo .lnpsound", tipCmPick: "Un sonido guardado con Exportar: se comparte tal cual.", cmOrShare: "Consejo: primero crea o edita el sonido (en una canción, con el equipo o el emulador conectado) y luego compártelo aquí.",
  cmNotes: "Notas (opcional, hasta {n} caracteres): cómo tocarlo, en qué canción, qué usa...",
  cmLicence: "Los sonidos compartidos quedan bajo CC BY 4.0: cualquiera puede usarlos nombrándote. Son públicos; puedes borrar los tuyos cuando quieras.",
  cmShareBtn: "Compartir con la comunidad", tipCmShare: "Publica este sonido con tu nombre, su motor y las notas.",
  cmShared: "Compartido. Está en la lista de abajo.", cmOneSound: "Ese archivo trae varios sonidos: compártelos de a uno.",
  cmTooBig: "Este sonido es demasiado grande para compartir ({kb} KB; su sample lo agranda): prueba con un sample más corto.",
  cmListTitle: "Sonidos", tipCmReload: "Lee la lista de nuevo.", cmSearch: "Buscar nombre, motor, notas...", cmAllEngines: "Todos los motores",
  cmMine: "Solo los míos", cmHiddenOnly: "Solo ocultos", cmBy: "de {name}", cmHidden: "oculto", cmLoading: "Leyendo los sonidos de la comunidad...",
  cmEmpty: "Todavía no hay sonidos aquí.", cmOut: "No se muestran {n} sonidos del motor {e}: el firmware de este equipo ya no lo tiene. Necesitan el firmware 2.7 o anterior.", cmOut1: "No se muestra 1 sonido del motor {e}: el firmware de este equipo ya no lo tiene. Necesita el firmware 2.7 o anterior.", cmMore: "Más...", cmFailed: "La comunidad no respondió: {why}", cmOffline: "No se pudo llegar a la comunidad. Revisa tu conexión y aprieta Leer de nuevo.",
  cmRefused: "No permitido: sin sesión, bloqueado, o ya compartiste 10 sonidos hoy.",
  tipCmUser: "Guarda este sonido en un espacio USER libre del equipo conectado.", tipCmDownload: "Descarga el archivo del sonido (.lnpsound) para guardarlo o editarlo.",
  cmReport: "Reportar", tipCmReport: "Avisa a los administradores que este sonido es spam u ofensivo. Con tres reportes se oculta hasta que lo revisen.",
  cmReportQ: "¿Reportar \"{name}\" como spam u ofensivo?", cmReported: "Reportado. Gracias.",
  cmHide: "Ocultar", cmShow: "Mostrar", tipCmHide: "Oculta este sonido para todos (administrador).", tipCmShow: "Vuelve a mostrar este sonido y borra sus reportes (administrador).",
  cmBan: "Bloquear", tipCmBan: "Impide que esta persona comparta (administrador). Sus sonidos quedan hasta que los borres.", cmBanQ: "¿Impedir que {name} comparta sonidos?", cmBanned: "Bloqueado.",
  tipCmDelete: "Borra este sonido de la comunidad.", cmDeleteQ: "¿Borrar \"{name}\" de la comunidad?", cmDeleted: "Borrado.",
});
Object.assign(STR.en, {
  soundsNote16: "A song has 16 sounds. 1-7: Edit sets the song's own level, pan and pattern; the sound itself (its preset or USER sound) is edited in the Sounds tab. 8-16 play a factory preset or a USER sound as it is. Hear plays one on the unit without sending anything. To change one, open Sounds... and drag a sound onto its place (Choose... fills an empty one); drag a place onto another to move it. Save to FM-1 writes the song with its sounds.",
  chooseSnd: "Choose...", changeSnd: "Replace...", tipChooseSnd: "Pick another preset or USER sound for this place", ownSnd: "own sound", refSnd: "preset or USER, as it is",
  srcPreset: "preset", allEngines: "All engines", searchSnd: "Search by name", takeSnd: "Use", pickFor: "Sound {n}", close: "Close",
  pickOwnNote: "A preset opens on the unit as this sound, so you hear it: press Done to keep it. A USER sound is taken at once.",
  pickRefNote: "The song plays this preset or USER sound as it is on the unit: a later change to that USER sound is heard here too.",
  loadingNames: "Reading the names from the unit...", noMatch: "No sound matches.", closeSoundFirst: "Press Done on the open sound first.",
});
Object.assign(STR.es, {
  soundsNote16: "Una canción tiene 16 sonidos. Los 1-7: Editar ajusta el nivel, el paneo y el patrón propios de la canción; el sonido mismo (su preset o sonido USER) se edita en la pestaña Sonidos. Los 8-16 tocan un preset de fábrica o un sonido USER tal como está. Escuchar lo toca en el equipo sin enviar nada. Para cambiar uno, abre Sonidos... y arrastra un sonido a su lugar (Elegir... llena uno vacío); arrastra un lugar sobre otro para moverlo. Guardar en el FM-1 escribe la canción con sus sonidos.",
  chooseSnd: "Elegir...", changeSnd: "Reemplazar...", tipChooseSnd: "Elegir otro preset o sonido USER para este lugar", ownSnd: "sonido propio", refSnd: "preset o USER, tal cual",
  srcPreset: "preset", allEngines: "Todos los motores", searchSnd: "Buscar por nombre", takeSnd: "Usar", pickFor: "Sonido {n}", close: "Cerrar",
  pickOwnNote: "Un preset se abre en el equipo como este sonido, para que lo escuches: presiona Listo para quedártelo. Un sonido USER se toma al tiro.",
  pickRefNote: "La canción toca este preset o sonido USER tal como está en el equipo: si después cambias ese sonido USER, aquí también se escucha el cambio.",
  loadingNames: "Leyendo los nombres desde el equipo...", noMatch: "Ningún sonido coincide.", closeSoundFirst: "Primero presiona Listo en el sonido abierto.",
});
Object.assign(STR.en, { fm6PlayedBy: "played by {list}", fm6NoUse: "no sound plays it yet", fm6Voice: "voice {v}" });
Object.assign(STR.es, { fm6PlayedBy: "la tocan {list}", fm6NoUse: "ningún sonido la toca todavía", fm6Voice: "voz {v}" });
Object.assign(STR.en, {
  flowAria: "Where a FM6 voice comes from and where it is used",
  flow1: "1. Source", flow1b: "a DX7 .syx file, or LIVEnPERF's own voices (a catalog, not on the unit yet)",
  flow2: "2. FM6 voice bank", flow2b: "F1-F8 built in · B1-B27 the voices you loaded (this list)",
  flow3: "3. A sound on FM6", flow3b: "a USER sound (or a song's own) picks one voice with its PTCH knob; loading makes one per voice",
  flow4: "4. Your songs", flow4b: "a song plays that sound in one of its 16 places",
  fxIsSource: "These voices are not on the unit yet: tick the ones you want and write them. Each goes into a B place of the bank and gets a USER sound that plays it.",
});
Object.assign(STR.es, {
  flowAria: "De dónde viene una voz FM6 y dónde se usa",
  flow1: "1. Origen", flow1b: "un archivo .syx de DX7, o las voces propias de LIVEnPERF (un catálogo, todavía no están en el equipo)",
  flow2: "2. Banco de voces FM6", flow2b: "F1-F8 incluidas · B1-B27 las voces que cargaste (esta lista)",
  flow3: "3. Un sonido en FM6", flow3b: "un sonido USER (o uno propio de canción) elige una voz con su perilla PTCH; al cargar se crea uno por voz",
  flow4: "4. Tus canciones", flow4b: "una canción toca ese sonido en uno de sus 16 lugares",
  fxIsSource: "Estas voces todavía no están en el equipo: marca las que quieras y escríbelas. Cada una va a un lugar B del banco y recibe un sonido USER que la toca.",
});
Object.assign(STR.en, {
  copySnd: "Copy to songs...", tipCopySnd: "Use these sounds in other songs: pick the places and the songs", copyTitle: "Copy the sounds of {name}",
  copyPlaces: "Places to copy:", copySongs: "Into these songs:", tickAll: "All", untickAll: "None",
  copyReplace: "Replace (an empty place empties it there too)", copyEmpty: "Only where the song has that place empty", copyTracks: "Also which sound each track plays when the song loads",
  copyGo: "Copy into {n} song(s)", copyOk: "Copied into {n} song(s). Save to FM-1 writes them to the unit.", copySkip: "Left as they were: {list}.",
});
Object.assign(STR.es, {
  copySnd: "Copiar a canciones...", tipCopySnd: "Usar estos sonidos en otras canciones: elige los lugares y las canciones", copyTitle: "Copiar los sonidos de {name}",
  copyPlaces: "Lugares a copiar:", copySongs: "En estas canciones:", tickAll: "Todos", untickAll: "Ninguno",
  copyReplace: "Reemplazar (un lugar vacío también se vacía allá)", copyEmpty: "Solo donde la canción tiene ese lugar vacío", copyTracks: "También qué sonido toca cada pista al cargar la canción",
  copyGo: "Copiar en {n} canción(es)", copyOk: "Copiado en {n} canción(es). Guardar en el FM-1 los escribe en el equipo.", copySkip: "Quedaron como estaban: {list}.",
});
Object.assign(STR.en, { srcCat: "CATALOG", srcCatT: "Only in the editor: not on the unit until you write it there", srcDev: "ON THE UNIT", srcDevT: "What is on the unit (as read; Save to FM-1 writes your changes)", srcNew: "NOT SAVED", srcNewT: "Changed here and not on the unit yet: Save to FM-1 writes it" });
Object.assign(STR.es, { srcCat: "CATÁLOGO", srcCatT: "Solo en el editor: no está en el equipo hasta que lo escribas ahí", srcDev: "EN EL EQUIPO", srcDevT: "Lo que está en el equipo (tal como se leyó; Guardar en el FM-1 escribe tus cambios)", srcNew: "SIN GUARDAR", srcNewT: "Cambiado aquí y todavía no en el equipo: Guardar en el FM-1 lo escribe" });
// (0.38.5) the bar with what is not on the unit yet. A new text here goes in both languages
Object.assign(STR.en, { barOne: "1 change not saved to your FM-1", barMany: "{n} changes not saved to your FM-1", barConnect: "Connect your FM-1 to save", barDo: "Connect", barMore: "+{n}", barLabel: "Changes not saved", barFile: "the file you opened",
  wipeQ: "Saving erases from the FM-1 what it has and the editor does not: {list}.\n\nThis cannot be undone. To keep them, cancel and make a backup first (Backup tab).\n\nSave anyway?", wipeNo: "Nothing was saved.",
  confirmFile: "You have a file open. OK: read the FM-1 in its place. Cancel: keep the file here, to save it to the FM-1.",
  chgSong: "song {x}", chgOrder: "setlist", chgGroove: "groove {x}", chgPlay: "pedals and settings", chgPats: "patterns", chgKit: "kit {x}" });
Object.assign(STR.es, { barOne: "1 cambio sin guardar en tu FM-1", barMany: "{n} cambios sin guardar en tu FM-1", barConnect: "Conecta tu FM-1 para guardar", barDo: "Conectar", barMore: "+{n}", barLabel: "Cambios sin guardar", barFile: "el archivo que abriste",
  wipeQ: "Al guardar se borra del FM-1 lo que tiene y el editor no: {list}.\n\nNo se puede deshacer. Para conservarlo, cancela y haz antes un respaldo (pestaña Respaldo).\n\n¿Guardar igual?", wipeNo: "No se guardó nada.",
  confirmFile: "Tienes un archivo abierto. Aceptar: leer el FM-1 en su lugar. Cancelar: conservar aquí el archivo, para guardarlo en el FM-1.",
  chgSong: "canción {x}", chgOrder: "setlist", chgGroove: "groove {x}", chgPlay: "pedalera y ajustes", chgPats: "patrones", chgKit: "kit {x}" });
Object.assign(STR.en, { junoGet: "Get the file: open this link and save the page (Save as... / Ctrl+S, Cmd+S on a Mac), then open it here with the button:", junoGitHub: "see it on GitHub (Download raw file)" });
Object.assign(STR.es, { junoGet: "Para bajar el archivo: abre este enlace y guarda la página (Guardar como... / Ctrl+S, Cmd+S en Mac); después ábrelo aquí con el botón:", junoGitHub: "verlo en GitHub (Download raw file)" });
Object.assign(STR.en, {
  junoPickNote: "Hear a patch first (it plays on the chosen track as the USER sound would), then tick the ones you want.", tipJunoHear: "Play this patch on the unit before making it a USER sound",
  junoKind: "Kind", junoAll: "All patches", junoShown: "{n} shown · {m} ticked",
  jk_brass: "Brass", jk_strings: "Strings", jk_pad: "Pads, choirs", jk_bass: "Bass", jk_lead: "Leads", jk_keys: "Keys, organs, bells", jk_pluck: "Plucked", jk_fx: "Effects, drums", jk_other: "Other",
});
Object.assign(STR.es, {
  junoPickNote: "Primero escucha un parche (suena en la pista elegida tal como quedaría el sonido USER) y después marca los que quieras.", tipJunoHear: "Tocar este parche en el equipo antes de convertirlo en sonido USER",
  junoKind: "Tipo", junoAll: "Todos los parches", junoShown: "{n} a la vista · {m} marcados",
  jk_brass: "Bronces", jk_strings: "Cuerdas", jk_pad: "Pads, coros", jk_bass: "Bajos", jk_lead: "Leads", jk_keys: "Teclados, órganos, campanas", jk_pluck: "Pulsados", jk_fx: "Efectos, batería", jk_other: "Otros",
});
Object.assign(STR.en, { junoTickShown: "Tick the ones shown", tipJunoTickShown: "Tick the patches the filter shows, as many as there are free USER slots" });
Object.assign(STR.es, { junoTickShown: "Marcar los que se ven", tipJunoTickShown: "Marca los parches que muestra el filtro, tantos como espacios USER libres haya" });
Object.assign(STR.en, { jk_init: "INIT (blank)", jk_winds: "Woodwinds", jk_synth: "Synth, funk, wah" });
Object.assign(STR.es, { jk_init: "INIT (en blanco)", jk_winds: "Maderas", jk_synth: "Sinte, funk, wah" });
Object.assign(STR.en, {
  dndTipPlace: "Drag it onto another place to move it, its tracks with it (Alt: swap, Ctrl/Cmd: copy), or onto a song of the lists to copy it into the same place there",
  dndTipPick: "Drag it onto one of the song's places", dndTipVoice: "Drag it onto a B place of the FM6 bank", dndTipJuno: "Drag it onto the USER list (the first free place) or onto a USER sound to replace it",
  dndDropVoice: "drop a voice here", dndReplaceQ: "Replace sound {n} of {name}?", dndCopied: "Sound {a} copied to place {b} of {name}. Save to FM-1 writes it.", dndSwapped: "Places {a} and {b} swapped. Save to FM-1 writes it.",
  dndNoRef: "That song keeps only 7 sounds (saved by an older LIVEnPERF): places 8-16 are not there.", dndDrumsRef: "The drums go only in places 1-7.", dndDrumsHas: "{name} has its drums already.",
  dndNp: "Connect the unit first: these songs come from different firmware versions.", dndAsRef: "Places 8-16 play the preset as it is: the changes of that sound stay in its own place.",
  dndNoUser: "{u} is not on the unit (read the USER sounds again).", dndUserFull: "No free USER place: drop it onto a USER sound to replace it.", dndUserQ: "Replace {u} {name} with {j}?",
});
Object.assign(STR.es, {
  dndTipPlace: "Arrástralo a otro lugar para moverlo, con sus pistas (Alt: intercambiar, Ctrl/Cmd: copiar), o a una canción de las listas para copiarlo en el mismo lugar allá",
  dndTipPick: "Arrástralo a uno de los lugares de la canción", dndTipVoice: "Arrástrala a un lugar B del banco FM6", dndTipJuno: "Arrástralo a la lista USER (primer lugar libre) o sobre un sonido USER para reemplazarlo",
  dndDropVoice: "suelta una voz aquí", dndReplaceQ: "¿Reemplazar el sonido {n} de {name}?", dndCopied: "Sonido {a} copiado al lugar {b} de {name}. Guardar en el FM-1 lo escribe.", dndSwapped: "Lugares {a} y {b} intercambiados. Guardar en el FM-1 lo escribe.",
  dndNoRef: "Esa canción guarda solo 7 sonidos (guardada por un LIVEnPERF anterior): no tiene los lugares 8-16.", dndDrumsRef: "La batería va solo en los lugares 1-7.", dndDrumsHas: "{name} ya tiene batería.",
  dndNp: "Conecta primero el equipo: estas canciones vienen de versiones distintas del firmware.", dndAsRef: "Los lugares 8-16 tocan el preset tal cual: los cambios de ese sonido quedan en su lugar propio.",
  dndNoUser: "{u} no está en el equipo (vuelve a leer los sonidos USER).", dndUserFull: "No hay lugar USER libre: suéltalo sobre un sonido USER para reemplazarlo.", dndUserQ: "¿Reemplazar {u} {name} por {j}?",
});
Object.assign(STR.en, { tipPlaceHear: "Play this sound on the unit (a track borrowed, given back on Stop); nothing is sent", srcWas: "was {e} #{n}, the unit plays this now", retiredEng: "(retired: the unit converts it)" });
Object.assign(STR.es, { tipPlaceHear: "Tocar este sonido en el equipo (usa una pista y la devuelve al detener); no se envía nada", srcWas: "era {e} #{n}, el equipo toca este ahora", retiredEng: "(retirado: el equipo lo convierte)" });
Object.assign(STR.en, { ugTitle: "Save sound {n} {name} as USER: where?", ugNote: "Click a USER place (or drag one of this song's sounds onto it). A used place asks before it is replaced.", ugFree: "{u}: free", ugReplace: "{u}: {name} (replace)" });
Object.assign(STR.es, { ugTitle: "Guardar el sonido {n} {name} como USER: ¿dónde?", ugNote: "Haz clic en un lugar USER (o arrastra ahí uno de los sonidos de esta canción). Si el lugar está ocupado, pregunta antes de reemplazarlo.", ugFree: "{u}: libre", ugReplace: "{u}: {name} (reemplazar)" });
Object.assign(STR.en, { cmShareN: "Share {n} sound(s)", cmNSounds: "{n} sounds" });
Object.assign(STR.es, { cmShareN: "Compartir {n} sonido(s)", cmNSounds: "{n} sonidos" });


Object.assign(STR.en, { dndMoved: "Sound {a} moved to place {b}; the tracks that played it follow it. Save to FM-1 writes it." });
Object.assign(STR.es, { dndMoved: "Sonido {a} movido al lugar {b}; las pistas que lo tocaban lo siguen. Guardar en el FM-1 lo escribe." });
Object.assign(STR.en, { catSnd: "Sounds...", tipCatSnd: "Every factory preset and USER sound: drag one onto a place of the song to put it there", catNote: "Drag a sound onto one of the song's places: an empty one takes it, a used one asks before it is replaced. The list stays open." });
Object.assign(STR.es, { catSnd: "Sonidos...", tipCatSnd: "Todos los presets de fábrica y sonidos USER: arrastra uno a un lugar de la canción para ponerlo ahí", catNote: "Arrastra un sonido a uno de los lugares de la canción: uno vacío lo toma, uno ocupado pregunta antes de reemplazarlo. La lista queda abierta." });
Object.assign(STR.en, { arpPicT: "The order this mode plays a C major chord in, over 16 steps" });
Object.assign(STR.es, { arpPicT: "El orden en que este modo toca un acorde de Do mayor, en 16 pasos" });
Object.assign(STR.en, { kindF: "Type of sound", allKinds: "All types", kindUnknown: "(no type)", tipPickHear: "Hear it on the unit before choosing it (nothing is written)" });
Object.assign(STR.es, { kindF: "Tipo de sonido", allKinds: "Todos los tipos", kindUnknown: "(sin tipo)", tipPickHear: "Escúchalo en el equipo antes de elegirlo (no se escribe nada)" });
Object.assign(STR.en, { userUpdQ: "This song plays {u} {name}.\n\nOK: save these changes into {u} (every song that plays it hears them).\nCancel: other choices (a new USER sound, or only the level and pan)." });
Object.assign(STR.es, { userUpdQ: "Esta canción toca {u} {name}.\n\nAceptar: guardar estos cambios en {u} (todas las canciones que lo tocan los oyen).\nCancelar: otras opciones (un sonido USER nuevo, o solo nivel y paneo)." });
Object.assign(STR.en, { tipUserKind: "Its kind (BASS, PAD, LEAD...): every sound list filters by it", userKindOk: "USER {n}: kind saved." });
Object.assign(STR.es, { tipUserKind: "Su tipo (BASS, PAD, LEAD...): todas las listas de sonidos filtran por él", userKindOk: "USER {n}: tipo guardado." });
Object.assign(STR.en, { smpUsr2: "(USR2: up to {s} s.)" });
Object.assign(STR.es, { smpUsr2: "(USR2: hasta {s} s.)" });
Object.assign(STR.en, { transL: "TRANSPOSE / OCTAVE", semis: "st", octS: "oct", tipTrans: "How high or low this sound plays: semitones, or a whole octave with ±8va (the sound's TRANS)", tipOctDn: "One octave down", tipOctUp: "One octave up", tipSemiDn: "One semitone down", tipSemiUp: "One semitone up", tipTrans0: "Back to its own pitch" });
Object.assign(STR.es, { transL: "TRANSPOSE / OCTAVA", semis: "st", octS: "oct", tipTrans: "Qué tan alto o bajo suena este sonido: semitonos, o una octava entera con ±8va (TRANS del sonido)", tipOctDn: "Una octava abajo", tipOctUp: "Una octava arriba", tipSemiDn: "Un semitono abajo", tipSemiUp: "Un semitono arriba", tipTrans0: "Volver a su altura propia" });
Object.assign(STR.en, { origFac: "FACTORY", origKit: "KIT", origOwn: "OWN", origUserT: "A USER sound: the song plays it as it is in USER; changing it changes it in every song that plays it",
  origFacT: "A factory preset ({name}): the song plays the preset as it is (keeping its own level and pan). To change it, edit it and save it as USER",
  origOwnT: "The song's own sound, made from the preset {name}",
  origUserEd: "This is USER sound {u}. Done saves your changes into {u} (every song that plays it hears them).",
  origFacEd: "This is the factory preset {name}. The song keeps only its level and pan: if you change anything else or its name, Done offers to save it as a USER sound, which the song then plays.",
  origOwnEd: "The song's own sound, made from the preset {name}: the song keeps your changes." });
Object.assign(STR.es, { origFac: "FÁBRICA", origKit: "KIT", origOwn: "PROPIO", origUserT: "Un sonido USER: la canción lo toca tal como está en USER; cambiarlo lo cambia en todas las canciones que lo tocan",
  origFacT: "Un preset de fábrica ({name}): la canción toca el preset tal cual (con su propio nivel y paneo). Para cambiarlo, edítalo y guárdalo como USER",
  origOwnT: "Sonido propio de la canción, hecho desde el preset {name}",
  origUserEd: "Este es el sonido USER {u}. Done guarda tus cambios en {u} (lo oyen todas las canciones que lo tocan).",
  origFacEd: "Este es el preset de fábrica {name}. La canción guarda solo su nivel y paneo: si cambias algo más o su nombre, Done ofrece guardarlo como sonido USER, y la canción pasa a tocar ese.",
  origOwnEd: "Sonido propio de la canción, hecho desde el preset {name}: la canción guarda tus cambios." });
Object.assign(STR.en, { cmHearNo: "This sound cannot be heard on this unit (drums only, or an engine it does not have)." });
Object.assign(STR.es, { cmHearNo: "Este sonido no se puede escuchar en este equipo (solo batería, o un motor que no tiene)." });
Object.assign(STR.en, { tipBrwUp: "Hear the sound above (↑ on the keyboard)", tipBrwDn: "Hear the sound below (↓ on the keyboard)", brwNote: "↑ ↓ hear one after another" });
Object.assign(STR.es, { tipBrwUp: "Escuchar el sonido de arriba (↑ en el teclado)", tipBrwDn: "Escuchar el sonido de abajo (↓ en el teclado)", brwNote: "↑ ↓ escuchar uno tras otro" });
Object.assign(STR.en, { uUsedIn: "in {list}", uCopy: "(copy)", uNoSong: "not in any song", uUsedTip: "Songs that use this sound: they play it as it is in this USER place, so changing it changes it there too. \"(copy)\" (units before 1.1 only): that song keeps a copy of its own.",
  deleteUserRefs: "These songs play it: {list}. Without it, they play the engine's INIT sound in its place." });
Object.assign(STR.es, { uUsedIn: "en {list}", uCopy: "(copia)", uNoSong: "en ninguna canción", uUsedTip: "Canciones que usan este sonido: lo tocan tal como está en este lugar USER, así que cambiarlo lo cambia también ahí. \"(copia)\" (solo equipos anteriores a 1.1): esa canción guarda su propia copia.",
  deleteUserRefs: "Estas canciones lo tocan: {list}. Sin él, en su lugar suena el sonido INIT del motor." });
Object.assign(STR.en, { uToBtn: "To song", uToCancel: "Cancel", uToSel: "To song ({n})", tipUTo: "Put this USER sound (or the selected ones) into a song: choose the song and the place. Save to FM-1 writes it to the unit.",
  uToTitle: "{list} to", uToSong: "Song", uToPlace: "Place", tipUToPlace: "Places 1-7: the song sets the level and pan; 8-16: as it is.",
  uToPut: "Put it here", uToPutN: "Put the {n} from here", uToNote: "The song plays this USER sound as it is; in places 1-7 the song also sets its level and pan.", uToNoteN: "They go into the empty places from the one chosen on.",
  uToOk: "Put in place(s) {list} of {name}. Save to FM-1 writes it.", uToNoRoom: "{name} has {m} empty place(s) from there for {n} sounds: choose an earlier place or another song.", uToNoSong: "There are no songs yet: make one in Set & songs." });
Object.assign(STR.es, { uToBtn: "A canción", uToCancel: "Cancelar", uToSel: "A canción ({n})", tipUTo: "Pone este sonido USER (o los seleccionados) en una canción: eliges la canción y el lugar. Guardar en el FM-1 lo escribe en el equipo.",
  uToTitle: "{list} a", uToSong: "Canción", uToPlace: "Lugar", tipUToPlace: "Lugares 1-7: la canción ajusta nivel y pan; 8-16: tal cual.",
  uToPut: "Ponerlo aquí", uToPutN: "Poner los {n} desde aquí", uToNote: "La canción toca este sonido USER tal como está; en los lugares 1-7 la canción además ajusta su nivel y pan.", uToNoteN: "Van a los lugares vacíos desde el elegido en adelante.",
  uToOk: "Puesto en el/los lugar(es) {list} de {name}. Guardar en el FM-1 lo escribe.", uToNoRoom: "{name} tiene {m} lugar(es) vacío(s) desde ahí para {n} sonidos: elige un lugar anterior u otra canción.", uToNoSong: "Aún no hay canciones: crea una en Set y canciones." });
Object.assign(STR.en, { tabSounds: "Sounds", tipTabSounds: "Every sound in one list: factory presets and your USER sounds (and Community, if you turn it on). Hear, go through them with ↑ ↓, put them into a song.",
  sbTitle: "Sounds", sbNeedsDevice: "Connect a unit (or the emulator, or Demo) to see its sounds.", sbNote: "Factory presets and USER sounds ({u} of {n} USER places used) in one list. Hear plays a sound on track 1 without writing anything.",
  sbKeys: "↑ ↓ hear the next / previous sound · Enter puts the one you hear into a song.", sbName: "Name", sbType: "Type", sbOrigin: "Origin", sbUsed: "Used in", sbSelect: "Select",
  sbCount: "{n} sound(s).", sbMore: "The first {n} are shown: narrow the search.", sbCom: "+ Community", tipSbCom: "Add the sounds people share (internet needed), searched with the same filters, after your list.",
  sbComTitle: "Community", sbComNote: "Shared by other people. To use one in a song, save it to a USER place first (To USER).", origComT: "Community · {name}", packTitle: "Load a sound pack (admin)", packNote: "Sounds made from other synths' presets, with their license and credit. Each goes to the community under this account; the ones already there are left out.", packLoad: "Load into the community", tipPackLoad: "Shares every sound of the pack under this account, 50 at a time", packQ: "Share the {n} sounds of {name} in the community under this account?", packReading: "Reading the pack...", packSent: "Shared {n} of {of}...", packDone: "Done: {n} sounds shared, {skip} were there already.", packReplaceQ: "It replaces an older pack: its {n} sounds shared by this account are deleted first.", packReplaced: "{n} sounds of the older pack deleted.", packReplaces: "replaces the older one", tipComOrigin: "Shared in the community by {name}. License: {lic}.", comCredit: "Credit: {c}",
  origF: "Origin", origAll: "All origins", origFacF: "Factory", origUserF: "User", origUserT2: "User · {u}",
  cmHearNeeds: "It brings or uses {list}: what you hear uses this unit's own, so it may sound different.",
  usersMoved: "{n} USER sound(s) on the unit, {free} place(s) free. Your USER sounds are listed, heard, edited and put into songs in the Sounds tab. Drop a .lnpsound file or a Juno patch here to add it.",
  openSoundsUser: "Open my USER sounds", uToNoteFac: "Places 1-7: the preset opens in the song (Done keeps it). 8-16: plays the preset as it is." });
Object.assign(STR.es, { tabSounds: "Sonidos", tipTabSounds: "Todos los sonidos en una lista: presets de fábrica y tus sonidos USER (y Community, si lo activas). Escuchar, recorrer con ↑ ↓, poner en una canción.",
  sbTitle: "Sonidos", sbNeedsDevice: "Conecta un equipo (o el emulador, o Demo) para ver sus sonidos.", sbNote: "Presets de fábrica y sonidos USER ({u} de {n} lugares USER ocupados) en una sola lista. Escuchar lo toca en la pista 1 sin escribir nada.",
  sbKeys: "↑ ↓ escuchan el siguiente / anterior · Enter pone el que suena en una canción.", sbName: "Nombre", sbType: "Tipo", sbOrigin: "Origen", sbUsed: "Se usa en", sbSelect: "Seleccionar",
  sbCount: "{n} sonido(s).", sbMore: "Se muestran los primeros {n}: acota la búsqueda.", sbCom: "+ Community", tipSbCom: "Agrega los sonidos que comparte la gente (necesita internet), con los mismos filtros, después de tu lista.",
  sbComTitle: "Community", sbComNote: "Compartidos por otras personas. Para usar uno en una canción, primero guárdalo en un lugar USER (A USER).", origComT: "Community · {name}", packTitle: "Cargar un paquete de sonidos (admin)", packNote: "Sonidos hechos a partir de presets de otros sintetizadores, con su licencia y crédito. Cada uno queda en la comunidad a nombre de esta cuenta; los que ya están se omiten.", packLoad: "Cargar en la comunidad", tipPackLoad: "Comparte todos los sonidos del paquete a nombre de esta cuenta, de a 50", packQ: "¿Compartir los {n} sonidos de {name} en la comunidad a nombre de esta cuenta?", packReading: "Leyendo el paquete...", packSent: "Compartidos {n} de {of}...", packDone: "Listo: {n} sonidos compartidos, {skip} ya estaban.", packReplaceQ: "Reemplaza a un paquete anterior: antes se borran sus {n} sonidos compartidos por esta cuenta.", packReplaced: "Se borraron {n} sonidos del paquete anterior.", packReplaces: "reemplaza al anterior", tipComOrigin: "Compartido en la comunidad por {name}. Licencia: {lic}.", comCredit: "Crédito: {c}",
  origF: "Origen", origAll: "Todo origen", origFacF: "Fábrica", origUserF: "Usuario", origUserT2: "Usuario · {u}",
  cmHearNeeds: "Trae o usa {list}: lo que escuchas usa lo de este equipo, así que puede sonar distinto.",
  usersMoved: "{n} sonido(s) USER en el equipo, {free} lugar(es) libre(s). Tus sonidos USER se listan, escuchan, editan y ponen en canciones en la pestaña Sonidos. Suelta aquí un .lnpsound o un patch Juno para agregarlo.",
  openSoundsUser: "Abrir mis sonidos USER", uToNoteFac: "Lugares 1-7: el preset se abre en la canción (Hecho lo conserva). 8-16: toca el preset tal cual." });
Object.assign(STR.en, { uEdBtn: "Edit", tipUEdit: "Edit this USER sound with the sound editor (it plays on track 1 while you edit). Save writes it to its USER place.",
  uEdTitle: "Editing {u}", uEdSave: "Save to {u}", tipUEdSave: "Write the changes to this USER place on the unit.", uEdDiscard: "Discard", tipUEdDiscard: "Forget the changes: the USER place stays as it was.",
  uEdNoSong: "No song uses it yet.", uEdLive: "Songs that play it and will sound the new way: {list}.", uEdCopy: "Songs with a copy of their own (not changed): {list}.",
  uEdSaveQ: "Save the changes to {u} ({name}) on the unit?", uEdOk: "{u} {name} saved." });
Object.assign(STR.es, { uEdBtn: "Editar", tipUEdit: "Edita este sonido USER con el editor de sonido (suena en la pista 1 mientras editas). Guardar lo escribe en su lugar USER.",
  uEdTitle: "Editando {u}", uEdSave: "Guardar en {u}", tipUEdSave: "Escribe los cambios en este lugar USER del equipo.", uEdDiscard: "Descartar", tipUEdDiscard: "Olvida los cambios: el lugar USER queda como estaba.",
  uEdNoSong: "Ninguna canción lo usa todavía.", uEdLive: "Canciones que lo tocan y van a sonar con el cambio: {list}.", uEdCopy: "Canciones con copia propia (no cambian): {list}.",
  uEdSaveQ: "¿Guardar los cambios en {u} ({name}) en el equipo?", uEdOk: "{u} {name} guardado." });
Object.assign(STR.en, { songMix: "In this song", songOnlyUser: "This place plays {u} {name} as it is now: the song keeps only its level and pan (and its pattern, on ARP MODE PAT). To change the sound, edit {u}: every song that plays it changes.",
  songOnlyFac: "This place plays the factory preset {name}: the song keeps only its level and pan (and its pattern, on ARP MODE PAT). To change the sound, save it as a USER sound and edit it there.",
  songEditUser: "Edit the sound ({u})", tipSongEditUser: "Open this USER sound in the Sounds tab, with the sound editor.", songToUserEdit: "Save as USER and edit", tipSongToUserEdit: "Copy it to a free USER place, then open it in the Sounds tab to edit it; this place plays that USER sound." });
Object.assign(STR.es, { songMix: "En esta canción", songOnlyUser: "Este lugar toca {u} {name} tal como está: la canción guarda solo su nivel y pan (y su patrón, con ARP MODE PAT). Para cambiar el sonido, edita {u}: cambian todas las canciones que lo tocan.",
  songOnlyFac: "Este lugar toca el preset de fábrica {name}: la canción guarda solo su nivel y pan (y su patrón, con ARP MODE PAT). Para cambiar el sonido, guárdalo como USER y edítalo ahí.",
  songEditUser: "Editar el sonido ({u})", tipSongEditUser: "Abre este sonido USER en la pestaña Sonidos, con el editor de sonido.", songToUserEdit: "Guardar como USER y editar", tipSongToUserEdit: "Lo copia a un lugar USER libre y lo abre en la pestaña Sonidos para editarlo; este lugar toca ese sonido USER." });
Object.assign(STR.en, { origComF: "Community" });
Object.assign(STR.es, { origComF: "Community" });
Object.assign(STR.en, { namesSongs: "Songs mode", namesBanks: "Banks mode", tipNames: "As GLO > SETUP NAMES on the unit: SONGS (setlist, songs) or BANKS (bank list, banks). Only the names change. From firmware 1.4.1 the editor reads it from the unit and changes it there too." });
Object.assign(STR.es, { namesSongs: "Modo canciones", namesBanks: "Modo bancos", tipNames: "Como GLO > SETUP NAMES en el equipo: SONGS (setlist, canciones) o BANKS (lista de bancos, bancos). Solo cambian los nombres. Desde el firmware 1.4.1 el editor lo lee del equipo y también lo cambia ahí." });
// ---- 2.0 (v5): the song's sounds in places and its own drums (song view; Web Developer, 17-Dec-2026)
Object.assign(STR.en, {
  v5Add: "Add sound", tipV5Add: "Chooses a sound (a preset or a USER sound) and puts it in the first empty place of the song.",
  v5NoSounds: "This song has no sounds yet. Add one, or drag a sound here.",
  v5Note: "The song plays its sounds in this order (up to 16). Each keeps its own level, pan, mute and pattern for this song; blank level or pan = the sound's own. Layer plays another sound of the list together with it. MODE PAT: the song's arpeggiator plays the pattern. The sound itself is edited with Edit. Drag a sound to move it (or onto another song to copy it). Save to FM-1 writes the song.",
  v5NoteOff: "The song plays its sounds in this order (up to 16), each with its own level, pan, mute and pattern for this song. Connect a unit to choose, hear or edit sounds. Save to FM-1 writes the song.",
  v5Level: "Level", v5Pan: "Pan", v5Mute: "Mute", v5Pat: "Pattern", v5Layer: "Layer", tipV5Layer: "Plays another sound of the list together with this one.", v5ModePat: "MODE PAT", tipV5ModePat: "The song's arpeggiator plays the pattern on this sound (at most 7 sounds per song).",
  v5Own: "own", v5Up: "Move up", v5Down: "Move down",
  v5RemoveQ: "Remove {name} from this song? Its place empties.", v5Full: "The song has 16 sounds: remove one first.", v5FullSong: "{name} has 16 sounds: remove one there first.",
  v5ReplaceQ: "Replace that sound in {name}?", v5Moved: "{name}: moved.", v5Copied: "{name}: copied to {song}.",
  v5NoArp: "Only 7 sounds of a song can use MODE PAT: turn it off on another first.",
  v5Hearing: "Hearing {name}: play the keys.", v5Live: "Playing on the unit. Done puts it back as it was. The unit shows its red unsaved mark meanwhile: do not hold SAVE there.",
  v5FacEditQ: "{name} is a factory preset. To edit it, it becomes a USER sound of its own that this place then plays. Continue?",
  v5AddFor: "Add a sound to the song", v5ChangeFor: "Change this sound", v5PickNote: "Pick a sound for this place: Use puts it there (its level, pan and pattern stay). Hear plays it on the unit first.",
  v5CatNote: "Drag a sound onto the list to add it, or onto a sound to replace it. Hear plays it on the unit first.", v5CopyDrums: "The drums too",
  v5DrumsNote: "The song's own drums: their kit, level, pan and mute are saved with the song. The groove is the one the song starts with.",
  v5Kit: "Kit", v5Groove: "Groove", v5Keys: "KEYS (no groove)", tipV5Groove: "The drum pattern the song plays.", v5GrooveEdit: "Edit grooves...", tipV5GrooveEdit: "Opens the Grooves tab: your USER 1-8 grooves are made there.",
});
Object.assign(STR.es, {
  v5Add: "Agregar sonido", tipV5Add: "Elige un sonido (un preset o un sonido USER) y lo pone en el primer lugar vacío de la canción.",
  v5NoSounds: "Esta canción aún no tiene sonidos. Agrega uno, o arrastra un sonido aquí.",
  v5Note: "La canción toca sus sonidos en este orden (hasta 16). Cada uno guarda su nivel, paneo, mute y patrón propios para esta canción; nivel o paneo en blanco = los del sonido. Layer toca otro sonido de la lista junto con este. MODE PAT: el arpegiador de la canción toca el patrón. El sonido mismo se edita con Editar. Arrastra un sonido para moverlo (o sobre otra canción para copiarlo). Guardar en el FM-1 escribe la canción.",
  v5NoteOff: "La canción toca sus sonidos en este orden (hasta 16), cada uno con su nivel, paneo, mute y patrón propios para esta canción. Conecta un equipo para elegir, escuchar o editar sonidos. Guardar en el FM-1 escribe la canción.",
  v5Level: "Nivel", v5Pan: "Paneo", v5Mute: "Mute", v5Pat: "Patrón", v5Layer: "Layer", tipV5Layer: "Toca otro sonido de la lista junto con este.", v5ModePat: "MODE PAT", tipV5ModePat: "El arpegiador de la canción toca el patrón en este sonido (máximo 7 sonidos por canción).",
  v5Own: "propio", v5Up: "Subir", v5Down: "Bajar",
  v5RemoveQ: "¿Quitar {name} de esta canción? Su lugar queda vacío.", v5Full: "La canción tiene 16 sonidos: quita uno primero.", v5FullSong: "{name} tiene 16 sonidos: quita uno ahí primero.",
  v5ReplaceQ: "¿Reemplazar ese sonido en {name}?", v5Moved: "{name}: movido.", v5Copied: "{name}: copiado a {song}.",
  v5NoArp: "Solo 7 sonidos de una canción pueden usar MODE PAT: apágalo en otro primero.",
  v5Hearing: "Escuchando {name}: toca las teclas.", v5Live: "Sonando en el equipo. Listo lo deja como estaba. Mientras tanto el equipo muestra su marca roja de sin guardar: no mantengas SAVE ahí.",
  v5FacEditQ: "{name} es un preset de fábrica. Para editarlo se convierte en un sonido USER propio que este lugar pasa a tocar. ¿Continuar?",
  v5AddFor: "Agregar un sonido a la canción", v5ChangeFor: "Cambiar este sonido", v5PickNote: "Elige un sonido para este lugar: Usar lo pone ahí (su nivel, paneo y patrón se quedan). Escuchar lo toca antes en el equipo.",
  v5CatNote: "Arrastra un sonido a la lista para agregarlo, o sobre un sonido para reemplazarlo. Escuchar lo toca antes en el equipo.", v5CopyDrums: "También la batería",
  v5DrumsNote: "La batería propia de la canción: su kit, nivel, paneo y mute se guardan con la canción. El groove es con el que parte la canción.",
  v5Kit: "Kit", v5Groove: "Groove", v5Keys: "KEYS (sin groove)", tipV5Groove: "El ritmo de batería que toca la canción.", v5GrooveEdit: "Editar grooves...", tipV5GrooveEdit: "Abre la pestaña Grooves: ahí se hacen tus grooves USER 1-8.",
});

// (2.0) sounds in places: the words of the 2.0 song view and its flows (a "$20" key replaces its 1.x namesake on a 2.0 unit: no tracks)
Object.assign(STR.en, {
  "pedHelp$20": { "SONG-": "previous song", "SONG+": "next song", "PART-": "previous song (= SONG-; no parts since 1.1)", "PART+": "next song (= SONG+)", TAP: "tap tempo", "PART#": "set place (CC value 0 = 1st; NOTE n..n+7 = places 1-8)", "SND-": "previous sound of the list", "SND+": "next sound of the list", LATCH: "hold the notes", "DR MUTE": "mute / unmute the drums", "ALL MUTE": "master mute: everything (0 = off)", PUNCH: "punch-in effect while held", END: "end the song on the bar", DROP: "drop the drums while held", STOP: "let go every sound still ringing (not the chosen one)" },
  "soundsNote$20": "A song has up to 16 sounds, in the order it plays them. Edit a sound and you hear it on the unit while you change it; Done puts the unit back as it was. Save to FM-1 writes the song with its sounds.",
  "soundsNoteOff$20": "A song has up to 16 sounds, in the order it plays them. To make or edit a sound, connect the unit or the emulator: you hear the sound on it while you edit.",
  "deleteSoundQ$20": "Remove sound {n} from the song? {uses}. Its place stays empty.",
  "notPlayed$20": "not played by this song", "usedBy$20": "used by {list}",
  "soundLive$20": "Playing on the unit. Done puts the unit back as it was. The unit shows its red unsaved mark meanwhile: do not hold SAVE there, or this sound goes into the song loaded on it.",
  "copyTracks$20": "Also the sound the song starts on",
  "dndTipPlace$20": "Drag it onto another sound to swap places (Ctrl/Cmd: copy), or onto a song of the lists to copy it there",
  "tipPlaceHear$20": "Play this sound on the unit (given back on Stop); nothing is sent",
  "dndMoved$20": "Sound {a} moved to place {b}. Save to FM-1 writes it.",
  "tipFm6Hear$20": "Play this voice on the unit (FM6) without writing it. Done or Discard gives the sound back.",
  "fm6PickNote$20": "Tick the voices you want: each becomes a USER sound, ready to play, and its voice goes to the next free place of the FM6 bank (change it in its list). Press Hear to play one on the unit before writing it; play the keys to hear it.",
  "fm6HearOn$20": "Hear with", "tipFm6Track$20": "The player the voices sound on while you choose.", "fm6StopHear$20": "Stop (give the sound back)",
  "fm6Hear$20": "{name}: play the keys.",
  "junoPickNote$20": "Hear a patch first (it plays on the unit as the USER sound would), then tick the ones you want.",
  "sbNote$20": "Factory presets and USER sounds ({u} of {n} USER places used) in one list. Hear plays a sound on the unit without writing anything.",
  "tipUEdit$20": "Edit this USER sound with the sound editor (you hear it on the unit while you edit). Save writes it to its USER place.",
  "tipDone$20": "Keep your changes in the song and give the unit back as it was.",
  "uToNote$20": "The song plays this USER sound as it is, with the level and pan of its place.",
  "uToNoteFac$20": "The song plays the preset as it is; make it a USER sound to edit it.",
  "tipUToPlace$20": "A place of the song's list, or the first empty one.",
  "uToNoRoom$20": "{name} has {m} empty place(s) for {n} sounds: choose an earlier place or another song.",
  preOf: "Start from a preset...", facNoSet: "{d} needs a sample set this unit does not have: install the set first (Library).", uToFirstEmpty: "First empty place", uToNote5: "The song plays this USER sound as it is, with the level, pan and pattern of its place.",
  uToOk5: "Put at position {list} of {name}. Save to FM-1 writes it.",
  tipImportSong5: "Add the sounds of a .lnpsound file to this song: each becomes a USER sound in a free USER place of the unit. You can also drop the file on the list.",
  v5ImportNeedsUnit: "Connect a unit (or the emulator) to add sounds from a file: each becomes a USER sound.",
  v5ImportDrums: "The drums are the song's own: the drums in the file were not taken.",
  "helpText$20": ["Connect: a unit by USB (Chrome or Edge), the emulator in another tab, or the demo.", "Read: the editor reads the set, the songs, the grooves and the pedal map.", "Edit here. Nothing changes on the unit until you press Save to FM-1.", "Save to FM-1: only what changed is written, with the music stopped. Songs first, then the set.", "Download file keeps the set and the songs on your computer, to edit them offline or load them on another unit.", "Sounds (in each song): the song plays a list of up to 16 sounds, in order; the unit shows the first ones and SELECT goes to the previous or next one (ALGORITHM changes the tempo). Each sound keeps its own level, pan, mute, pattern and LAYER partner for this song. Edit a sound while you hear it on the unit; Done leaves the unit as it was.", "Drums (in each song): every song has its own drums: kit, level, pan, mute and groove. They are not one of the sounds.", "Add a sound from the Add button, drag it from the Sounds tab, or drop a .lnpsound file on the list. USER sounds are edited once and every song that plays them follows.", "Backup (tab): everything on the unit in one file (sounds, samples and settings too), and restore it later to this or another unit."],
});
Object.assign(STR.es, {
  "pedHelp$20": { "SONG-": "canción anterior", "SONG+": "canción siguiente", "PART-": "canción anterior (= SONG-; sin partes desde 1.1)", "PART+": "canción siguiente (= SONG+)", TAP: "tap tempo", "PART#": "lugar del set (CC valor 0 = el 1º; NOTE n..n+7 = lugares 1-8)", "SND-": "sonido anterior de la lista", "SND+": "sonido siguiente de la lista", LATCH: "mantener las notas", "DR MUTE": "silenciar / activar la batería", "ALL MUTE": "silencio general: todo (0 = apagado)", PUNCH: "efecto punch-in mientras se pisa", END: "terminar la canción en el compás", DROP: "sacar la batería mientras se pisa", STOP: "soltar todos los sonidos que siguen sonando (menos el elegido)" },
  "soundsNote$20": "Una canción tiene hasta 16 sonidos, en el orden en que los toca. Al editar un sonido lo escuchas en el equipo mientras lo cambias; Listo deja el equipo como estaba. Guardar en el FM-1 escribe la canción con sus sonidos.",
  "soundsNoteOff$20": "Una canción tiene hasta 16 sonidos, en el orden en que los toca. Para crear o editar un sonido, conecta el equipo o el emulador: lo escuchas ahí mientras lo editas.",
  "deleteSoundQ$20": "¿Quitar el sonido {n} de la canción? {uses}. Su lugar queda vacío.",
  "notPlayed$20": "esta canción no lo toca", "usedBy$20": "lo usa {list}",
  "soundLive$20": "Sonando en el equipo. Listo deja el equipo como estaba. Mientras tanto el equipo muestra su marca roja de sin guardar: no mantengas SAVE ahí, o este sonido quedará en la canción cargada en el equipo.",
  "copyTracks$20": "También el sonido con el que parte la canción",
  "dndTipPlace$20": "Arrástralo sobre otro sonido para intercambiarlos (Ctrl/Cmd: copiar), o a una canción de las listas para copiarlo allá",
  "tipPlaceHear$20": "Tocar este sonido en el equipo (se devuelve al detener); no se envía nada",
  "dndMoved$20": "Sonido {a} movido al lugar {b}. Guardar en el FM-1 lo escribe.",
  "tipFm6Hear$20": "Toca esta voz en el equipo (FM6) sin escribirla. Al terminar o descartar se devuelve el sonido.",
  "fm6PickNote$20": "Marca las voces que quieras: cada una queda como sonido USER, listo para tocar, y su voz va al siguiente espacio libre del banco FM6 (cámbialo en su lista). Aprieta Escuchar para tocar una en el equipo antes de escribirla; toca las teclas para oírla.",
  "fm6HearOn$20": "Escuchar con", "tipFm6Track$20": "El reproductor donde suenan las voces mientras eliges.", "fm6StopHear$20": "Detener (devolver el sonido)",
  "fm6Hear$20": "{name}: toca las teclas.",
  "junoPickNote$20": "Primero escucha un parche (suena en el equipo tal como quedaría el sonido USER) y después marca los que quieras.",
  "sbNote$20": "Presets de fábrica y sonidos USER ({u} de {n} lugares USER ocupados) en una sola lista. Escuchar lo toca en el equipo sin escribir nada.",
  "tipUEdit$20": "Edita este sonido USER con el editor de sonido (lo escuchas en el equipo mientras editas). Guardar lo escribe en su lugar USER.",
  "tipDone$20": "Guarda tus cambios en la canción y deja el equipo como estaba.",
  "uToNote$20": "La canción toca este sonido USER tal como está, con el nivel y paneo de su lugar.",
  "uToNoteFac$20": "La canción toca el preset tal cual; hazlo sonido USER para editarlo.",
  "tipUToPlace$20": "Un lugar de la lista de la canción, o el primero vacío.",
  "uToNoRoom$20": "{name} tiene {m} lugar(es) vacío(s) para {n} sonidos: elige un lugar anterior u otra canción.",
  preOf: "Partir de un preset...", facNoSet: "{d} necesita un set de samples que este equipo no tiene: instala primero el set (Biblioteca).", uToFirstEmpty: "Primer lugar vacío", uToNote5: "La canción toca este sonido USER tal como está, con el nivel, paneo y patrón de su lugar.",
  uToOk5: "Puesto en la posición {list} de {name}. Guardar en el FM-1 lo escribe.",
  tipImportSong5: "Agrega a esta canción los sonidos de un archivo .lnpsound: cada uno queda como sonido USER en un lugar USER libre del equipo. También puedes soltar el archivo sobre la lista.",
  v5ImportNeedsUnit: "Conecta un equipo (o el emulador) para agregar sonidos desde un archivo: cada uno queda como sonido USER.",
  v5ImportDrums: "La batería es propia de la canción: no se tomó la batería del archivo.",
  "helpText$20": ["Conecta: un equipo por USB (Chrome o Edge), el emulador en otra pestaña, o la demo.", "Leer: el editor lee el set, las canciones, los grooves y la pedalera.", "Edita aquí. Nada cambia en el equipo hasta que presiones Guardar en el FM-1.", "Guardar en el FM-1: se escribe solo lo que cambió, con la música detenida. Primero las canciones, después el set.", "Descargar archivo deja el set y las canciones en tu computador, para editarlos sin conexión o cargarlos en otro equipo.", "Sonidos (en cada canción): la canción toca una lista de hasta 16 sonidos, en orden; el equipo muestra los primeros y SELECT va al sonido anterior o siguiente (ALGORITHM cambia el tempo). Cada sonido guarda su nivel, paneo, mute, patrón y pareja LAYER propios para esta canción. Edita un sonido mientras lo escuchas en el equipo; Listo deja el equipo como estaba.", "Batería (en cada canción): cada canción tiene su propia batería: kit, nivel, paneo, mute y groove. No es uno de los sonidos.", "Agrega un sonido con el botón Agregar, arrástralo desde la pestaña Sonidos, o suelta un archivo .lnpsound sobre la lista. Los sonidos USER se editan una vez y todas las canciones que los tocan lo siguen.", "Respaldo (pestaña): todo lo del equipo en un archivo (también sonidos, samples y ajustes), para restaurarlo después en este u otro equipo."],
});

// (2.0, 0.30.1) more "$20" variants: no parts, no sounds 1-7 / 8-16, no tracks (text only: the 1.x wording is untouched)
Object.assign(STR.en, {
  "tipRead$20": "Bring the songs and setlist from the unit into the editor. Changes not saved yet are replaced.",
  "tipSend$20": "Write your changes (songs, setlist, pedals) to the unit. Only what changed is written.",
  "tipSave$20": "Download the songs and setlist you see here in a .json file on this computer, to keep working later or to share them. Sounds, samples and settings are not in it: for everything, use Backup.",
  "tipTabSet$20": "Your songs, the order you play them in (setlist), and each song's sounds and drums.",
  "mvHave$20": "From the {from}, {at}: {n} songs, the setlist, grooves, pattern bank, sounds; samples: {smp}.",
  "mvConfirm$20": "Replace the songs, setlist, grooves, pattern bank and sounds of this {to} with the {from}'s?",
  "bkText$20": "Saves everything on the unit in one file on this computer: songs, setlist, grooves, pedals and the remote's map, your sound presets and favourites, the FM6 bank, the SYN kits, the samples USR1-USR3 and the settings.",
  "patRefSound$20": "Any of the 16 places can play a pattern: choose it in the song's list (PATTERN column; MODE PAT for at most 7 sounds).",
});
Object.assign(STR.es, {
  "tipRead$20": "Trae al editor las canciones y el setlist del equipo. Los cambios aún no guardados se reemplazan.",
  "tipSend$20": "Escribe tus cambios (canciones, setlist, pedalera) en el equipo. Solo se escribe lo que cambió.",
  "tipSave$20": "Descarga las canciones y el setlist que ves aquí en un archivo .json en este computador, para seguir después o compartirlos. No lleva sonidos, samples ni ajustes: para todo, usa Respaldo.",
  "tipTabSet$20": "Tus canciones, el orden en que las tocas (setlist) y los sonidos y la batería de cada una.",
  "mvHave$20": "Del {from}, {at}: {n} canciones, setlist, grooves, banco de patrones, sonidos; samples: {smp}.",
  "mvConfirm$20": "¿Reemplazar las canciones, setlist, grooves, banco de patrones y sonidos de este {to} con los del {from}?",
  "bkText$20": "Guarda todo lo del equipo en un archivo en este computador: canciones, setlist, grooves, pedalera y mapa del remoto, tus presets de sonido y favoritos, el banco FM6, los kits SYN, los samples USR1-USR3 y los ajustes.",
  "patRefSound$20": "Cualquiera de los 16 lugares puede tocar un patrón: elígelo en la lista de la canción (columna PATRÓN; MODE PAT en 7 sonidos como máximo).",
});

Object.assign(STR.en, { pageCap: "{t} {i}/{n} · K1 TO K{k}" });
Object.assign(STR.en, { sgMore: "MORE", sgFenv: "ENV FLT", sgOwn: "MORE", gMore: "More", gFenv: "Filter envelope", gOwn: "More", opsOn: "OPERATORS", sgArp: "ARP", sgVoice: "VOICE", sgSlicer: "SLICER", sgFx: "EFFECTS", sgMix: "LEVEL", sgAt: "TOUCH", backTo: "◀ {w}", backSong: "SONG", dropDone: "Sound dropped.", backSet: "SET", arpModeT: "Arpeggiator mode: click to choose" });
Object.assign(STR.en, { noEnv: "{e} USES ITS OPERATOR ENVELOPES" });
Object.assign(STR.es, { noEnv: "{e} USA LAS ENVOLVENTES DE SUS OPERADORES" });
Object.assign(STR.es, { pageCap: "{t} {i}/{n} · K1 A K{k}" });
Object.assign(STR.es, { sgMore: "MÁS", sgFenv: "ENV FLT", sgOwn: "MÁS", gMore: "Más", gFenv: "Envolvente del filtro", gOwn: "Más", opsOn: "OPERADORES", sgArp: "ARP", sgVoice: "VOZ", sgSlicer: "SLICER", sgFx: "EFECTOS", sgMix: "NIVEL", sgAt: "TOQUE", backTo: "◀ {w}", backSong: "CANCIÓN", dropDone: "Sonido soltado.", backSet: "SET", arpModeT: "Modo del arpegiador: clic para elegir" });
Object.assign(STR.en, {
  lpTitle: "The song", lpSong: "Song", lpFree: "free", lpHint: "Drag a sound to a place ({n}/16).", lpDrumsT: "The drums are the song's own: set them in the song's Drums card.",
});
Object.assign(STR.es, {
  lpTitle: "La canción", lpSong: "Canción", lpFree: "libre", lpHint: "Arrastra un sonido a un lugar ({n}/16).", lpDrumsT: "La batería es propia de la canción: se ajusta en la tarjeta Batería de la canción.",
});
Object.assign(STR.en, { crumbSnd: "{song} · SOUND {n} OF {m}", crumbUser: "USER {u}", sndNameT: "Click to rename the sound.", saveTo: "Save to {u}", closeSnd: "Close" });
Object.assign(STR.es, { crumbSnd: "{song} · SONIDO {n} DE {m}", crumbUser: "USER {u}", sndNameT: "Clic para renombrar el sonido.", saveTo: "Guardar en {u}", closeSnd: "Cerrar" });
Object.assign(STR.en, { kbBtn: "KEYBOARD", tipKb: "Show or hide the piano keyboard to play the sounds.", kindAll: "ALL", tipKindChip: "Show only this type of sound (again: all).", lpPlace: "Place {n}" });
Object.assign(STR.es, { kbBtn: "TECLADO", tipKb: "Mostrar u ocultar el teclado de piano para tocar los sonidos.", kindAll: "TODOS", tipKindChip: "Mostrar solo este tipo de sonido (otra vez: todos).", lpPlace: "Lugar {n}" });

// (2.0 iteration 5) the Sounds tab's cards: selection, actions above, "IN n SONGS" only when used
Object.assign(STR.en, { kindAdd: "+ TYPE", cardHear: "Hear", cardStop: "Playing", inSong1: "IN 1 SONG", inSongN: "IN {n} SONGS", sbDelete: "Delete", sbActs: "Actions on the selected sounds",
  sbCardKeys: "Click selects (Ctrl or Shift: several) · double click edits.", tipKindFixed: "A factory preset: its category is fixed." });
Object.assign(STR.es, { kindAdd: "+ TIPO", cardHear: "Escuchar", cardStop: "Sonando", inSong1: "EN 1 CANCIÓN", inSongN: "EN {n} CANCIONES", sbDelete: "Borrar", sbActs: "Acciones sobre los sonidos elegidos",
  sbCardKeys: "Clic elige (Ctrl o Mayús: varios) · doble clic edita.", tipKindFixed: "Un preset de fábrica: su categoría es fija." });

Object.assign(STR.en, { "quant$20": "QUANT (a song asked for while playing comes on the bar)" });
Object.assign(STR.es, { "quant$20": "QUANT (la canción pedida mientras suena entra en el compás)" });
Object.assign(STR.en, { noAnswer: "The unit did not answer (command {n}). Check the USB cable and that no other program (a DAW, another browser tab) is using the unit's MIDI port, then press Read to check what reached it." });
Object.assign(STR.es, { noAnswer: "El equipo no respondió (comando {n}). Revisa el cable USB y que ningún otro programa (un DAW u otra pestaña del navegador) esté usando el puerto MIDI del equipo; luego pulsa Leer para ver qué llegó." });
Object.assign(STR.en, { armPatSong: "Shown as PAT because this place is MODE PAT in the song. The sound's own ARP MODE is not changed.", armPatSongS: "PAT: from the song", patOn5: "This place plays the pattern with the song's own arpeggiator (MODE PAT). Pick the pattern below.", patOff5: "MODE PAT is off for this place: a pattern is stored but does not sound until it is on." });
Object.assign(STR.es, { armPatSong: "Se muestra PAT porque este lugar está en MODE PAT en la canción. El ARP MODE propio del sonido no cambia.", armPatSongS: "PAT: de la canción", patOn5: "Este lugar toca el patrón con el arpegiador propio de la canción (MODE PAT). Elige el patrón abajo.", patOff5: "MODE PAT está apagado en este lugar: el patrón queda guardado pero no suena hasta encenderlo." });
Object.assign(STR.en, { sendSoundOpen: "Close the sound editor before saving: the unit reloads the song and the open sound would change under your edits." });
Object.assign(STR.es, { sendSoundOpen: "Cierra el editor de sonido antes de guardar: el equipo recarga la canción y el sonido abierto cambiaría bajo tus ediciones." });
// 0.31.5 (QA 0.31.0 leftovers)
Object.assign(STR.en, {
  v5NoArpPat: "Only 7 sounds of a song can use MODE PAT: the pattern is kept, but this place plays it only once MODE PAT is on (turn it off on another sound first).",
  patOff5n: "MODE PAT is off for this place. Pick a pattern below and it turns on.",
  grooveGrid: "Groove {n} grid",
  noAnsDo: "The unit did not answer (command {n}: {w}). Check the USB cable and that no other program (a DAW, another browser tab) is using the unit's MIDI port, then press Read to check what reached it.",
  noAnsW1: "reading the unit's information", noAnsW34: "listing what the unit holds", noAnsW36: "writing a song or bank", noAnsW31: "changing a sound parameter", noAnsW29: "reading a sound",
  sedWaitSend: "Saving to the unit: your sound changes wait for it and go right after.",
});
Object.assign(STR.es, {
  v5NoArpPat: "Solo 7 sonidos de una canción pueden usar MODE PAT: el patrón queda guardado, pero este lugar lo toca solo cuando MODE PAT esté encendido (apágalo antes en otro sonido).",
  patOff5n: "MODE PAT está apagado en este lugar. Elige un patrón abajo y se enciende.",
  grooveGrid: "Cuadrícula del Groove {n}",
  noAnsDo: "El equipo no respondió (comando {n}: {w}). Revisa el cable USB y que ningún otro programa (un DAW u otra pestaña del navegador) esté usando el puerto MIDI del equipo; luego pulsa Leer para ver qué llegó.",
  noAnsW1: "leyendo la información del equipo", noAnsW34: "listando lo que guarda el equipo", noAnsW36: "escribiendo una canción o un banco", noAnsW31: "cambiando un parámetro del sonido", noAnsW29: "leyendo un sonido",
  sedWaitSend: "Guardando en el equipo: tus cambios del sonido esperan y salen justo después.",
});
