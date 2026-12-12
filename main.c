#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

/* ======================================================
 *  图形全局
 * ====================================================== */
static C3D_RenderTarget *g_top;
static C3D_RenderTarget *g_bottom;
static C2D_TextBuf       g_textBuf;

static C2D_SpriteSheet   g_top_bg = NULL;
static C2D_SpriteSheet   g_bottom_bg = NULL;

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

    romfsInit();
    
    // 尝试加载图片
    g_top_bg    = C2D_SpriteSheetLoad("romfs:/graphics/top.t3x");
    g_bottom_bg = C2D_SpriteSheetLoad("romfs:/graphics/bottom.t3x");
    
    // 终端日志也打一下，方便看
    printf("top.t3x loaded: %s\n", g_top_bg ? "YES" : "NO");
    printf("bottom.t3x loaded: %s\n", g_bottom_bg ? "YES" : "NO");
}

static void ui_fini(void)
{
    if (g_top_bg)        C2D_SpriteSheetFree(g_top_bg);
    if (g_bottom_bg)     C2D_SpriteSheetFree(g_bottom_bg);
    C2D_TextBufDelete(g_textBuf);
    romfsExit();
}

static void ui_begin_frame(void)
{
    C2D_TextBufClear(g_textBuf);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(g_top,    C2D_Color32(0x00, 0x00, 0x00, 0xFF));
    C2D_TargetClear(g_bottom, C2D_Color32(0x00, 0x00, 0x00, 0xFF));
}

/* 上屏 */
static void ui_draw_top(void)
{
    C2D_SceneBegin(g_top);
    
    if (g_top_bg) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_top_bg, 0);
        C2D_DrawImageAt(img, 40, 0, 0.5f, NULL, 1.0f, 1.0f);
    } else {
        // 终极诊断：如果加载失败，看看文件到底在不在
        txt("top.t3x LOAD FAILED", 200, 90, 0.7f, C2D_Color32(0xFF,0x00,0x00,0xFF));
        
        FILE *f = fopen("romfs:/graphics/top.t3x", "rb");
        if (f) {
            fclose(f);
            txt("File exists, but SpriteSheetLoad failed.", 200, 120, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
            txt("Maybe format is wrong.", 200, 140, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
        } else {
            txt("File NOT EXIST in romfs.", 200, 120, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
            txt("Check your build.yml and Makefile.", 200, 140, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
            
            // 列出 romfs 根目录文件
            DIR *d = opendir("romfs:/");
            if (d) {
                struct dirent *ent;
                int y = 160;
                txt("--- romfs: / ---", 200, y, 0.45f, C2D_Color32(0x00,0xFF,0x00,0xFF));
                while ((ent = readdir(d)) && y < 220) {
                    y += 15;
                    txt(ent->d_name, 200, y, 0.45f, C2D_Color32(0x00,0xFF,0x00,0xFF));
                }
                closedir(d);
            }
        }
    }
}

/* 下屏 */
static void ui_draw_bottom(void)
{
    C2D_SceneBegin(g_bottom);
    
    if (g_bottom_bg) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_bottom_bg, 0);
        C2D_DrawImageAt(img, 0, 0, 0.5f, NULL, 1.0f, 1.0f);
    } else {
        txt("bottom.t3x LOAD FAILED", 160, 110, 0.6f, C2D_Color32(0xFF,0x00,0x00,0xFF));
        
        FILE *f = fopen("romfs:/graphics/bottom.t3x", "rb");
        if (f) {
            fclose(f);
            txt("File exists, but load failed", 160, 140, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
        } else {
            txt("File NOT EXIST", 160, 140, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
        }
    }
    
    txt("Press START to exit", 160, 220, 0.5f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
}

/* ======================================================
 *  Main
 * ====================================================== */
int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    ui_init();

    bool running = true;

    while (running && aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        if (kDown & KEY_START) running = false;

        ui_begin_frame();
        ui_draw_top();
        ui_draw_bottom();
        C3D_FrameEnd(0);
    }

    ui_fini();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
