#include "animation.h"

#include <math.h>

#define MAX_DELTA_SECONDS 0.1
#define MICROSECONDS_PER_SECOND 1000000.0

static double clamp_x(double x, double max_x) {
    if (max_x <= 0.0) {
        return 0.0;
    }
    if (x < 0.0) {
        return 0.0;
    }
    if (x > max_x) {
        return max_x;
    }
    return x;
}

void animation_init(AnimationState *state, double speed, double sprite_width) {
    if (state == NULL) {
        return;
    }

    state->x = 0.0;
    state->speed = (isfinite(speed) && speed >= 0.0) ? speed : 0.0;
    state->sprite_width = (sprite_width > 0.0) ? sprite_width : 0.0;
    state->viewport_width = 0.0;
    state->moving_right = TRUE;
    state->last_time_us = 0;
    state->initialized = FALSE;
}

void animation_set_bounds(AnimationState *state, double viewport_width, double sprite_width) {
    if (state == NULL) {
        return;
    }

    state->viewport_width = (viewport_width > 0.0) ? viewport_width : 0.0;
    state->sprite_width = (sprite_width > 0.0) ? sprite_width : 0.0;

    const double max_x = state->viewport_width - state->sprite_width;
    state->x = clamp_x(state->x, max_x);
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

    if (state->speed <= 0.0 || state->viewport_width <= state->sprite_width) {
        const double prev_x = state->x;
        state->x = 0.0;
        return (prev_x != state->x);
    }

    const double max_x = state->viewport_width - state->sprite_width;
    const double prev_x = state->x;
    const gboolean prev_dir = state->moving_right;

    const double delta = state->speed * dt;
    if (state->moving_right) {
        state->x += delta;
        if (state->x >= max_x) {
            state->x = max_x;
            state->moving_right = FALSE;
        }
    } else {
        state->x -= delta;
        if (state->x <= 0.0) {
            state->x = 0.0;
            state->moving_right = TRUE;
        }
    }

    return (state->x != prev_x) || (state->moving_right != prev_dir);
}
