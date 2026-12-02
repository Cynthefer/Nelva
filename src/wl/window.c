/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#define _GNU_SOURCE
#include "nelva/wl/window.h"
#include "nelva/core/log.h"
#include "nelva/core/time.h"
#include "xdg-shell-client-protocol.h"

#include <wayland-client.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <errno.h>
#include <linux/input-event-codes.h>

/**
 * @brief Internal representation of a shared memory buffer.
 */
typedef struct {
    struct wl_buffer *buffer;
    u32 *pixels;
    u32  width;
    u32  height;
    u32  stride;
    size_t size;
    int  busy;
} buffer_t;

/**
 * @brief Internal representation of the Wayland window.
 */
struct nelva_window {
    struct wl_display    *display;
    struct wl_registry   *registry;
    struct wl_compositor *compositor;
    struct wl_shm        *shm;
    struct xdg_wm_base   *wm_base;
    struct xdg_surface   *xdg_surface;
    struct xdg_toplevel  *xdg_toplevel;
    struct wl_surface    *surface;
    struct wl_seat       *seat;
    struct wl_pointer    *pointer;
    struct wl_keyboard   *keyboard;

    int mouse_x;
    int mouse_y;

    u32 width;
    u32 height;
    int running;
    
    buffer_t buffers[2];
    
    nelva_draw_fn  draw;
    nelva_mouse_fn mouse_cb;
    nelva_key_fn   key_cb;
    void          *user;
    u64            last_frame_time;
};

/* =============================================================================
 * Input Callbacks
 * ============================================================================= */

static void pointer_enter(void *data, struct wl_pointer *pointer, uint32_t serial, struct wl_surface *surface, wl_fixed_t sx, wl_fixed_t sy) {
    (void)pointer; (void)serial; (void)surface;
    nelva_window_t *win = data;
    win->mouse_x = wl_fixed_to_int(sx);
    win->mouse_y = wl_fixed_to_int(sy);
}

static void pointer_leave(void *data, struct wl_pointer *pointer, uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)pointer; (void)serial; (void)surface;
}

static void pointer_motion(void *data, struct wl_pointer *pointer, uint32_t time, wl_fixed_t sx, wl_fixed_t sy) {
    (void)pointer; (void)time;
    nelva_window_t *win = data;
    win->mouse_x = wl_fixed_to_int(sx);
    win->mouse_y = wl_fixed_to_int(sy);
}

static void pointer_button(void *data, struct wl_pointer *pointer, uint32_t serial, uint32_t time, uint32_t button, uint32_t state) {
    (void)pointer; (void)serial; (void)time;
    nelva_window_t *win = data;
    
    if (win->mouse_cb && button == BTN_LEFT) {
        /* Pass the tracked coordinates to the callback */
        win->mouse_cb(win->mouse_x, win->mouse_y, state == WL_POINTER_BUTTON_STATE_PRESSED, win->user);
    }
}

static void pointer_axis(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis, wl_fixed_t value) {
    (void)data; (void)pointer; (void)time; (void)axis; (void)value;
}

static const struct wl_pointer_listener pointer_listener = {
    .enter = pointer_enter,
    .leave = pointer_leave,
    .motion = pointer_motion,
    .button = pointer_button,
    .axis = pointer_axis
};

static void keyboard_keymap(void *data, struct wl_keyboard *keyboard, uint32_t format, int32_t fd, uint32_t size) {
    (void)data; (void)keyboard; (void)format; (void)size;
    close(fd); /* We don't parse the keymap in 0.0.1, just close it */
}

static void keyboard_enter(void *data, struct wl_keyboard *keyboard, uint32_t serial, struct wl_surface *surface, struct wl_array *keys) {
    (void)data; (void)keyboard; (void)serial; (void)surface; (void)keys;
}

static void keyboard_leave(void *data, struct wl_keyboard *keyboard, uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)keyboard; (void)serial; (void)surface;
}

static void keyboard_key(void *data, struct wl_keyboard *keyboard, uint32_t serial, uint32_t time, uint32_t key, uint32_t state) {
    (void)keyboard; (void)serial; (void)time;
    nelva_window_t *win = data;
    
    if (win->key_cb && state == WL_KEYBOARD_KEY_STATE_PRESSED) {
        /* Wayland keycodes are evdev codes. Subtract 8 to get XKB keycodes. */
        win->key_cb((int)(key - 8), win->user);
    }
}

static void keyboard_modifiers(void *data, struct wl_keyboard *keyboard, uint32_t serial, uint32_t mods_depressed, uint32_t mods_latched, uint32_t mods_locked, uint32_t group) {
    (void)data; (void)keyboard; (void)serial; (void)mods_depressed; (void)mods_latched; (void)mods_locked; (void)group;
}

static const struct wl_keyboard_listener keyboard_listener = {
    .keymap = keyboard_keymap,
    .enter = keyboard_enter,
    .leave = keyboard_leave,
    .key = keyboard_key,
    .modifiers = keyboard_modifiers
};

static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    nelva_window_t *win = data;
    
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !win->pointer) {
        win->pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(win->pointer, &pointer_listener, win);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && win->pointer) {
        wl_pointer_destroy(win->pointer);
        win->pointer = NULL;
    }

    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !win->keyboard) {
        win->keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(win->keyboard, &keyboard_listener, win);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && win->keyboard) {
        wl_keyboard_destroy(win->keyboard);
        win->keyboard = NULL;
    }
}

static void seat_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data; (void)seat; (void)name;
}

static const struct wl_seat_listener seat_listener = {
    .capabilities = seat_capabilities,
    .name = seat_name
};

/* =============================================================================
 * Wayland Buffer Management
 * ============================================================================= */

static int create_shm_file(size_t size) {
    int fd = memfd_create("nelva-shm", MFD_CLOEXEC);
    if (fd < 0) return -1;
    if (ftruncate(fd, (off_t)size) < 0) { close(fd); return -1; }
    return fd;
}

static void buffer_release(void *data, struct wl_buffer *wl_buffer) {
    buffer_t *buf = data;
    buf->busy = 0;
    (void)wl_buffer;
}

static const struct wl_buffer_listener buffer_listener = { .release = buffer_release };

static void create_buffer(buffer_t *buf, struct wl_shm *shm, u32 w, u32 h) {
    buf->width  = w;
    buf->height = h;
    buf->stride = w * 4;
    buf->size   = (size_t)buf->stride * h;
    buf->busy   = 0;

    int fd = create_shm_file(buf->size);
    if (fd < 0) {
        NELVA_LOG_ERROR("memfd_create failed: %s", strerror(errno));
        return;
    }

    buf->pixels = mmap(NULL, buf->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (buf->pixels == MAP_FAILED) {
        NELVA_LOG_ERROR("mmap failed: %s", strerror(errno));
        close(fd);
        return;
    }

    struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, (int32_t)buf->size);
    buf->buffer = wl_shm_pool_create_buffer(pool, 0, (int32_t)w, (int32_t)h, (int32_t)buf->stride, WL_SHM_FORMAT_XRGB8888);
    
    wl_buffer_add_listener(buf->buffer, &buffer_listener, buf);
    wl_shm_pool_destroy(pool);
    close(fd);
}

/* =============================================================================
 * Window Management Callbacks
 * ============================================================================= */

static void wm_base_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm_base, serial);
}
static const struct xdg_wm_base_listener wm_base_listener = { .ping = wm_base_ping };

static void xdg_surface_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    xdg_surface_ack_configure(xdg_surface, serial);
    (void)data;
}
static const struct xdg_surface_listener xdg_surface_listener = { .configure = xdg_surface_configure };

static void xdg_toplevel_configure(void *data, struct xdg_toplevel *toplevel, int32_t w, int32_t h, struct wl_array *states) {
    nelva_window_t *win = data;
    (void)toplevel; (void)states;
    
    if (w > 0 && h > 0 && (win->width != (u32)w || win->height != (u32)h)) {
        win->width = (u32)w;
        win->height = (u32)h;
    }
}

static void xdg_toplevel_close(void *data, struct xdg_toplevel *toplevel) {
    nelva_window_t *win = data;
    win->running = 0;
    (void)toplevel;
}

static const struct xdg_toplevel_listener xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

/* =============================================================================
 * Registry
 * ============================================================================= */

static void registry_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    nelva_window_t *win = data;
    (void)version;

    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        win->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    } else if (strcmp(interface, wl_shm_interface.name) == 0) {
        win->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    } else if (strcmp(interface, xdg_wm_base_interface.name) == 0) {
        win->wm_base = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(win->wm_base, &wm_base_listener, win);
    } else if (strcmp(interface, wl_seat_interface.name) == 0) {
        win->seat = wl_registry_bind(registry, name, &wl_seat_interface, 7);
        wl_seat_add_listener(win->seat, &seat_listener, win);
    }
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove
};

/* =============================================================================
 * Public API
 * ============================================================================= */

nelva_result_t nelva_window_create(const char *title, u32 width, u32 height, nelva_window_t **out) {
    nelva_window_t *win = calloc(1, sizeof(*win));
    if (!win) NELVA_FAIL(NELVA_ERR_NOMEM, "Failed to alloc window");

    win->width = width;
    win->height = height;
    win->running = 1;

    win->display = wl_display_connect(NULL);
    if (!win->display) { free(win); NELVA_FAIL(NELVA_ERR_UI, "Failed to connect to Wayland"); }

    win->registry = wl_display_get_registry(win->display);
    wl_registry_add_listener(win->registry, &registry_listener, win);
    wl_display_roundtrip(win->display);

    if (!win->compositor || !win->shm || !win->wm_base) {
        nelva_window_destroy(win);
        NELVA_FAIL(NELVA_ERR_UI, "Missing Wayland globals (compositor, shm, xdg_wm_base)");
    }

    win->surface = wl_compositor_create_surface(win->compositor);
    win->xdg_surface = xdg_wm_base_get_xdg_surface(win->wm_base, win->surface);
    xdg_surface_add_listener(win->xdg_surface, &xdg_surface_listener, win);

    win->xdg_toplevel = xdg_surface_get_toplevel(win->xdg_surface);
    xdg_toplevel_add_listener(win->xdg_toplevel, &xdg_toplevel_listener, win);
    xdg_toplevel_set_title(win->xdg_toplevel, title);

    wl_surface_commit(win->surface);
    wl_display_roundtrip(win->display); /* Wait for initial configure */

    create_buffer(&win->buffers[0], win->shm, win->width, win->height);
    create_buffer(&win->buffers[1], win->shm, win->width, win->height);

    *out = win;
    return NELVA_OK;
}

void nelva_window_set_callbacks(nelva_window_t *win, nelva_mouse_fn mouse, nelva_key_fn key) {
    if (!win) return;
    win->mouse_cb = mouse;
    win->key_cb = key;
}

void nelva_window_run(nelva_window_t *win, nelva_draw_fn draw, void *user) {
    win->draw = draw;
    win->user = user;
    win->last_frame_time = nelva_time_now_us();

    while (win->running) {
        /* 1. Process Wayland events (non-blocking) */
        if (wl_display_dispatch_pending(win->display) < 0) break;
        wl_display_flush(win->display);

        /* 2. Find an available buffer to draw into */
        buffer_t *buf = NULL;
        for (int i = 0; i < 2; i++) {
            if (!win->buffers[i].busy) {
                buf = &win->buffers[i];
                break;
            }
        }

        if (buf) {
            u64 now = nelva_time_now_us();
            float dt = (float)(now - win->last_frame_time) / 1e6f;
            win->last_frame_time = now;

            nelva_canvas_t canvas;
            nelva_canvas_init(&canvas, buf->pixels, buf->width, buf->height);
            
            /* 3. Call the main drawing routine */
            win->draw(&canvas, dt, win->user);

            /* 4. Submit to Wayland */
            wl_surface_attach(win->surface, buf->buffer, 0, 0);
            wl_surface_damage_buffer(win->surface, 0, 0, (int32_t)buf->width, (int32_t)buf->height);
            wl_surface_commit(win->surface);

            buf->busy = 1;
        }

        /* 5. Frame pacing (60 FPS target) */
        nelva_time_sleep_us(16000);
    }
}

void nelva_window_destroy(nelva_window_t *win) {
    if (!win) return;

    /* Free buffers */
    for (int i = 0; i < 2; i++) {
        if (win->buffers[i].buffer) wl_buffer_destroy(win->buffers[i].buffer);
        if (win->buffers[i].pixels) munmap(win->buffers[i].pixels, win->buffers[i].size);
    }

    /* Destroy input devices */
    if (win->pointer) wl_pointer_destroy(win->pointer);
    if (win->keyboard) wl_keyboard_destroy(win->keyboard);
    if (win->seat) wl_seat_destroy(win->seat);

    /* Destroy window surfaces */
    if (win->xdg_toplevel) xdg_toplevel_destroy(win->xdg_toplevel);
    if (win->xdg_surface) xdg_surface_destroy(win->xdg_surface);
    if (win->surface) wl_surface_destroy(win->surface);
    if (win->wm_base) xdg_wm_base_destroy(win->wm_base);
    if (win->shm) wl_shm_destroy(win->shm);
    if (win->compositor) wl_compositor_destroy(win->compositor);
    if (win->registry) wl_registry_destroy(win->registry);
    if (win->display) wl_display_disconnect(win->display);

    free(win);
}