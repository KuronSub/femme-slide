#ifndef FEMME_SLIDE_CONFIG_H
#define FEMME_SLIDE_CONFIG_H

#include <glib.h>
#include "animation.h"

typedef enum {
    LAYER_OVERLAY = 0,
    LAYER_TOP,
    LAYER_BOTTOM
} OverlayLayer;

typedef struct {
    char *image_path;
    int height;
    double speed;
    OverlayLayer layer;
    AnimationMode animation;
    int margin_bottom;
    gboolean flip_default;
    gboolean startup_mode;
} AppConfig;

typedef enum {
    CONFIG_PARSE_OK = 0,
    CONFIG_PARSE_EXIT_OK,
    CONFIG_PARSE_ERROR
} ConfigParseResult;

ConfigParseResult config_parse_args(int *argc, char ***argv, AppConfig *out_config);
void config_clear(AppConfig *config);
const char *config_layer_name(OverlayLayer layer);

#endif /* FEMME_SLIDE_CONFIG_H */
