#ifndef FEMME_ROOMBA_SPRITE_H
#define FEMME_ROOMBA_SPRITE_H

#include <cairo.h>
#include <glib.h>

typedef struct Sprite Sprite;

Sprite *sprite_load(const char *path, int target_height, GError **error);
void sprite_free(Sprite *sprite);

int sprite_get_width(const Sprite *sprite);
int sprite_get_height(const Sprite *sprite);
gboolean sprite_is_static(const Sprite *sprite);

/* Advances animated sprites using a monotonic timestamp in microseconds.
 * Returns TRUE if the rendered frame changed and a redraw is recommended. */
gboolean sprite_advance(Sprite *sprite, gint64 now_us);

/* Returns a borrowed pointer to the pre-rendered Cairo ARGB32 surface.
 * Valid until the next sprite_advance() or sprite_free() call. */
cairo_surface_t *sprite_get_surface(const Sprite *sprite, gboolean facing_right);

#endif /* FEMME_ROOMBA_SPRITE_H */
