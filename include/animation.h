#ifndef FEMME_ROOMBA_ANIMATION_H
#define FEMME_ROOMBA_ANIMATION_H

#include <glib.h>

typedef struct {
    double x;
    double speed;
    double sprite_width;
    double viewport_width;
    gboolean moving_right;
    gint64 last_time_us;
    gboolean initialized;
} AnimationState;

void animation_init(AnimationState *state, double speed, double sprite_width);
void animation_set_bounds(AnimationState *state, double viewport_width, double sprite_width);

/* Advances horizontal position using a monotonic timestamp in microseconds.
 * Returns TRUE if position or direction changed. */
gboolean animation_step(AnimationState *state, gint64 now_us);

#endif /* FEMME_ROOMBA_ANIMATION_H */
