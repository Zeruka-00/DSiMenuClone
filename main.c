#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>

/* ======================================================
 *  配置
 * ====================================================== */
#define PROJECT_NAME "DSiMenuClone"
#define APPS_DIR     "sdmc:/3DS/" PROJECT_NAME "/apps"
#define BGM_PATH     "sdmc:/3DS/" PROJECT_NAME "/bgm.pcm.raw"
#define TWL_MENU_TID 0x0004800453524C41ULL
#define SPLASH_FRAMES 120

/* ======================================================
 *  应用表
 * ====================================================== */
typedef struct {
    const char *label;
    const char *basename;
    bool        found;
    char        path[256];
} AppEntry;

#define APP_COUNT 6
static AppEntry g_apps[APP_COUNT] = {
    { "Camera",   "DSiCamera",      false, {0} },
    { "Music",    "DSiMusic",       false, {0} },
    { "Shop",     "DSiShop",        false, {0} },
    { "PictoChat","Pictochat",      false, {0} },
    { "Download", "DSDownloadPlay", false, {0} },
    { "Flipnote", "Flipnote",       false, {0} },
};

/* 8 个槽位：0..5 是上面 6 个应用，6=卡带槽，7=系统设置 */
#define SLOT_COUNT 8
static const char *g_slot_label[SLOT_COUNT] = {
    "Camera","Music","Shop","PictoChat","Download","Flipnote","Card","Settings"
};
static const u32 g_slot_color[SLOT_COUNT] = {
    0xE95C5CFF, 0x4A9EFFFF, 0xFFC832FF, 0x5CD05CFF,
    0xB07CFFFF, 0xFF8C3CFF, 0x8C8C8CFF, 0x5C5C5CFF
};

/* ======================================================
 *  图形全局
 * ====================================================== */
static C3D_RenderTarget *g_top;
static C3D_RenderTarget *g_bottom;
static C2D_TextBuf       g_textBuf;

/* ======================================================
 *  文件扫描
 * ====================================================== */
static bool find_app_file(const char *dir, const char *basename,
                          char *out, size_t out_size)
{
    const char *exts[2] = { ".nds", ".app" };
    for (int i = 0; i < 2; i++) {
        char tmp[256];
        snprintf(tmp, sizeof(tmp), "%s/%s%s", dir, basename, exts[i]);
        struct stat st;
        if (stat(tmp, &st) == 0 && S_ISREG(st.st_mode)) {
            strncpy(out, tmp, out_size - 1); out[out_size-1] = 0;
            return true;
        }
    }
    DIR *d = opendir(dir);
    if (!d) return false;
    bool ok = false;
    struct dirent *ent;
    while ((ent = readdir(d))) {
        if (ent->d_name[0] == '.') continue;
        char name_only[256];
        strncpy(name_only, ent->d_name, sizeof(name_only)-1);
        name_only[sizeof(name_only)-1] = 0;
        char *dot = strrchr(name_only, '.');
        if (!dot) continue;
        if (strcasecmp(dot, ".nds") != 0 && strcasecmp(dot, ".app") != 0) continue;
        *dot = 0;
        if (strcasecmp(name_only, basename) == 0) {
            char full[256];
            snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
            struct stat st;
            if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
                strncpy(out, full, out_size - 1); out[out_size-1] = 0;
                ok = true; break;
            }
        }
    }
    closedir(d);
    return ok;
}

static void scan_apps(void)
{
    for (int i = 0; i < APP_COUNT; i++)
        g_apps[i].found = find_app_file(APPS_DIR, g_apps[i].basename,
                                        g_apps[i].path, sizeof(g_apps[i].path));
}

/* ======================================================
 *  启动
 * ====================================================== */
static Result set_bootstrap_nds_path(const char *nds)
{
    mkdir("sdmc:/_nds", 0777);
    FILE *in  = fopen("sdmc:/_nds/nds-bootstrap.ini", "r");
    FILE *out = fopen("sdmc:/_nds/nds-bootstrap.ini.tmp", "w");
    if (!out) { if (in) fclose(in); return -1; }
    bool wrote = false;
    char line[512];
    if (in) {
        while (fgets(line, sizeof(line), in)) {
            if (strncmp(line, "NDS_PATH", 8) == 0) {
                fprintf(out, "NDS_PATH = %s\n", nds);
                wrote = true;
            } else fputs(line, out);
        }
        fclose(in);
    }
    if (!wrote) fprintf(out, "NDS_PATH = %s\n", nds);
    fclose(out);
    remove("sdmc:/_nds/nds-bootstrap.ini");
    rename("sdmc:/_nds/nds-bootstrap.ini.tmp", "sdmc:/_nds/nds-bootstrap.ini");
    return 0;
}

static Result launch_nds(const char *nds)
{
    if (R_FAILED(set_bootstrap_nds_path(nds))) return -1;
    return NS_LaunchTitle(TWL_MENU_TID, 0, NULL);
}

static Result launch_gamecard(void)
{
    return NS_LaunchTitle(0, 0, NULL);
}

static Result launch_slot(int slot)
{
    if (slot < 0 || slot >= SLOT_COUNT) return -1;
    if (slot < APP_COUNT) {
        if (!g_apps[slot].found) return -1;
        return launch_nds(g_apps[slot].path);
    }
    if (slot == 6) return launch_gamecard();
    return -1; /* 系统设置：永远报错 */
}

/* ======================================================
 *  UI
 * ====================================================== */
static void txt(const char *s, float x, float y, float scale, u32 color)
{
    C2D_Text t;
    C2D_TextParse(&t, g_textBuf, s);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_AlignCenter | C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

static void ui_init(void)
{
    g_textBuf = C2D_TextBufNew(8192);
    g_top     = C2D_CreateScreenTarget(GFX_TOP,    GFX_LEFT);
    g_bottom  = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
}

static void ui_fini(void) { C2D_TextBufDelete(g_textBuf); }

static void ui_begin_frame(void)
{
    C2D_TextBufClear(g_textBuf);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(g_top,    C2D_Color32(0x10, 0x22, 0x38, 0xFF));
    C2D_TargetClear(g_bottom, C2D_Color32(0x10, 0x22, 0x38, 0xFF));
}

/* Splash: "DSi メニューへ"（用 ASCII 近似，citro2d 内置字体不支持日文） */
static void ui_draw_splash(void)
{
    C2D_SceneBegin(g_top);
    C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, C2D_Color32(0x0B,0x0B,0x0B,0xFF));
    C2D_DrawRectSolid(0,   0, 0.6f, 400, 3, C2D_Color32(0x20,0x8D,0xFF,0xFF));
    C2D_DrawRectSolid(0, 237, 0.6f, 400, 3, C2D_Color32(0x20,0x8D,0xFF,0xFF));
    txt("DSi Menu e",       200, 100, 1.00f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
    txt("Nintendo DSi",     200, 148, 0.55f, C2D_Color32(0x80,0x80,0x80,0xFF));
    C2D_SceneBegin(g_bottom);
    C2D_DrawRectSolid(0, 0, 0.5f, 320, 240, C2D_Color32(0x0B,0x0B,0x0B,0xFF));
    txt("Press any button to continue", 160, 200, 0.50f,
        C2D_Color32(0x60,0x60,0x60,0xFF));
}

/* 上屏：照片占位提示（DSi 原版无照片时显示这段日文，这里用英文显示） */
static void ui_draw_menu_top(void)
{
    C2D_SceneBegin(g_top);
    C2D_DrawRectSolid(0, 0, 0.3f, 400, 240, C2D_Color32(0x10,0x22,0x38,0xFF));
    C2D_DrawRectSolid(0, 0, 0.4f, 400, 24, C2D_Color32(0x08,0x10,0x1C,0xFF));

    /* 想换成日文占位文本，需要自己加载一个日文 .bcfnt 字体，
       并把下面 5 行 txt() 换成对应日文；默认字体是 ASCII，日文会显示为空白 */
    txt("Photos will be displayed",     200,  70, 0.60f, C2D_Color32(0xD0,0xD0,0xD0,0xFF));
    txt("on the top screen.",           200,  95, 0.60f, C2D_Color32(0xD0,0xD0,0xD0,0xFF));
    txt("If you have many photos,",     200, 130, 0.60f, C2D_Color32(0xD0,0xD0,0xD0,0xFF));
    txt("they change every time",       200, 155, 0.60f, C2D_Color32(0xD0,0xD0,0xD0,0xFF));
    txt("you turn on the system.",      200, 180, 0.60f, C2D_Color32(0xD0,0xD0,0xD0,0xFF));
}

/* 下屏：图标网格 */
static void ui_draw_menu_bottom(int selected)
{
    C2D_SceneBegin(g_bottom);
    C2D_DrawRectSolid(0, 0, 0.3f, 320, 240, C2D_Color32(0x10,0x22,0x38,0xFF));
    C2D_DrawRectSolid(0, 0, 0.4f, 320, 24, C2D_Color32(0x08,0x10,0x1C,0xFF));
    txt("DSi Menu", 160, 5, 0.60f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));

    for (int i = 0; i < SLOT_COUNT; i++) {
        int col = i % 4, row = i / 4;
        float x = 14 + col * 76;
        float y = 40 + row * 82;

        u32 color = g_slot_color[i];
        if (i < APP_COUNT && !g_apps[i].found)
            color = 0x4A4A4AFF;

        if (i == selected)
            C2D_DrawRectSolid(x-3, y-3, 0.4f, 76, 76, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
        C2D_DrawRectSolid(x, y, 0.5f, 70, 70, color);
        txt(g_slot_label[i], x+35, y+31, 0.45f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
    }
    txt("A / Tap: Open    START: Exit", 160, 218, 0.40f,
        C2D_Color32(0xA0,0xA0,0xA0,0xFF));
}

static void ui_draw_error_top(void)
{
    C2D_SceneBegin(g_top);
    C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, C2D_Color32(0,0,0,0xFF));
    txt("An error has occurred.", 200, 108, 0.85f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
}

static void ui_draw_error_bottom(void)
{
    C2D_SceneBegin(g_bottom);
    C2D_DrawRectSolid(0, 0, 0.5f, 320, 240, C2D_Color32(0,0,0,0xFF));
    txt("Press and hold the POWER Button", 160, 100, 0.55f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
    txt("to turn the system off.",         160, 122, 0.55f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
    txt("B: Back",                          160, 180, 0.45f, C2D_Color32(0xCC,0xCC,0xCC,0xFF));
}

static int ui_hit_test(int px, int py)
{
    for (int i = 0; i < SLOT_COUNT; i++) {
        int col = i % 4, row = i / 4;
        float x = 14 + col * 76;
        float y = 40 + row * 82;
        if (px >= x && px < x+70 && py >= y && py < y+70) return i;
    }
    return -1;
}

/* ======================================================
 *  Audio（可选，文件不存在就静默）
 * ====================================================== */
static ndspWaveBuf g_wave;
static u32        *g_audio_buf = NULL;
static bool        g_audio_ready = false;

static bool audio_init(void)
{
    if (R_FAILED(ndspInit())) return false;
    FILE *f = fopen(BGM_PATH, "rb");
    if (!f) { ndspExit(); return false; }
    fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, 0, SEEK_SET);
    if (size <= 0) { fclose(f); ndspExit(); return false; }
    g_audio_buf = (u32*)linearAlloc(size);
    if (!g_audio_buf) { fclose(f); ndspExit(); return false; }
    fread(g_audio_buf, 1, size, f); fclose(f);
    DSP_FlushDataCache(g_audio_buf, size);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, 16000.0f);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetLooping(0, true);
    memset(&g_wave, 0, sizeof(g_wave));
    g_wave.data_vaddr = g_audio_buf;
    g_wave.nsamples   = size / sizeof(s16);
    g_wave.status     = NDSP_WBUF_FREE;
    g_audio_ready = true;
    return true;
}

static void audio_play(void)
{
    if (g_audio_ready) ndspChnWaveBufAdd(0, &g_wave);
}

static void audio_exit(void)
{
    if (!g_audio_ready) return;
    ndspChnWaveBufClear(0);
    if (g_audio_buf) linearFree(g_audio_buf);
    ndspExit();
    g_audio_ready = false;
}

/* ======================================================
 *  Main
 * ====================================================== */
enum { ST_SPLASH, ST_MENU, ST_ERROR };

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    fsInit();
    nsInit();
    scan_apps();
    ui_init();
    audio_init();   /* 失败静默 */

    int  selected = 0;
    int  state    = ST_SPLASH;
    int  frames   = 0;
    bool running  = true;

    while (running && aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();

        switch (state) {
        case ST_SPLASH:
            if (++frames >= SPLASH_FRAMES) { state = ST_MENU; audio_play(); }
            if (kDown) frames = SPLASH_FRAMES;
            break;
        case ST_ERROR:
            if (kDown & KEY_B) state = ST_MENU;
            break;
        case ST_MENU:
            if (kDown & KEY_RIGHT) selected = (selected + 1) % SLOT_COUNT;
            if (kDown & KEY_LEFT)  selected = (selected + SLOT_COUNT - 1) % SLOT_COUNT;
            if (kDown & KEY_DOWN)  selected = (selected + 4) % SLOT_COUNT;
            if (kDown & KEY_UP)    selected = (selected + SLOT_COUNT - 4) % SLOT_COUNT;
            if (kDown & KEY_A) {
                if (R_FAILED(launch_slot(selected))) state = ST_ERROR;
            }
            if (kDown & KEY_TOUCH) {
                touchPosition t;
                hidTouchRead(&t);
                int slot = ui_hit_test(t.px, t.py);
                if (slot >= 0) {
                    selected = slot;
                    if (R_FAILED(launch_slot(slot))) state = ST_ERROR;
                }
            }
            if (kDown & KEY_START) running = false;
            break;
        }

        ui_begin_frame();
        switch (state) {
        case ST_SPLASH: ui_draw_splash(); break;
        case ST_MENU:   ui_draw_menu_top(); ui_draw_menu_bottom(selected); break;
        case ST_ERROR:  ui_draw_error_top(); ui_draw_error_bottom(); break;
        }
        C3D_FrameEnd(0);
    }

    audio_exit();
    ui_fini();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}