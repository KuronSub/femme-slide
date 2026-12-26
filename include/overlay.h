#ifndef FEMME_ROOMBA_OVERLAY_H
#define FEMME_ROOMBA_OVERLAY_H

#include <gtk/gtk.h>
#include "config.h"
#include "sprite.h"

typedef struct Overlay Overlay;

Overlay *overlay_create(GtkApplication *app,
                        const AppConfig *config,
                        Sprite *sprite,
                        GError **error);
void overlay_destroy(Overlay *overlay);
void overlay_present(Overlay *overlay);

#endif /* FEMME_ROOMBA_OVERLAY_H */
