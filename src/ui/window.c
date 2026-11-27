/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/ui/window.h"
#include "nelva/ui/font.h"
#include "nelva/core/log.h"
#include "nelva/core/time.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

struct nelva_window {
    Display   *dpy;
    int        screen;
    Window     root;
    Window     win;
    GC         gc;
    XImage    *img;
    u32       *pixels;
    u32        width;
    u32        height;
    float      ui_scale;

    nelva_draw_fn  draw;
    nelva_mouse_fn mouse;
    nelva_key_fn   key;
    nelva_close_fn close;
    void          *user;
};

static float detect_ui_scale(Display *dpy, int screen)
{
    int width_px = DisplayWidth(dpy, screen);
    int width_mm = DisplayWidthMM(dpy, screen);
    if (width_mm <= 0) return 1.0f;

    float dpi = (float)width_px * 25.4f / (float)width_mm;
    float scale = dpi / 96.0f;
    if (scale < 1.0f) scale = 1.0f;
    if (scale > 3.0f) scale = 3.0f;
    return scale;
}

nelva_result_t nelva_window_create(const char *title,
                                   u32 width, u32 height,
                                   nelva_window_t **out)
{
    if (!out) NELVA_FAIL(NELVA_ERR_INVALID_ARG, "out is NULL");

    nelva_window_t *win = calloc(1, sizeof(nelva_window_t));
    if (!win) NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to alloc window");

    win->dpy = XOpenDisplay(NULL);
    if (!win->dpy) { free(win); NELVA_FAIL(NELVA_ERR_UI, "Cannot open X display"); }

    win->screen   = DefaultScreen(win->dpy);
    win->root     = RootWindow(win->dpy, win->screen);
    win->ui_scale = detect_ui_scale(win->dpy, win->screen);

    /* Compute physical window size */
    u32 phys_w = (u32)((float)width * win->ui_scale);
    u32 phys_h = (u32)((float)height * win->ui_scale);
    win->width  = phys_w;
    win->height = phys_h;

    win->win = XCreateSimpleWindow(win->dpy, win->root, 100, 100,
                                   phys_w, phys_h, 0,
                                   BlackPixel(win->dpy, win->screen),
                                   BlackPixel(win->dpy, win->screen));

    XSelectInput(win->dpy, win->win,
                 ExposureMask | KeyPressMask | ButtonPressMask |
                 ButtonReleaseMask | StructureNotifyMask | PointerMotionMask);
    XStoreName(win->dpy, win->win, title);

    Atom wm_delete = XInternAtom(win->dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(win->dpy, win->win, &wm_delete, 1);

    XMapWindow(win->dpy, win->win);

    win->gc = XCreateGC(win->dpy, win->win, 0, NULL);

    win->pixels = calloc(win->width * win->height, sizeof(u32));
    if (!win->pixels) { nelva_window_destroy(win); NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "pixels"); }

    win->img = XCreateImage(win->dpy, DefaultVisual(win->dpy, win->screen),
                            (u32)DefaultDepth(win->dpy, win->screen), ZPixmap,
                            0, (char *)win->pixels, win->width, win->height, 32, 0);
    if (!win->img) { nelva_window_destroy(win); NELVA_FAIL(NELVA_ERR_UI, "img"); }

    NELVA_LOG_INFO("Window created: %ux%u @ scale %.2f",
                   win->width, win->height, win->ui_scale);

    *out = win;
    return NELVA_OK;
}

void nelva_window_destroy(nelva_window_t *win)
{
    if (!win) return;
    if (win->img) { win->img->data = NULL; XDestroyImage(win->img); }
    if (win->gc)  XFreeGC(win->dpy, win->gc);
    if (win->win) XDestroyWindow(win->dpy, win->win);
    if (win->dpy) XCloseDisplay(win->dpy);
    free(win->pixels);
    free(win);
}

float nelva_window_ui_scale(nelva_window_t *win)
{
    return win ? win->ui_scale : 1.0f;
}

u32 nelva_window_width(nelva_window_t *win)
{
    return win ? (u32)((float)win->width / win->ui_scale) : 0;
}

u32 nelva_window_height(nelva_window_t *win)
{
    return win ? (u32)((float)win->height / win->ui_scale) : 0;
}

void nelva_window_clear(nelva_window_t *win, u32 rgb)
{
    for (u32 i = 0; i < win->width * win->height; i++) win->pixels[i] = rgb;
}

void nelva_window_fill_rect(nelva_window_t *win, float x, float y, float w, float h, u32 rgb)
{
    float s = win->ui_scale;
    int x0 = (int)(x * s), y0 = (int)(y * s);
    int x1 = (int)((x + w) * s), y1 = (int)((y + h) * s);

    for (int j = y0; j < y1; j++) {
        if (j < 0 || (u32)j >= win->height) continue;
        for (int i = x0; i < x1; i++) {
            if (i < 0 || (u32)i >= win->width) continue;
            win->pixels[(u32)j * win->width + (u32)i] = rgb;
        }
    }
}

void nelva_window_stroke_rect(nelva_window_t *win, float x, float y, float w, float h,
                              u32 rgb, float thickness)
{
    /* Top */
    nelva_window_fill_rect(win, x, y, w, thickness, rgb);
    /* Bottom */
    nelva_window_fill_rect(win, x, y + h - thickness, w, thickness, rgb);
    /* Left */
    nelva_window_fill_rect(win, x, y, thickness, h, rgb);
    /* Right */
    nelva_window_fill_rect(win, x + w - thickness, y, thickness, h, rgb);
}

void nelva_window_draw_text(nelva_window_t *win, float x, float y, const char *text, u32 rgb)
{
    nelva_window_draw_text_scaled(win, x, y, text, rgb, 1.0f);
}

void nelva_window_draw_text_scaled(nelva_window_t *win, float x, float y, const char *text, u32 rgb, float scale)
{
    float s = win->ui_scale * scale;
    int cx = (int)(x * win->ui_scale);
    int cy = (int)(y * win->ui_scale);

    for (const char *p = text; *p; p++) {
        u8 c = (u8)*p;
        if (c < 0x20 || c > 0x7E) c = '?';
        const u8 *glyph = nelva_font8x16[c - 0x20];

        for (int row = 0; row < NELVA_FONT_H; row++) {
            u8 bits = glyph[row];
            for (int col = 0; col < NELVA_FONT_W; col++) {
                if (!(bits & (0x80 >> col))) continue;

                int px0 = cx + (int)((float)col * s);
                int py0 = cy + (int)((float)row * s);
                int px1 = cx + (int)((float)(col + 1) * s);
                int py1 = cy + (int)((float)(row + 1) * s);

                for (int jj = py0; jj < py1; jj++) {
                    if (jj < 0 || (u32)jj >= win->height) continue;
                    for (int ii = px0; ii < px1; ii++) {
                        if (ii < 0 || (u32)ii >= win->width) continue;
                        win->pixels[(u32)jj * win->width + (u32)ii] = rgb;
                    }
                }
            }
        }
        cx += (int)((float)NELVA_FONT_W * s);
    }
}

/**
 * @brief Internal helper to resize the X11 window and back buffer.
 */
static void nelva_window_resize(nelva_window_t *win, u32 new_width, u32 new_height)
{
    if (new_width == win->width && new_height == win->height) return;

    win->width  = new_width;
    win->height = new_height;

    /* Free old buffer */
    if (win->img) {
        win->img->data = NULL; /* Prevent XDestroyImage from freeing our pixels */
        XDestroyImage(win->img);
    }
    free(win->pixels);

    /* Allocate new buffer */
    win->pixels = calloc(win->width * win->height, sizeof(u32));
    if (!win->pixels) {
        NELVA_LOG_ERROR("Failed to allocate pixels on resize");
        return;
    }

    /* Recreate XImage */
    win->img = XCreateImage(win->dpy, DefaultVisual(win->dpy, win->screen),
                            (u32)DefaultDepth(win->dpy, win->screen), ZPixmap,
                            0, (char *)win->pixels, win->width, win->height, 32, 0);
    if (!win->img) {
        NELVA_LOG_ERROR("Failed to create XImage on resize");
    }
}

void nelva_window_run(nelva_window_t *win,
                      nelva_draw_fn  draw,
                      nelva_mouse_fn mouse,
                      nelva_key_fn   key,
                      nelva_close_fn close,
                      void *user)
{
    win->draw  = draw;
    win->mouse = mouse;
    win->key   = key;
    win->close = close;
    win->user  = user;

    const u64 frame_ns = 1000000000ULL / 60ULL;
    u64 last_time = nelva_time_now_us();
    bool running = true;

    while (running) {
        while (XPending(win->dpy)) {
            XEvent ev;
            XNextEvent(win->dpy, &ev);
            switch (ev.type) {
                case ConfigureNotify:
                    /* Window was resized or moved */
                    if ((u32)ev.xconfigure.width != win->width || (u32)ev.xconfigure.height != win->height) {
                        nelva_window_resize(win, (u32)ev.xconfigure.width, (u32)ev.xconfigure.height);
                    }
                    break;
                case KeyPress: {
                    KeySym ks = XLookupKeysym(&ev.xkey, 0);
                    if (ks == XK_Escape) running = false;
                    else if (win->key) win->key((int)ks, win->user);
                    break;
                }
                case ButtonPress:
                    if (win->mouse)
                        win->mouse((int)((float)ev.xbutton.x / win->ui_scale),
                                   (int)((float)ev.xbutton.y / win->ui_scale), true, win->user);
                    break;
                case ButtonRelease:
                    if (win->mouse)
                        win->mouse((int)((float)ev.xbutton.x / win->ui_scale),
                                   (int)((float)ev.xbutton.y / win->ui_scale), false, win->user);
                    break;
                case ClientMessage:
                    if ((Atom)ev.xclient.data.l[0] ==
                        XInternAtom(win->dpy, "WM_DELETE_WINDOW", False)) {
                        running = false;
                    }
                    break;
                case DestroyNotify:
                    running = false;
                    break;
            }
        }

        u64 now = nelva_time_now_us();
        float dt = (float)(now - last_time) / 1e6f;
        if (dt > 0.1f) dt = 0.1f;
        last_time = now;

        if (win->draw) {
            win->draw(win->user, dt, now);
            XPutImage(win->dpy, win->win, win->gc, win->img,
                      0, 0, 0, 0, win->width, win->height);
            XFlush(win->dpy);
        }

        u64 frame_start = nelva_time_now_us();
        while (nelva_time_now_us() - frame_start < frame_ns / 1000) {
            struct timespec ts = { 0, 500000L };
            nanosleep(&ts, NULL);
        }
    }

    if (win->close) win->close(win->user);
}