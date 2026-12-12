#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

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
    g_top_bg    = C2D_SpriteSheetLoad("romfs:/graphics/top.t3x");
    g_bottom_bg = C2D_SpriteSheetLoad("romfs:/graphics/bottom.t3x");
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
        txt("top.t3x LOAD FAILED", 200, 40, 0.7f, C2D_Color32(0xFF,0x00,0x00,0xFF));
        
        FILE *f = fopen("romfs:/graphics/top.t3x", "rb");
        if (f) {
            fclose(f);
            txt("File exists, but LOAD FAILED (Corrupt file?)", 200, 70, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
        } else {
            txt("File NOT EXIST", 200, 70, 0.5f, C2D_Color32(0xFF,0x80,0x80,0xFF));
            
            // 遍历并打印 romfs:/graphics 目录
            DIR *d = opendir("romfs:/graphics");
            if (d) {
                struct dirent *ent;
                int y = 100;
                txt("--- contents of romfs:/graphics ---", 200, y, 0.5f, C2D_Color32(0x00,0xFF,0x00,0xFF));
                while ((ent = readdir(d)) && y < 220) {
                    y += 18;
                    txt(ent->d_name, 200, y, 0.5f, C2D_Color32(0x00,0xFF,0x00,0xFF));
                }
                closedir(d);
            } else {
                txt("--- romfs:/graphics dir NOT FOUND ---", 200, 100, 0.5f, C2D_Color32(0xFF,0xFF,0x00,0xFF));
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
    }
    
    txt("Press START to exit", 160, 220, 0.5f, C2D_Color32(0xFF,0xFF,0xFF,0xFF));
}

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
