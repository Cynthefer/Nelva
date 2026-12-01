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

typedef struct {
    struct wl_buffer *buffer;
    u32 *pixels;
    u32  width;
    u32  height;
    u32  stride;
    size_t size;
    int  busy;
} buffer_t;

struct nelva_window {
    struct wl_display    *display;
    struct wl_registry   *registry;
    struct wl_compositor *compositor;
    struct wl_shm        *shm;
    struct xdg_wm_base   *wm_base;
    struct xdg_surface   *xdg_surface;
    struct xdg_toplevel  *xdg_toplevel;
    struct wl_surface    *surface;

    u32 width;
    u32 height;
    int running;
    
    buffer_t buffers[2];
    buffer_t *current_buffer;

    nelva_draw_fn draw;
    void *user;
    u64 last_frame_time;
};

/* --- SHM buffer creation (using memfd_create) --- */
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

/* --- Wayland Callbacks --- */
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
    if (w > 0 && h > 0) {
        win->width = (u32)w;
        win->height = (u32)h;
        /* Re-create buffers on resize (simplified for Phase 2) */
        create_buffer(&win->buffers[0], win->shm, win->width, win->height);
        create_buffer(&win->buffers[1], win->shm, win->width, win->height);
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
    }
}
static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data; (void)registry; (void)name;
}
static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove
};

/* --- Public API --- */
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
    win->current_buffer = &win->buffers[0];

    *out = win;
    return NELVA_OK;
}

void nelva_window_run(nelva_window_t *win, nelva_draw_fn draw, void *user) {
    win->draw = draw;
    win->user = user;
    win->last_frame_time = nelva_time_now_us();

    while (win->running) {
        /* Wayland event processing (non-blocking) */
        if (wl_display_dispatch_pending(win->display) < 0) break;
        wl_display_flush(win->display);

        /* Find an available buffer */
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
            
            win->draw(&canvas, dt, win->user);

            wl_surface_attach(win->surface, buf->buffer, 0, 0);
            wl_surface_damage_buffer(win->surface, 0, 0, (int32_t)buf->width, (int32_t)buf->height);
            wl_surface_commit(win->surface);

            buf->busy = 1;
        }

        /* Frame pacing ~60 FPS */
        nelva_time_sleep_us(16000);
    }
}

void nelva_window_destroy(nelva_window_t *win) {
    if (!win) return;

    for (int i = 0; i < 2; i++) {
        if (win->buffers[i].buffer) wl_buffer_destroy(win->buffers[i].buffer);
        if (win->buffers[i].pixels) munmap(win->buffers[i].pixels, win->buffers[i].size);
    }

    if (win->xdg_toplevel) xdg_toplevel_destroy(win->xdg_toplevel);
    if (win->xdg_surface)  xdg_surface_destroy(win->xdg_surface);
    if (win->surface)      wl_surface_destroy(win->surface);
    if (win->wm_base)      xdg_wm_base_destroy(win->wm_base);
    if (win->shm)          wl_shm_destroy(win->shm);
    if (win->compositor)   wl_compositor_destroy(win->compositor);
    if (win->registry)     wl_registry_destroy(win->registry);
    if (win->display)      wl_display_disconnect(win->display);

    free(win);
}