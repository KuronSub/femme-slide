#include "app.h"

#include <gtk/gtk.h>
#include <stdio.h>
#include "overlay.h"
#include "sprite.h"

#ifndef APP_NAME
#define APP_NAME "femme-roomba"
#endif

typedef struct {
    const AppConfig *config;
    Sprite *sprite;
    Overlay *overlay;
    int exit_status;
} AppContext;

static void on_activate(GtkApplication *app, gpointer user_data) {
    AppContext *ctx = (AppContext *)user_data;

    GError *error = NULL;
    ctx->overlay = overlay_create(app, ctx->config, ctx->sprite, &error);
    if (ctx->overlay == NULL) {
        fprintf(stderr, "%s: error: %s\n", APP_NAME,
                error ? error->message : "failed to initialize overlay window");
        g_clear_error(&error);
        ctx->exit_status = 1;
        g_application_quit(G_APPLICATION(app));
        return;
    }

    overlay_present(ctx->overlay);
}

static void on_shutdown(GApplication *app, gpointer user_data) {
    (void)app;
    AppContext *ctx = (AppContext *)user_data;
    g_clear_pointer(&ctx->overlay, overlay_destroy);
}

int app_run(const AppConfig *config) {
    if (config == NULL) {
        return 1;
    }

    /* Fail fast before initializing GTK if the sprite asset cannot be loaded. */
    GError *error = NULL;
    Sprite *sprite = sprite_load(config->image_path, config->height, &error);
    if (sprite == NULL) {
        fprintf(stderr, "%s: error: failed to load image '%s': %s\n",
                APP_NAME,
                config->image_path,
                error ? error->message : "unknown error");
        g_clear_error(&error);
        return 1;
    }

    AppContext ctx = {
        .config = config,
        .sprite = sprite,
        .overlay = NULL,
        .exit_status = 0
    };

    GtkApplication *app = gtk_application_new(
        "io.github.femme-roomba",
        G_APPLICATION_NON_UNIQUE
    );
    if (app == NULL) {
        fprintf(stderr, "%s: error: failed to create GtkApplication\n", APP_NAME);
        sprite_free(sprite);
        return 1;
    }

    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &ctx);
    g_signal_connect(app, "shutdown", G_CALLBACK(on_shutdown), &ctx);

    const int status = g_application_run(G_APPLICATION(app), 0, NULL);

    g_clear_pointer(&ctx.overlay, overlay_destroy);
    g_object_unref(app);
    sprite_free(sprite);

    return (ctx.exit_status != 0) ? ctx.exit_status : status;
}
