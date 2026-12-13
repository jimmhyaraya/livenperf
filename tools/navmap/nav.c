/* navigation map: every screen reached from the stage screen, each button tried (fork per action) */
#include "editor_host.c"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void press(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; frames(3); fm1_in.buttons &= ~(1u << panel.btn[b]); frames(3); }
static void hold(uint32_t b, uint32_t ms) { uint32_t t0 = fm1_ms; fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; while (fm1_ms - t0 < ms) frames(1); fm1_in.buttons &= ~(1u << panel.btn[b]); frames(3); }
static void sel(int d) { encs[panel.enc[EN_SELECT]] += d; frames(3); }
static void png(const char *p){FILE*f=fopen(p,"wb");fprintf(f,"P6 240 240 255\n");for(unsigned i=0;i<57600;i++){uint16_t q=swap16(screen[i]);uint8_t c[3]={(uint8_t)((q>>11)*255/31),(uint8_t)(((q>>5)&63)*255/63),(uint8_t)((q&31)*255/31)};fwrite(c,1,3,f);}fclose(f);}
static void sid(char *b)
{
    const char *dr = is_drum(TSEL) ? " (DR)" : "";
    if (ui.menu) { strcpy(b, "MENU"); return; }
    if (vis_on) { strcpy(b, "VISUALIZER"); return; }
    if (lnp_stage) {
        if (lnp_ask) strcpy(b, "NOT SAVED (ask)");
        else if (lnp_show_list) strcpy(b, "SHOW SETLIST");
        else if (lnp_pick) strcpy(b, lnp_show ? "SHOW STAGE LAYER" : "STAGE LAYER");
        else strcpy(b, lnp_show ? "SHOW STAGE" : "STAGE");
        return;
    }
    if (ui.home) { sprintf(b, "TRACKS%s", dr); return; }
    if (on_drum_page()) { sprintf(b, "DRUMS %s", drum_page == 0 ? "GRID" : drum_page == 1 ? "KIT" : "SOUND"); return; }
    {
        const page_t *pg = cur_page();
        if (pg->scope == SC_ENGINE) sprintf(b, "EDIT %u%s", (unsigned)(pg->id[0] != P_E0) + 1u, dr);
        else if (pg->fam == FAM_EDIT && !strcmp(pg->title, "FILTER")) sprintf(b, "EDIT FILTER%s", dr);
        else if (pg->fam == FAM_SAVE || pg->scope == SC_GLOBAL) sprintf(b, "%s", pg->title);
        else sprintf(b, "%s%s", pg->title, dr);
    }
}
static const char *AN[] = {"HOME", "SAVE", "SEQ", "EDIT", "GLO", "ENV", "LFO", "FX", "SEL", "ARP", "SELECT +", "HOME hold", "HOME hold 3 s", "OCT+", "ALGORITHM: DR", "ALGORITHM: T1"};
#define NA (sizeof AN / sizeof *AN)
static void act(uint32_t a)
{
    static const uint8_t BT[] = {B_HOME, B_SAVE, B_SEQ, B_EDIT, B_GLO, B_ENV, B_LFO, B_FX, B_SCL, B_ARP};
    if (a < 10) press(BT[a]);
    else if (a == 10) sel(1);
    else if (a == 11) hold(B_HOME, 1000);
    else if (a == 12) hold(B_HOME, 3300);
    else if (a == 13) press(B_OCTUP);
    else if (a == 14) track_select(TRK_DRUM);
    else track_select(0);
    frames(30);
}
static void setup(void)
{
    uint32_t k;
    harness_init();
    settings.palette = 1; palette_set(1);              /* (the default: AMBER, LIVEnPERF's identity) */
    frames(200);
#ifndef NAV_NOPARTS
    lnp_parts_on = 1;                                  /* (the annex shows every screen: the parts shown, 0.7+) */
#endif
    for (k = 0; k < 3; k++) { song.g[G_BPM] = (int16_t)(90 + 8 * k); lnp_put(k, 1); lnp_load_now(k); }
    for (k = 0; k < 3; k++) {                          /* (named songs, as in the manual's diagram) */
        static const char *const NM[3] = {"OPENER", "RIVER", "NEON"};
        lnp_load_now(k); lnp_nm_sync(); memset(lnp_nm, ' ', 12); memcpy(lnp_nm, NM[k], strlen(NM[k])); lnp_put_hdr(k);
    }
    lnp_set.n = 3; for (k = 0; k < 3; k++) lnp_set.slot[k] = (uint8_t)k;
    lnp_set_touch(); lnp_set_save();
    lnp_load_now(0);
    memcpy(lnp_scn[0].name, "INTRO", 5);              /* (named parts: the band reads INTRO / VERSE) */
    lnp_scn[1] = lnp_scn[0]; lnp_scn[1].used = LNP_SCN_USED; lnp_scn[1].snd[0] = 2; lnp_scn[1].col = 2;
    memcpy(lnp_scn[1].name, "VERSE", 5); lnp_set_touch(); lnp_set_save();
    lnp_scene_apply(0, 1);
    frames(100);
    ui.home = 0; lnp_stage = 1; song.sel = 0; frames(20);
}
/* usage: nav PATH (actions, comma separated, may be empty) -> for each action: "a<TAB>id" lines, shots/try_<a>.ppm;
 * and "here<TAB>id", shots/here.ppm */
int main(int argc, char **argv)
{
    char me[40];
    setup();
    if (argc > 1 && argv[1][0]) {
        char *p = argv[1];
        while (*p) { act((uint32_t)strtoul(p, &p, 10)); if (*p == ',') p++; }
    }
    sid(me);
    ui.msg_t = 0; ui.force = 1; frames(3); png("shots/here.ppm");
    printf("here\t%s\n", me);
    fflush(stdout);
    for (uint32_t a = 0; a < NA; a++) {
        pid_t pid = fork();
        if (pid == 0) {
            char to[40], fn[64];
            act(a);
            sid(to);
            ui.msg_t = 0; ui.force = 1; frames(3);
            snprintf(fn, sizeof fn, "shots/try_%u.ppm", a);
            png(fn);
            printf("%u\t%s\n", a, to);
            fflush(stdout);
            _exit(0);
        }
        waitpid(pid, 0, 0);
    }
    return 0;
}
