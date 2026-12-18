typedef struct { const char *lab; const char *name; uint8_t param; uint8_t show; uint16_t col; } yei_knob_t;
  /* lab: 3-letter label; name: long; param: P_xxx index (P_E0..P_E7 or track params like P_LD_FLT, P_LRATE, P_GLIDE, P_LEVEL, P_ED_FLT); show 0 = 0.0-10.0, 1 = enum names, 2 = signed; col RGB565, 0 = page colour */
typedef struct { const char *name; uint16_t col; yei_knob_t k[8]; } yei_page_t;
typedef struct { const char *name; uint32_t col; } yei_pad_t;   /* pad LED colour 0xRRGGBB */
typedef struct yei_panel {
    uint8_t engi; const char *logo; const char *model; uint16_t band, band2, seg;
    yei_page_t pg[3]; yei_pad_t pad[16];
    void (*pad_press)(int i);  /* SWITCHES layer pads 0..15 (0 = KNOBS and 2 = GROUP are the framework's, never passed) */
    int  (*pad_lit)(int i);
    void (*seq_btn)(int which, int held); /* 0 SEQ, 1 SEQ PLAY: synth functions (may be 0) */
} yei_panel_t;
extern const yei_panel_t YEI_P106, YEI_PMONO, YEI_PFIVE, YEI_PCOMBO;
const yei_panel_t *yei_panel_for(uint8_t engi);
