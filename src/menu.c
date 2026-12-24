/* In-game menu (Esc): resume, settings, screenshot, reset, quit. Arrow keys or mouse. */
#include <stdio.h>
#include <string.h>
#include <keys.h>
#include "xmas.h"

enum { M_RESUME, M_GFX, M_SOUND, M_PORT, M_IRQ, M_DMA, M_HDMA, M_MUSIC, M_APPLY, M_MOUSE, M_PRINTER, M_SHOT, M_RESET, M_QUIT, M_COUNT };
static const int item_cfg[M_COUNT] = {-1, CFG_GFX, CFG_SOUND, CFG_PORT, CFG_IRQ, CFG_DMA, CFG_HDMA, CFG_MUSIC, -1, CFG_MOUSE, CFG_PRINTER, -1, -1, -1};
static int is_open = 0, sel = 0, action = MENU_NONE;
static char status[96];
static Rect r_panel;

#define ROW_H 16        /* the whole panel (14 rows) fits the 480x300 window VGA 320x200 zooms to */
static Rect row_rect(int i) { Rect r; r.x = r_panel.x + 12; r.y = r_panel.y + 32 + i * ROW_H; r.w = r_panel.w - 24; r.h = ROW_H - 1; return r; }

void menu_init(void)
{
    r_panel.w = 440; r_panel.h = 32 + M_COUNT * ROW_H + 30;
    r_panel.x = (SCR_W - r_panel.w) / 2; r_panel.y = (SCR_H - r_panel.h) / 2;
}

void menu_open(void) { if (!is_open) { is_open = 1; sel = 0; strcpy(status, "SB: "); strncat(status, sb_describe(), sizeof status - 6); audio_sfx(SFX_CLICK); vid_zoom(1); dirty_all(); } }
void menu_close(void) { if (is_open) { is_open = 0; vid_zoom(0); dirty_all(); } }
int menu_is_open(void) { return is_open; }
int menu_take_action(void) { int a = action; action = MENU_NONE; return a; }
void menu_status(const char *s) { strncpy(status, s, sizeof status - 1); dirty_addr(&r_panel); }

static void activate(int i, int dir)
{
    if (item_cfg[i] >= 0) {
        cfg_cycle(item_cfg[i], dir);
        if (i == M_GFX) action = MENU_GFX;
        else if (i == M_MOUSE) action = MENU_MOUSE;
        else menu_status("Choose Apply sound settings to restart the card");
        if (!cfg_save()) menu_status("Could not save XMAS.CFG (disk write-protected?)");
        audio_sfx(SFX_CLICK);
    } else switch (i) {
        case M_RESUME: menu_close(); break;
        case M_APPLY: action = MENU_SOUND; break;
        case M_SHOT: action = MENU_SHOT; break;
        case M_RESET: action = MENU_RESET; break;
        case M_QUIT: action = MENU_QUIT; break;
    }
    dirty_addr(&r_panel);
}

void menu_key(int k)
{
    if (k == K_Escape) { menu_close(); return; }
    if (k == K_Up) sel = (sel + M_COUNT - 1) % M_COUNT;
    else if (k == K_Down) sel = (sel + 1) % M_COUNT;
    else if (k == K_Left && item_cfg[sel] >= 0) activate(sel, -1);
    else if (k == K_Right && item_cfg[sel] >= 0) activate(sel, 1);
    else if (k == K_Return || k == ' ') activate(sel, 1);
    dirty_addr(&r_panel);
}

int menu_hover(int x, int y)
{
    static int lx = -1, ly = -1;
    int i, moved = x != lx || y != ly;
    lx = x; ly = y;
    if (!rect_hit(&r_panel, x, y)) return 0;
    /* a pointer resting on a row must not take the selection back from the arrow keys */
    for (i = 0; i < M_COUNT; i++) { Rect r = row_rect(i); if (rect_hit(&r, x, y)) { if (sel != i && moved) { sel = i; dirty_addr(&r_panel); } return 1; } }
    return 0;
}

int menu_mouse(void)
{
    int i;
    if (!is_open) return 0;
    if (!(mouse.pressed & 1)) return 1;
    if (!rect_hit(&r_panel, mouse.x, mouse.y)) { menu_close(); return 1; }
    for (i = 0; i < M_COUNT; i++) {
        Rect r = row_rect(i);
        if (rect_hit(&r, mouse.x, mouse.y)) {
            sel = i;
            activate(i, item_cfg[i] >= 0 && mouse.x < r.x + r.w / 2 + 40 && mouse.x > r.x + 200 ? -1 : 1);
        }
    }
    return 1;
}

void menu_draw(const Rect *clip)
{
    int i;
    char line[80];
    if (!is_open || !rect_overlap(clip, &r_panel)) return;
    gfx_clip(clip);
    gfx_fill(r_panel.x, r_panel.y, r_panel.w, r_panel.h, PAL_BLACK);
    gfx_fill(r_panel.x, r_panel.y, r_panel.w, 2, PAL_AMBER);
    gfx_fill(r_panel.x, r_panel.y + r_panel.h - 2, r_panel.w, 2, PAL_AMBER);
    gfx_fill(r_panel.x, r_panel.y, 2, r_panel.h, PAL_AMBER);
    gfx_fill(r_panel.x + r_panel.w - 2, r_panel.y, 2, r_panel.h, PAL_AMBER);
    gfx_text(r_panel.x + 14, r_panel.y + 8, "XMAS 2026  -  MENU", PAL_AMBER);
    gfx_text8(r_panel.x + r_panel.w - 14 - 8 * (int)strlen(XMAS_BUILD), r_panel.y + 12, XMAS_BUILD, PAL_GRAY);
    for (i = 0; i < M_COUNT; i++) {
        Rect r = row_rect(i);
        static const char *names[M_COUNT] = {"Resume", "", "", "", "", "", "", "", "Apply sound settings", "", "",
                                             "Save screenshot (XMASnnnn.BMP)", "Reset", "Quit to DOS"};
        if (i == sel) gfx_fill(r.x, r.y, r.w, r.h, PAL_DGRAY);
        if (item_cfg[i] >= 0) sprintf(line, "%-15s < %s >", cfg_label(item_cfg[i]), cfg_value(item_cfg[i]));
        else strcpy(line, names[i] ? names[i] : "");
        gfx_text(r.x + 8, r.y, line, i == sel ? PAL_WHITE : PAL_LGRAY);
    }
    gfx_text(r_panel.x + 14, r_panel.y + r_panel.h - 22, status[0] ? status : "Arrows/Enter or mouse.  Esc/F10 resumes.", PAL_GRAY);
}
