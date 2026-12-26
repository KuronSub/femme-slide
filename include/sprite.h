#ifndef FEMME_SLIDE_SPRITE_H
#define FEMME_SLIDE_SPRITE_H

#include <cairo.h>
#include <glib.h>

typedef struct Sprite Sprite;

Sprite *sprite_load(const char *path, int target_height, GError **error);
void sprite_free(Sprite *sprite);

int sprite_get_width(const Sprite *sprite);
int sprite_get_height(const Sprite *sprite);
gboolean sprite_is_static(const Sprite *sprite);

/* Bounding box of the visible (non-transparent) pixels across all frames,
 * within the surface returned by sprite_get_surface() for the same direction. */
void sprite_get_content_box(const Sprite *sprite, gboolean facing_right,
                            int *x, int *y, int *width, int *height);

/* Advances animated sprites using a monotonic timestamp in microseconds.
 * Returns TRUE if the rendered frame changed and a redraw is recommended. */
gboolean sprite_advance(Sprite *sprite, gint64 now_us);

/* Returns a borrowed pointer to the pre-rendered Cairo ARGB32 surface.
 * Valid until the next sprite_advance() or sprite_free() call. */
cairo_surface_t *sprite_get_surface(const Sprite *sprite, gboolean facing_right);

#endif /* FEMME_SLIDE_SPRITE_H */
