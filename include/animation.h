#ifndef FEMME_SLIDE_ANIMATION_H
#define FEMME_SLIDE_ANIMATION_H

#include <glib.h>

typedef enum {
    ANIMATION_DEFAULT = 0, /* Right to left along the bottom, looping */
    ANIMATION_BOUNCE,      /* Back and forth, turning at each corner */
    ANIMATION_INVERTED,    /* Left to right along the bottom, looping */
    ANIMATION_FULLSCREEN   /* Around all four screen edges, looping */
} AnimationMode;

typedef enum {
    EDGE_BOTTOM = 0,
    EDGE_LEFT,
    EDGE_TOP,
    EDGE_RIGHT
} ScreenEdge;

typedef struct {
    AnimationMode mode;
    double speed;
    double progress; /* Distance travelled within the current loop */
    double viewport_width;
    double viewport_height;
    /* Size of the sprite's visible pixels, excluding transparent padding. */
    double content_width;
    double content_height;
    /* Top-left corner of the visible box on screen. On EDGE_LEFT and
     * EDGE_RIGHT the sprite is rotated, so the box's width and height swap. */
    double x;
    double y;
    ScreenEdge edge;
    gboolean moving_right; /* Heading in the sprite's own (unrotated) frame */
    gint64 last_time_us;
    gboolean initialized;
} AnimationState;

void animation_init(AnimationState *state, AnimationMode mode, double speed);
void animation_set_bounds(AnimationState *state,
                          double viewport_width,
                          double viewport_height,
                          double content_width,
                          double content_height);

/* Advances the position using a monotonic timestamp in microseconds.
 * Returns TRUE if position, edge or direction changed. */
gboolean animation_step(AnimationState *state, gint64 now_us);

#endif /* FEMME_SLIDE_ANIMATION_H */
