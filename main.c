#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>

#define PROJECT_NAME "DSiMenuClone"
#define APPS_DIR     "sdmc:/3DS/" PROJECT_NAME "/apps"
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

static C2D_SpriteSheet   g_top_bg = NULL;
static C2D_SpriteSheet   g_bottom_bg = NULL;

/* ======================================================
 *  文件扫描 & 启动（保持不变）
 * ====================================================== */
static bool find_app_file(const char *dir, const char *basename, char *out, size_t out_size) {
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
            char full[512];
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

static void scan_apps(void) {
    for (int i = 0; i < APP_COUNT; i++)
        g_apps[i].found = find_app_file(APPS_DIR, g_apps[i].basename, g_apps[i].path, sizeof(g_apps[i].path));
}

static Result set_bootstrap_nds_path(const char *nds) {
    mkdir("sdmc:/_nds", 0777);
    FILE *in  = fopen("sdmc:/_nds/nds-bootstrap.ini", "r");
    FILE *out = fopen("sdmc:/_nds/nds-bootstrap.ini.tmp", "w");
    if (!out) { if (in) fclose(in); return -1; }
    bool wrote = false;
    char line[512];
    if (in) {
        while (fgets(line, sizeof(line), in)) {
            if (strncmp(line, "NDS_PATH", 8) == 0) { fprintf(out, "NDS_PATH = %s\n", nds); wrote = true; }
            else fputs(line, out);
        }
        fclose(in);
    }
    if (!wrote) fprintf(out, "NDS_PATH = %s\n", nds);
    fclose(out);
    remove("sdmc:/_nds/nds-bootstrap.ini");
    rename("sdmc:/_nds/nds-bootstrap.ini.tmp", "sdmc:/_nds/nds-bootstrap.ini");
    return 0;
}

static Result launch_nds(const char *nds) {
    if (R_FAILED(set_bootstrap_nds_path(nds))) return -1;
    return NS_LaunchTitle(TWL_MENU_TID, 0, NULL);
}

static Result launch_gamecard(void) { return NS_LaunchTitle(0, 0, NULL); }

static Result launch_slot(int slot) {
    if (slot < 0 || slot >= SLOT_COUNT) return -1;
    if (slot < APP_COUNT) {
        if (!g_apps[slot].found) return -1;
        return launch_nds(g_apps[slot].path);
    }
    if (slot == 6) return launch_gamecard();
    return -1; 
}

/* ======================================================
 *  UI 极简版
 * ====================================================== */
static void ui_init(void) {
    g_textBuf = C2D_TextBufNew(8192);
    g_top     = C2D_CreateScreenTarget(GFX_TOP,    GFX_LEFT);
    g_bottom  = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    romfsInit();
    // 只加载上下背景
    g_top_bg    = C2D_SpriteSheetLoad("romfs:/graphics/top.t3x");
    g_bottom_bg = C2D_SpriteSheetLoad("romfs:/graphics/bottom.t3x");
}

static void ui_fini(void) {
    if (g_top_bg) C2D_SpriteSheetFree(g_top_bg);
    if (g_bottom_bg) C2D_SpriteSheetFree(g_bottom_bg);
    romfsExit();
    C2D_TextBufDelete(g_textBuf);
}

static void ui_begin_frame(void) {
    C2D_TextBufClear(g_textBuf);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(g_top,    C2D_Color32(0x00, 0x00, 0x00, 0xFF));
    C2D_TargetClear(g_bottom, C2D_Color32(0x00, 0x00, 0x00, 0xFF));
}

static void ui_draw_menu_top(void) {
    C2D_SceneBegin(g_top);
    
    // 铺满黑底
    C2D_DrawRectSolid(0, 0, 0.1f, 400, 240, C2D_Color32(0x00, 0x00, 0x00, 0xFF));

    // 居中画上屏背景（400宽 - 320宽 = 80，除以2就是偏移40）
    if (g_top_bg) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_top_bg, 0);
        C2D_DrawImageAt(img, 40, 0, 0.5f, NULL, 1.0f, 1.0f);
    }
}

static void ui_draw_menu_bottom(int selected) {
    C2D_SceneBegin(g_bottom);
    
    // 铺下屏背景
    if (g_bottom_bg) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_bottom_bg, 0);
        C2D_DrawImageAt(img, 0, 0, 0.1f, NULL, 1.0f, 1.0f);
    }

    // 画几个测试用的色块
    for (int i = 0; i < SLOT_COUNT; i++) {
        int x = 0, y = 110, w = 32, h = 32;

        if (i == 7) { x = 10; y = 90; w = 40; h = 40; }         
        else if (i == 6) { x = 270; y = 90; w = 40; h = 40; }   
        else { x = 56 + i * 36; y = 110; w = 
