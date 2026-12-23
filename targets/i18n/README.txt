THE SCREEN'S LANGUAGES (THE ORANGE PI BOX AND THE VIBE)

English, German, Spanish, French, Italian, Japanese, Korean, Portuguese (Brazil), Russian, Chinese (simplified).
Chosen in GLO > LANGUAGE, the last page. First drafts made by AI: the lines a native musician should check end in "?"
(third column of lang/*.tsv); none has been checked by a native speaker yet.

HOW IT WORKS
The firmware stays in English inside. A text is translated where it is drawn (lnp_i18n.c stands in front of the SDK's
vg_text); what is not in the table stays in English. MIDI, SysEx, a controller's display and the web editor: English.
Names of presets, banks, kits and grooves are never translated (VR() marks them).
The choice is in its own file, lang.cfg, never in the flash image.

A CONTROLLER (lnp_i18n_ctl, set by the host)
0 none. 1 the SMK-37: KNOB 1-4 are drawn K5-K8. 2 the Launchkey: that, ENTER and DATA PUSH are SAVE, RETURN is HOME, and the
quick start and the help are its own (lg_controls). In the sources and in lang/ the texts keep the VIBE's names.

BUILD
LNP_LANG 2: all (the default, on Linux and on the VIBE). 1: the Latin and Cyrillic alphabets. 0: none.
VIBE without them:  VIBE_CFLAGS=-DLNP_LANG=0 sh tools/build_vibe.sh

CHANGE A TEXT
1. lang/catalog.tsv: the English text exactly as drawn, the room it has (font:pixels), where it is.
   %d a number, %s a name, %t another text of the table; "SPACE@KEY": the word SPACE in the context KEY (LGC()).
2. lang/<code>.tsv: "long | short | shorter": the first that fits is used. {SAVE}: a printed control's name.
3. sh tools/gen_i18n_fonts.sh; python3 tools/gen_i18n.py       (writes lnp_i18n_data.h; needs Pillow)
   python3 tools/gen_i18n.py --check es                        (one language: missing, too wide, wildcards)

TESTS (tests/)
build_census.sh, then: lang_page.mjs (the LANGUAGE page), census_i18n.mjs (walks the screens in every language),
grid_pads.mjs (the VIBE's own pads on the GRID: steps 1-8 above, their lights, no key left down),
drums_off.mjs (a bank with its drums OFF: DRUMS OFF on STAGE, BANK and MIX, never MUTED),
red_line.mjs (what is not saved, said in red on STAGE and under SAVING by each device's own button; GROOVE's KNOB 3 and lights),
lk_keys.mjs (a Launchkey: no key drawn that its own button does, on any page; unplugged, they are back),
kits.mjs (2.5: the user's kits, copied, edited, named, saved, deleted; its pictures in every language),
check_i18n.py (its log: texts cut, over others or out of their box), compare.mjs (two builds: pictures, sound, time).
The letters: Roboto Condensed and Noto Sans, SIL Open Font License 1.1 (OFL-1.1.txt).
