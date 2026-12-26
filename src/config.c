#include "config.h"

#include <glib/gstdio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef APP_NAME
#define APP_NAME "femme-slide"
#endif

#ifndef APP_VERSION
#define APP_VERSION "1.1"
#endif

#ifndef APP_DEFAULT_ASSET
#define APP_DEFAULT_ASSET "/usr/local/share/femme-slide/femmeslide.gif"
#endif

#define DEFAULT_HEIGHT 140
#define MAX_HEIGHT 4096
#define DEFAULT_SPEED 40.0
#define MAX_SPEED 10000.0
#define DEFAULT_MARGIN_BOTTOM 0
#define MAX_MARGIN_BOTTOM 4096

static gboolean parse_layer(const char *value, OverlayLayer *out_layer) {
    if (value == NULL || out_layer == NULL) {
        return FALSE;
    }

    if (g_ascii_strcasecmp(value, "overlay") == 0) {
        *out_layer = LAYER_OVERLAY;
        return TRUE;
    }
    if (g_ascii_strcasecmp(value, "top") == 0) {
        *out_layer = LAYER_TOP;
        return TRUE;
    }
    if (g_ascii_strcasecmp(value, "bottom") == 0) {
        *out_layer = LAYER_BOTTOM;
        return TRUE;
    }
    return FALSE;
}

static gboolean parse_animation(const char *value, AnimationMode *out_mode) {
    static const struct {
        const char *name;
        AnimationMode mode;
    } modes[] = {
        { "default", ANIMATION_DEFAULT },
        { "bounce", ANIMATION_BOUNCE },
        { "inverted", ANIMATION_INVERTED },
        { "fullscreen", ANIMATION_FULLSCREEN },
    };

    for (gsize i = 0; i < G_N_ELEMENTS(modes); i++) {
        if (g_ascii_strcasecmp(value, modes[i].name) == 0) {
            *out_mode = modes[i].mode;
            return TRUE;
        }
    }
    return FALSE;
}

const char *config_layer_name(OverlayLayer layer) {
    switch (layer) {
        case LAYER_OVERLAY:
            return "overlay";
        case LAYER_TOP:
            return "top";
        case LAYER_BOTTOM:
            return "bottom";
        default:
            return "unknown";
    }
}

void config_clear(AppConfig *config) {
    if (config == NULL) {
        return;
    }
    g_clear_pointer(&config->image_path, g_free);
}

ConfigParseResult config_parse_args(int *argc, char ***argv, AppConfig *out_config) {
    if (argc == NULL || argv == NULL || out_config == NULL) {
        return CONFIG_PARSE_ERROR;
    }

    memset(out_config, 0, sizeof(*out_config));
    out_config->height = DEFAULT_HEIGHT;
    out_config->speed = DEFAULT_SPEED;
    out_config->layer = LAYER_OVERLAY;
    out_config->margin_bottom = DEFAULT_MARGIN_BOTTOM;

    char *image_path = NULL;
    int height = DEFAULT_HEIGHT;
    double speed = DEFAULT_SPEED;
    char *layer_str = NULL;
    char *animation_str = NULL;
    int margin_bottom = DEFAULT_MARGIN_BOTTOM;
    gboolean flip_default = FALSE;
    gboolean startup_mode = FALSE;
    gboolean show_version = FALSE;

    const GOptionEntry entries[] = {
        { "image", 'i', G_OPTION_FLAG_NONE, G_OPTION_ARG_FILENAME, &image_path,
          "Path or file:// URI to sprite image (PNG, GIF, or WebP)", "PATH" },
        { "height", 'H', G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &height,
          "Sprite height in logical pixels (default: 140)", "PIXELS" },
        { "speed", 's', G_OPTION_FLAG_NONE, G_OPTION_ARG_DOUBLE, &speed,
          "Movement speed in pixels per second (default: 40)", "PIXELS_PER_SECOND" },
        { "animation", 'a', G_OPTION_FLAG_NONE, G_OPTION_ARG_STRING, &animation_str,
          "default (right to left), bounce, inverted (left to right), "
          "or fullscreen (all four edges)", "MODE" },
        { "layer", 'l', G_OPTION_FLAG_NONE, G_OPTION_ARG_STRING, &layer_str,
          "Wayland layer: overlay, top, or bottom (default: overlay)", "LAYER" },
        { "margin-bottom", 'm', G_OPTION_FLAG_NONE, G_OPTION_ARG_INT, &margin_bottom,
          "Bottom margin in logical pixels (default: 0)", "PIXELS" },
        { "flip", 'f', G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &flip_default,
          "Invert horizontal flip (use when source image faces left)", NULL },
        { "startup", 'S', G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &startup_mode,
          "Startup mode: use default sprite with horizontal flip enabled", NULL },
        { "version", 'v', G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &show_version,
          "Print version information and exit", NULL },
        G_OPTION_ENTRY_NULL
    };

    GOptionContext *context = g_option_context_new("- Wayland desktop sprite overlay");
    g_option_context_set_summary(
        context,
        "Displays a transparent, click-through sprite sliding along the screen edges."
    );
    g_option_context_add_main_entries(context, entries, NULL);

    GError *error = NULL;
    if (!g_option_context_parse(context, argc, argv, &error)) {
        fprintf(stderr, "%s: error: %s\n", APP_NAME, error ? error->message : "invalid arguments");
        g_clear_error(&error);
        g_option_context_free(context);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    g_option_context_free(context);

    if (show_version) {
        printf("%s %s\n", APP_NAME, APP_VERSION);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_EXIT_OK;
    }

    if (*argc > 1) {
        fprintf(stderr, "%s: error: unexpected positional argument '%s'\n", APP_NAME, (*argv)[1]);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (startup_mode) {
        if (image_path == NULL || image_path[0] == '\0') {
            g_free(image_path);
            image_path = g_strdup(APP_DEFAULT_ASSET);
        }
        flip_default = TRUE;
    }

    if (image_path == NULL || image_path[0] == '\0') {
        fprintf(stderr, "%s: error: --image PATH is required (or pass --startup)\n", APP_NAME);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (g_str_has_prefix(image_path, "file://")) {
        char *decoded = g_filename_from_uri(image_path, NULL, &error);
        if (decoded == NULL) {
            fprintf(stderr, "%s: error: invalid file URI '%s': %s\n",
                    APP_NAME, image_path, error ? error->message : "unknown error");
            g_clear_error(&error);
            g_free(image_path);
            g_free(layer_str);
            g_free(animation_str);
        g_free(animation_str);
            return CONFIG_PARSE_ERROR;
        }
        g_free(image_path);
        image_path = decoded;
    }

    GStatBuf st;
    if (g_stat(image_path, &st) != 0) {
        fprintf(stderr, "%s: error: image file not found or inaccessible: %s\n", APP_NAME, image_path);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (!S_ISREG(st.st_mode)) {
        fprintf(stderr, "%s: error: image path is not a regular file: %s\n", APP_NAME, image_path);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (g_access(image_path, R_OK) != 0) {
        fprintf(stderr, "%s: error: image file is not readable: %s\n", APP_NAME, image_path);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (height < 1 || height > MAX_HEIGHT) {
        fprintf(stderr, "%s: error: --height must be between 1 and %d (got %d)\n",
                APP_NAME, MAX_HEIGHT, height);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (!isfinite(speed) || speed < 0.0 || speed > MAX_SPEED) {
        fprintf(stderr, "%s: error: --speed must be a finite number between 0 and %.0f (got %g)\n",
                APP_NAME, MAX_SPEED, speed);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    if (margin_bottom < 0 || margin_bottom > MAX_MARGIN_BOTTOM) {
        fprintf(stderr, "%s: error: --margin-bottom must be between 0 and %d (got %d)\n",
                APP_NAME, MAX_MARGIN_BOTTOM, margin_bottom);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    OverlayLayer layer = LAYER_OVERLAY;
    if (layer_str != NULL) {
        if (!parse_layer(layer_str, &layer)) {
            fprintf(stderr, "%s: error: --layer must be one of overlay, top, bottom (got '%s')\n",
                    APP_NAME, layer_str);
            g_free(image_path);
            g_free(layer_str);
            g_free(animation_str);
        g_free(animation_str);
            return CONFIG_PARSE_ERROR;
        }
    }

    AnimationMode animation = ANIMATION_DEFAULT;
    if (animation_str != NULL && !parse_animation(animation_str, &animation)) {
        fprintf(stderr,
                "%s: error: --animation must be one of default, bounce, inverted, "
                "fullscreen (got '%s')\n",
                APP_NAME, animation_str);
        g_free(image_path);
        g_free(layer_str);
        g_free(animation_str);
        return CONFIG_PARSE_ERROR;
    }

    g_free(layer_str);
    g_free(animation_str);

    out_config->animation = animation;
    out_config->image_path = image_path;
    out_config->height = height;
    out_config->speed = speed;
    out_config->layer = layer;
    out_config->margin_bottom = margin_bottom;
    out_config->flip_default = flip_default;
    out_config->startup_mode = startup_mode;
    return CONFIG_PARSE_OK;
}
