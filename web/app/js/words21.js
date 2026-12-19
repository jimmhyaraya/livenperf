// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion: the words of 2.1 (spec v21/spec-nav-2.1, Jim 2026-12-18). The unit says PRESET (was SOUND), BANK
// (was SONG) and BANK ORDER (was SETLIST), one word each; "a bank can be a song" is said once (tour, BANK ORDER). With a
// 2.1 unit (or the last one seen was), these texts take the place of the older ones; everything else stays.
const EN = {
  tour1: "Your phone beside the FM-1: the bank list and lyrics on stage, performance controls, rehearsal recordings and an automatic backup. The FM-1 always leads the show: if the phone goes, the music goes on.",
  tour3: "STAGE: bank, preset, what comes next and lyrics. PERFORM: FILTER, SPACE, DUST, PUNCH, DROP, LATCH, DRUMS and END. REC: record the rehearsal and tune. SET: the bank list and the banks (a bank can be a song). BACKUP: the last 30 versions of your FM-1, kept on this device.",
  recSub: "Records the FM-1's USB audio, with a marker at each bank. Kept on this phone; nothing is sent to the FM-1.",
  stageOff: "Connect the FM-1 to follow it here: bank, preset, lyrics and next bank.",
  noLyrics: "No lyrics for this bank. Add them in SET > the bank > Lyrics and notes.",
  sound: "PRESET", nextSong: "NEXT BANK", noSongOn: "No bank loaded on the FM-1.",
  lyrOrphan: "These lyrics were written for {name}, and this place now holds another bank. They are not shown on STAGE until you decide.",
  lyrAdopt: "They belong to this bank",
  lyrAmbig: "Lyrics exist for this name, but two banks share it. Give the banks different names to link them.",
  lyrDup: "Another bank has the same name. Different names keep the lyrics safe if a bank moves.",
  lyrHeld: "Lyrics held back: they may belong to another bank. Check them in SET.",
  setlist: "BANK ORDER", setSub: "THE ORDER OF BANKS FOR A SHOW", songsN: "{n} banks", songs1: "1 bank",
  emptySet: "The bank list is empty. Add banks from the library.", library: "Library (banks not in the list)", song: "Bank",
  notesHint: "Kept on this phone and in shared files. The FM-1 does not store them. The lyrics follow the bank by its name.",
  bank: "banks {a}-{b}", setObj: "bank list",
  restoreAsk: "Write this backup's banks and bank list to the FM-1? What is on the FM-1 now is kept as a backup first.",
  restoreSounds: "Also presets and samples",
  shareSet: "Share the bank list (file)", openSet: "Open a bank list file",
  openAsk: "Replace the bank list and banks in the app with this file? Your pedal and MIDI maps stay. Nothing is sent until SEND.",
  badFile: "This file is not a LIVEnPERF bank list or backup.",
  about: "Prepare the show on the phone: the bank list, the banks, lyrics, and an automatic backup of the FM-1 on every connection. In SHOW the FM-1 saves nothing, so nothing here can change the show.",
  pfPrev: "PRESET −", pfNext: "PRESET +", demoNextSong: "BANK +", demoSound: "PRESET +", slotName: "BANK {n}", slotShort: "B",
};
const ES = {
  tour1: "Tu teléfono junto al FM-1: el BANK ORDER y las letras en el escenario, controles de interpretación, grabaciones del ensayo y respaldo automático. El FM-1 siempre manda en el show: si el teléfono falla, la música sigue.",
  tour3: "ESCENARIO: banco, preset, lo que sigue y letra. PERFORM: FILTER, SPACE, DUST, PUNCH, DROP, LATCH, DRUMS y END. GRABAR: graba el ensayo y afina. SET: el BANK ORDER y los bancos (un banco puede ser una canción). RESPALDO: las últimas 30 versiones de tu FM-1, guardadas en este equipo.",
  recSub: "Graba el audio USB del FM-1, con una marca en cada banco. Queda en este teléfono; no se envía nada al FM-1.",
  stageOff: "Conecta el FM-1 para seguirlo aquí: banco, preset, letra y próximo banco.",
  noLyrics: "Este banco no tiene letra. Agrégala en SET > el banco > Letra y notas.",
  sound: "PRESET", nextSong: "PRÓXIMO BANCO", noSongOn: "No hay banco cargado en el FM-1.",
  lyrOrphan: "Esta letra se escribió para {name}, y ahora hay otro banco en esta posición. No se muestra en ESCENARIO hasta que decidas.",
  lyrAdopt: "Es de este banco",
  lyrAmbig: "Hay letra para este nombre, pero dos bancos lo comparten. Ponles nombres distintos para enlazarla.",
  lyrDup: "Otro banco tiene el mismo nombre. Con nombres distintos, la letra sigue segura si un banco se mueve.",
  lyrHeld: "Letra retenida: podría ser de otro banco. Revísala en SET.",
  setlist: "BANK ORDER", setSub: "EL ORDEN DE LOS BANCOS PARA UN SHOW", songsN: "{n} bancos", songs1: "1 banco",
  emptySet: "El BANK ORDER está vacío. Agrega bancos de la biblioteca.", library: "Biblioteca (bancos fuera de la lista)", song: "Banco",
  notesHint: "Se guardan en este teléfono y en los archivos compartidos. El FM-1 no las guarda. La letra sigue al banco por su nombre.",
  bank: "bancos {a}-{b}", setObj: "BANK ORDER",
  restoreAsk: "¿Escribir los bancos y el BANK ORDER de este respaldo en el FM-1? Antes se respalda lo que tiene ahora.",
  restoreSounds: "También presets y samples",
  shareSet: "Compartir el BANK ORDER (archivo)", openSet: "Abrir un archivo de BANK ORDER",
  openAsk: "¿Reemplazar el BANK ORDER y los bancos de la app con este archivo? Tus mapas de pedal y MIDI se mantienen. No se envía nada hasta ENVIAR.",
  badFile: "Este archivo no es un BANK ORDER ni un respaldo de LIVEnPERF.",
  about: "Prepara el show en el teléfono: el BANK ORDER, los bancos, las letras y un respaldo automático del FM-1 en cada conexión. En SHOW el FM-1 no guarda nada, así que nada de aquí puede cambiar el show.",
  pfPrev: "PRESET −", pfNext: "PRESET +", demoNextSong: "BANK +", demoSound: "PRESET +", slotName: "BANK {n}", slotShort: "B",
};
// the words before 2.1 for the keys only this file adds (the rest falls back to i18n.js)
export const OLD = { pfPrev: "SOUND −", pfNext: "SOUND +", demoNextSong: "SONG +", demoSound: "SOUND +", slotName: "SONG {n}", slotShort: "S", setSub: "" };
export const W21 = { en: EN, es: ES };
