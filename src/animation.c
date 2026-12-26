#include "animation.h"

#include <math.h>

#define MAX_DELTA_SECONDS 0.1
#define MICROSECONDS_PER_SECOND 1000000.0

/* Length of one complete loop for the current mode, or 0 if nothing can move. */
static double loop_length(const AnimationState *state) {
    const double span_x = MAX(state->viewport_width - state->content_width, 0.0);
    const double span_y = MAX(state->viewport_height - state->content_width, 0.0);

    if (state->viewport_width <= 0.0 || state->content_width <= 0.0) {
        return 0.0;
    }

    switch (state->mode) {
        case ANIMATION_BOUNCE:
            return 2.0 * span_x;
        case ANIMATION_FULLSCREEN:
            return 2.0 * (span_x + span_y);
        case ANIMATION_DEFAULT:
        case ANIMATION_INVERTED:
        default:
            /* Fully off one side to fully off the other. */
            return state->viewport_width + state->content_width;
    }
}

/* Derives x, y, edge and heading from the distance travelled. */
static void update_position(AnimationState *state) {
    const double span_x = MAX(state->viewport_width - state->content_width, 0.0);
    const double bottom_y = state->viewport_height - state->content_height;
    double p = state->progress;

    state->edge = EDGE_BOTTOM;
    state->y = bottom_y;

    switch (state->mode) {
        case ANIMATION_BOUNCE:
            state->moving_right = (p < span_x) || (span_x <= 0.0);
            state->x = state->moving_right ? MIN(p, span_x) : MAX(2.0 * span_x - p, 0.0);
            break;

        case ANIMATION_FULLSCREEN: {
            /* Along the sides the rotated sprite is content_width tall. */
            const double span_y = MAX(state->viewport_height - state->content_width, 0.0);
            state->moving_right = FALSE;

            if (p < span_x) {                       /* bottom: right -> left */
                state->x = span_x - p;
                break;
            }
            p -= span_x;
            if (p < span_y) {                       /* left: bottom -> top */
                state->edge = EDGE_LEFT;
                state->x = 0.0;
                state->y = span_y - p;
                break;
            }
            p -= span_y;
            if (p < span_x) {                       /* top: left -> right */
                state->edge = EDGE_TOP;
                state->x = p;
                state->y = 0.0;
                break;
            }
            p -= span_x;                            /* right: top -> bottom */
            state->edge = EDGE_RIGHT;
            state->x = state->viewport_width - state->content_height;
            state->y = MIN(p, span_y);
            break;
        }

        case ANIMATION_INVERTED:
        case ANIMATION_DEFAULT:
        default:
            /* With speed 0, park fully visible at the starting side. */
            if (state->speed <= 0.0) {
                p = state->content_width;
            }
            state->moving_right = (state->mode == ANIMATION_INVERTED);
            state->x = state->moving_right ? p - state->content_width
                                           : state->viewport_width - p;
            break;
    }
}

void animation_init(AnimationState *state, AnimationMode mode, double speed) {
    if (state == NULL) {
        return;
    }

    *state = (AnimationState){0};
    state->mode = mode;
    state->speed = (isfinite(speed) && speed >= 0.0) ? speed : 0.0;
    state->edge = EDGE_BOTTOM;
    state->moving_right = (mode == ANIMATION_BOUNCE || mode == ANIMATION_INVERTED);
}

void animation_set_bounds(AnimationState *state,
                          double viewport_width,
                          double viewport_height,
                          double content_width,
                          double content_height) {
    if (state == NULL) {
        return;
    }

    state->viewport_width = MAX(viewport_width, 0.0);
    state->viewport_height = MAX(viewport_height, 0.0);
    state->content_width = MAX(content_width, 0.0);
    state->content_height = MAX(content_height, 0.0);

    const double length = loop_length(state);
    if (length > 0.0) {
        state->progress = fmod(state->progress, length);
    }
    update_position(state);
}

gboolean animation_step(AnimationState *state, gint64 now_us) {
    if (state == NULL) {
        return FALSE;
    }

    if (!state->initialized) {
        state->last_time_us = now_us;
        state->initialized = TRUE;
        return TRUE;
    }

    if (now_us <= state->last_time_us) {
        return FALSE;
    }

    double dt = (double)(now_us - state->last_time_us) / MICROSECONDS_PER_SECOND;
    state->last_time_us = now_us;

    if (dt > MAX_DELTA_SECONDS) {
        dt = MAX_DELTA_SECONDS;
    }

    const double length = loop_length(state);
    if (state->speed <= 0.0 || length <= 0.0) {
        return FALSE;
    }

    const double prev_x = state->x;
    const double prev_y = state->y;
    const ScreenEdge prev_edge = state->edge;
    const gboolean prev_dir = state->moving_right;

    state->progress = fmod(state->progress + state->speed * dt, length);
    update_position(state);

    return state->x != prev_x || state->y != prev_y ||
           state->edge != prev_edge || state->moving_right != prev_dir;
}
