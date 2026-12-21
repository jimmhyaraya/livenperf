THE SCREEN'S LANGUAGES (TRAWUN; the VIBE when built with them)

English, German, Spanish, French, Italian, Japanese, Korean, Portuguese (Brazil), Russian, Chinese (simplified).
Chosen in GLO > LANGUAGE, the last page. First drafts made by AI: the lines a native musician should check end in "?"
(third column of lang/*.tsv); none has been checked by a native speaker yet.

HOW IT WORKS
The firmware stays in English inside. A text is translated where it is drawn (lnp_i18n.c stands in front of the SDK's
vg_text); what is not in the table stays in English. MIDI, SysEx, a controller's display and the web editor: English.
Names of presets, banks, kits and grooves are never translated (VR() marks them).
The choice is in its own file, lang.cfg, never in the flash image.

BUILD
LNP_LANG 0: none (the VIBE's public .wasm). 1: the Latin and Cyrillic alphabets. 2: all (the default on Linux).
VIBE:  VIBE_CFLAGS=-DLNP_LANG=2 sh tools/build_vibe.sh

CHANGE A TEXT
1. lang/catalog.tsv: the English text exactly as drawn, the room it has (font:pixels), where it is.
   %d a number, %s a name, %t another text of the table; "SPACE@KEY": the word SPACE in the context KEY (LGC()).
2. lang/<code>.tsv: "long | short | shorter": the first that fits is used. {SAVE}: a printed control's name.
3. sh tools/gen_i18n_fonts.sh; python3 tools/gen_i18n.py       (writes lnp_i18n_data.h; needs Pillow)
   python3 tools/gen_i18n.py --check es                        (one language: missing, too wide, wildcards)

TESTS (tests/)
build_census.sh, then: lang_page.mjs (the LANGUAGE page), census_i18n.mjs (walks the screens in every language),
check_i18n.py (its log: texts cut, over others or out of their box), compare.mjs (two builds: pictures, sound, time).
The letters: Roboto Condensed and Noto Sans, SIL Open Font License 1.1 (OFL-1.1.txt).
