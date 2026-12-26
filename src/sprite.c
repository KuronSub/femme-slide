#include "sprite.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

struct Sprite {
    GdkPixbufAnimation *anim;
    GdkPixbufAnimationIter *iter;
    cairo_surface_t *surface_right;
    cairo_surface_t *surface_left;
    int width;
    int height;
    int target_height;
    gboolean is_static;
    gint64 next_frame_time_us;
};

static inline uint32_t pack_premultiplied_argb(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a == 0) {
        return 0U;
    }
    if (a == 255) {
        return ((uint32_t)255U << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
    const uint32_t pr = ((uint32_t)r * a + 127U) / 255U;
    const uint32_t pg = ((uint32_t)g * a + 127U) / 255U;
    const uint32_t pb = ((uint32_t)b * a + 127U) / 255U;
    return ((uint32_t)a << 24) | (pr << 16) | (pg << 8) | pb;
}

static void blit_pixbuf_to_surface(const GdkPixbuf *pixbuf, cairo_surface_t *surface) {
    const int width = gdk_pixbuf_get_width(pixbuf);
    const int height = gdk_pixbuf_get_height(pixbuf);
    const int n_channels = gdk_pixbuf_get_n_channels(pixbuf);
    const int src_stride = gdk_pixbuf_get_rowstride(pixbuf);
    const guchar *src_pixels = gdk_pixbuf_read_pixels(pixbuf);
    const gboolean has_alpha = gdk_pixbuf_get_has_alpha(pixbuf);

    cairo_surface_flush(surface);
    unsigned char *dst_data = cairo_image_surface_get_data(surface);
    const int dst_stride = cairo_image_surface_get_stride(surface);

    for (int y = 0; y < height; y++) {
        const guchar *src_row = src_pixels + (ptrdiff_t)y * src_stride;
        uint32_t *dst_row = (uint32_t *)(void *)(dst_data + (ptrdiff_t)y * dst_stride);

        for (int x = 0; x < width; x++) {
            const guchar *p = src_row + (ptrdiff_t)x * n_channels;
            const uint8_t a = has_alpha ? p[3] : 255U;
            dst_row[x] = pack_premultiplied_argb(p[0], p[1], p[2], a);
        }
    }

    cairo_surface_mark_dirty(surface);
}

static gboolean ensure_surfaces(Sprite *sprite, int width, int height) {
    if (sprite->surface_right != NULL &&
        sprite->surface_left != NULL &&
        sprite->width == width &&
        sprite->height == height) {
        return TRUE;
    }

    cairo_surface_t *new_right = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_surface_t *new_left = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);

    if (cairo_surface_status(new_right) != CAIRO_STATUS_SUCCESS ||
        cairo_surface_status(new_left) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(new_right);
        cairo_surface_destroy(new_left);
        return FALSE;
    }

    g_clear_pointer(&sprite->surface_right, cairo_surface_destroy);
    g_clear_pointer(&sprite->surface_left, cairo_surface_destroy);

    sprite->surface_right = new_right;
    sprite->surface_left = new_left;
    sprite->width = width;
    sprite->height = height;
    return TRUE;
}

static gboolean update_surfaces_from_pixbuf(Sprite *sprite,
                                            GdkPixbuf *source,
                                            GError **error) {
    if (source == NULL) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                            "image loader returned an empty frame");
        return FALSE;
    }

    const int src_w = gdk_pixbuf_get_width(source);
    const int src_h = gdk_pixbuf_get_height(source);
    if (src_w <= 0 || src_h <= 0) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                            "image has invalid dimensions");
        return FALSE;
    }

    const int dst_h = sprite->target_height;
    const double scaled_w_raw = ((double)src_w * (double)dst_h) / (double)src_h;
    const int dst_w = MAX(1, (int)lround(scaled_w_raw));

    GdkPixbuf *scaled = NULL;
    if (src_w == dst_w && src_h == dst_h) {
        scaled = g_object_ref(source);
    } else {
        scaled = gdk_pixbuf_scale_simple(source, dst_w, dst_h, GDK_INTERP_BILINEAR);
        if (scaled == NULL) {
            g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                                "failed to scale sprite image");
            return FALSE;
        }
    }

    GdkPixbuf *flipped = gdk_pixbuf_flip(scaled, TRUE);
    if (flipped == NULL) {
        g_object_unref(scaled);
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                            "failed to horizontally flip sprite image");
        return FALSE;
    }

    if (!ensure_surfaces(sprite, dst_w, dst_h)) {
        g_object_unref(flipped);
        g_object_unref(scaled);
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                            "failed to allocate Cairo image surfaces");
        return FALSE;
    }

    blit_pixbuf_to_surface(scaled, sprite->surface_right);
    blit_pixbuf_to_surface(flipped, sprite->surface_left);

    g_object_unref(flipped);
    g_object_unref(scaled);
    return TRUE;
}

static gint64 compute_next_frame_time_us(GdkPixbufAnimationIter *iter, gint64 now_us) {
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    const int delay_ms = gdk_pixbuf_animation_iter_get_delay_time(iter);
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (delay_ms < 0) {
        return G_MAXINT64;
    }
    const int clamped_ms = MAX(delay_ms, 10);
    return now_us + (gint64)clamped_ms * 1000;
}

Sprite *sprite_load(const char *path, int target_height, GError **error) {
    if (path == NULL || path[0] == '\0' || target_height <= 0) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                            "invalid sprite path or target height");
        return NULL;
    }

    /* GdkPixbufAnimation is deprecated in gdk-pixbuf 2.44+ but required here
     * for animated GIF/WebP support via GdkPixbuf animation loaders. */
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    GdkPixbufAnimation *anim = gdk_pixbuf_animation_new_from_file(path, error);
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (anim == NULL) {
        return NULL;
    }

    Sprite *sprite = g_new0(Sprite, 1);
    sprite->target_height = target_height;
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    sprite->is_static = gdk_pixbuf_animation_is_static_image(anim);
    G_GNUC_END_IGNORE_DEPRECATIONS

    if (sprite->is_static) {
        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        GdkPixbuf *pixbuf = gdk_pixbuf_animation_get_static_image(anim);
        G_GNUC_END_IGNORE_DEPRECATIONS
        if (!update_surfaces_from_pixbuf(sprite, pixbuf, error)) {
            g_object_unref(anim);
            sprite_free(sprite);
            return NULL;
        }
        /* Static sprite surfaces are pre-rendered; release loader object immediately. */
        g_object_unref(anim);
        sprite->next_frame_time_us = G_MAXINT64;
        return sprite;
    }

    sprite->anim = anim;
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    sprite->iter = gdk_pixbuf_animation_get_iter(anim, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (sprite->iter == NULL) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                            "failed to create animation iterator");
        sprite_free(sprite);
        return NULL;
    }

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    GdkPixbuf *frame = gdk_pixbuf_animation_iter_get_pixbuf(sprite->iter);
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (!update_surfaces_from_pixbuf(sprite, frame, error)) {
        sprite_free(sprite);
        return NULL;
    }

    sprite->next_frame_time_us = compute_next_frame_time_us(sprite->iter, g_get_monotonic_time());
    return sprite;
}

void sprite_free(Sprite *sprite) {
    if (sprite == NULL) {
        return;
    }

    g_clear_pointer(&sprite->surface_right, cairo_surface_destroy);
    g_clear_pointer(&sprite->surface_left, cairo_surface_destroy);
    g_clear_object(&sprite->iter);
    g_clear_object(&sprite->anim);
    g_free(sprite);
}

int sprite_get_width(const Sprite *sprite) {
    return (sprite != NULL) ? sprite->width : 0;
}

int sprite_get_height(const Sprite *sprite) {
    return (sprite != NULL) ? sprite->height : 0;
}

gboolean sprite_is_static(const Sprite *sprite) {
    return (sprite != NULL) ? sprite->is_static : TRUE;
}

gboolean sprite_advance(Sprite *sprite, gint64 now_us) {
    if (sprite == NULL || sprite->is_static || sprite->iter == NULL) {
        return FALSE;
    }

    if (now_us < sprite->next_frame_time_us) {
        return FALSE;
    }

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    const gboolean frame_changed = gdk_pixbuf_animation_iter_advance(sprite->iter, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS
    sprite->next_frame_time_us = compute_next_frame_time_us(sprite->iter, now_us);

    if (!frame_changed) {
        return FALSE;
    }

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    GdkPixbuf *frame = gdk_pixbuf_animation_iter_get_pixbuf(sprite->iter);
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (frame == NULL) {
        return FALSE;
    }

    GError *err = NULL;
    if (!update_surfaces_from_pixbuf(sprite, frame, &err)) {
        g_warning("failed to update animated sprite frame: %s",
                  err ? err->message : "unknown error");
        g_clear_error(&err);
        return FALSE;
    }

    return TRUE;
}

cairo_surface_t *sprite_get_surface(const Sprite *sprite, gboolean facing_right) {
    if (sprite == NULL) {
        return NULL;
    }
    return facing_right ? sprite->surface_right : sprite->surface_left;
}
