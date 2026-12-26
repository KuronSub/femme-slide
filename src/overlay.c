#include "overlay.h"

#include <gio/gio.h>
#include <gtk4-layer-shell.h>
#include <math.h>
#include "animation.h"

#ifndef APP_NAMESPACE
#define APP_NAMESPACE "femme-slide"
#endif

struct Overlay {
    GtkWidget *window;
    GtkWidget *drawing_area;
    GtkCssProvider *css_provider;
    cairo_region_t *empty_input_region;
    Sprite *sprite;
    AnimationState anim;
    gboolean flip_default;
    guint tick_id;
    int last_drawn_x;
    int last_drawn_y;
    ScreenEdge last_drawn_edge;
    gboolean last_drawn_dir;
    gboolean has_drawn;
};

static GtkLayerShellLayer to_gtk_layer(OverlayLayer layer) {
    switch (layer) {
        case LAYER_TOP:
            return GTK_LAYER_SHELL_LAYER_TOP;
        case LAYER_BOTTOM:
            return GTK_LAYER_SHELL_LAYER_BOTTOM;
        case LAYER_OVERLAY:
        default:
            return GTK_LAYER_SHELL_LAYER_OVERLAY;
    }
}

static void apply_click_through(Overlay *overlay) {
    if (overlay == NULL || overlay->window == NULL || overlay->empty_input_region == NULL) {
        return;
    }

    GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(overlay->window));
    if (surface != NULL) {
        gdk_surface_set_input_region(surface, overlay->empty_input_region);
    }
}

static void on_window_realize(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    apply_click_through((Overlay *)user_data);
}

static void on_window_map(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    apply_click_through((Overlay *)user_data);
}

static void update_bounds(Overlay *overlay, int width, int height) {
    int x, y, content_w, content_h;
    sprite_get_content_box(overlay->sprite, TRUE, &x, &y, &content_w, &content_h);
    animation_set_bounds(&overlay->anim, (double)width, (double)height,
                         (double)content_w, (double)content_h);
}

static void on_drawing_area_resize(GtkDrawingArea *area, int width, int height, gpointer user_data) {
    (void)area;
    Overlay *overlay = (Overlay *)user_data;

    update_bounds(overlay, width, height);
    apply_click_through(overlay);
    gtk_widget_queue_draw(overlay->drawing_area);
}

/* Maps the visible box (origin at its unrotated top-left) onto the screen so
 * that the sprite's feet always rest against the edge it is travelling along. */
static void edge_transform(cairo_matrix_t *m, ScreenEdge edge,
                           int x, int y, int w, int h) {
    switch (edge) {
        case EDGE_LEFT:
            cairo_matrix_init(m, 0, 1, -1, 0, x + h, y);
            break;
        case EDGE_TOP:
            cairo_matrix_init(m, -1, 0, 0, -1, x + w, y + h);
            break;
        case EDGE_RIGHT:
            cairo_matrix_init(m, 0, -1, 1, 0, x, y + w);
            break;
        case EDGE_BOTTOM:
        default:
            cairo_matrix_init(m, 1, 0, 0, 1, x, y);
            break;
    }
}

static void on_draw(GtkDrawingArea *area,
                    cairo_t *cr,
                    int width,
                    int height,
                    gpointer user_data) {
    (void)area;
    (void)width;
    (void)height;
    Overlay *overlay = (Overlay *)user_data;

    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);

    const gboolean face_unflipped = overlay->flip_default
        ? !overlay->anim.moving_right
        : overlay->anim.moving_right;
    cairo_surface_t *surface = sprite_get_surface(overlay->sprite, face_unflipped);
    if (surface == NULL) {
        return;
    }

    int box_x, box_y, box_w, box_h;
    sprite_get_content_box(overlay->sprite, face_unflipped, &box_x, &box_y, &box_w, &box_h);

    const int draw_x = (int)floor(overlay->anim.x);
    const int draw_y = (int)floor(overlay->anim.y);

    cairo_matrix_t matrix;
    edge_transform(&matrix, overlay->anim.edge, draw_x, draw_y, box_w, box_h);

    cairo_save(cr);
    cairo_transform(cr, &matrix);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_source_surface(cr, surface, (double)-box_x, (double)-box_y);
    cairo_paint(cr);
    cairo_restore(cr);

    overlay->last_drawn_x = draw_x;
    overlay->last_drawn_y = draw_y;
    overlay->last_drawn_edge = overlay->anim.edge;
    overlay->last_drawn_dir = overlay->anim.moving_right;
    overlay->has_drawn = TRUE;
}

static gboolean on_tick(GtkWidget *widget, GdkFrameClock *frame_clock, gpointer user_data) {
    Overlay *overlay = (Overlay *)user_data;
    const gint64 now_us = gdk_frame_clock_get_frame_time(frame_clock);

    const gboolean frame_updated = sprite_advance(overlay->sprite, now_us);
    const int cur_w = gtk_widget_get_width(widget);
    const int cur_h = gtk_widget_get_height(widget);
    if (frame_updated ||
        (cur_w > 0 && (double)cur_w != overlay->anim.viewport_width) ||
        (cur_h > 0 && (double)cur_h != overlay->anim.viewport_height)) {
        update_bounds(overlay, cur_w, cur_h);
    }

    const gboolean moved = animation_step(&overlay->anim, now_us);

    if (!overlay->has_drawn ||
        frame_updated ||
        (moved && ((int)floor(overlay->anim.x) != overlay->last_drawn_x ||
                   (int)floor(overlay->anim.y) != overlay->last_drawn_y ||
                   overlay->anim.edge != overlay->last_drawn_edge ||
                   overlay->anim.moving_right != overlay->last_drawn_dir))) {
        gtk_widget_queue_draw(widget);
    }

    return G_SOURCE_CONTINUE;
}

Overlay *overlay_create(GtkApplication *app,
                        const AppConfig *config,
                        Sprite *sprite,
                        GError **error) {
    if (app == NULL || config == NULL || sprite == NULL) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                            "invalid arguments to overlay_create");
        return NULL;
    }

    if (!gtk_layer_is_supported()) {
        g_set_error_literal(
            error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
            "Wayland compositor does not support zwlr_layer_shell_v1 (ensure you are running "
            "under a supported Wayland compositor such as Niri, not X11 or XWayland)"
        );
        return NULL;
    }

    Overlay *overlay = g_new0(Overlay, 1);
    overlay->sprite = sprite;
    overlay->flip_default = config->flip_default;
    overlay->empty_input_region = cairo_region_create();
    if (cairo_region_status(overlay->empty_input_region) != CAIRO_STATUS_SUCCESS) {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                            "failed to allocate empty Cairo input region");
        overlay_destroy(overlay);
        return NULL;
    }

    animation_init(&overlay->anim, config->animation, config->speed);
    const gboolean fullscreen = (config->animation == ANIMATION_FULLSCREEN);

    GtkWidget *window = gtk_application_window_new(app);
    overlay->window = window;

    gtk_widget_add_css_class(window, "femme-slide-window");
    gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
    /* Must remain resizable so gtk4-layer-shell can stretch the surface
     * across opposite anchors (LEFT + RIGHT) to the full monitor width. */
    gtk_window_set_resizable(GTK_WINDOW(window), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(window), 1, sprite_get_height(sprite));
    gtk_window_set_title(GTK_WINDOW(window), APP_NAMESPACE);

    /* Scoped transparent styling so we never alter global GTK themes. */
    overlay->css_provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(
        overlay->css_provider,
        "window.femme-slide-window, "
        "window.femme-slide-window > * { "
        "  background: transparent; "
        "  background-color: transparent; "
        "  border: none; "
        "  box-shadow: none; "
        "  padding: 0; "
        "  margin: 0; "
        "}"
    );

    GdkDisplay *display = gtk_widget_get_display(window);
    if (display != NULL) {
        gtk_style_context_add_provider_for_display(
            display,
            GTK_STYLE_PROVIDER(overlay->css_provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }

    /* Configure Wayland Layer Shell strictly before realizing/presenting. */
    GtkWindow *gtk_win = GTK_WINDOW(window);
    gtk_layer_init_for_window(gtk_win);
    gtk_layer_set_namespace(gtk_win, APP_NAMESPACE);
    gtk_layer_set_layer(gtk_win, to_gtk_layer(config->layer));
    gtk_layer_set_anchor(gtk_win, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(gtk_win, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor(gtk_win, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    /* Fullscreen needs the whole output; other modes only a bottom strip. */
    gtk_layer_set_anchor(gtk_win, GTK_LAYER_SHELL_EDGE_TOP, fullscreen);
    gtk_layer_set_margin(gtk_win, GTK_LAYER_SHELL_EDGE_BOTTOM, config->margin_bottom);
    /* -1: ignore space reserved by panels and docks, so that the surface
     * edges are the real screen edges. */
    gtk_layer_set_exclusive_zone(gtk_win, -1);
    gtk_layer_set_keyboard_mode(gtk_win, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);

    GtkWidget *drawing_area = gtk_drawing_area_new();
    overlay->drawing_area = drawing_area;
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(drawing_area),
                                        sprite_get_height(sprite));
    gtk_widget_set_hexpand(drawing_area, TRUE);
    gtk_widget_set_vexpand(drawing_area, fullscreen);
    gtk_widget_set_can_target(drawing_area, FALSE);
    gtk_widget_set_can_focus(drawing_area, FALSE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(drawing_area), on_draw, overlay, NULL);

    gtk_window_set_child(gtk_win, drawing_area);

    g_signal_connect(window, "realize", G_CALLBACK(on_window_realize), overlay);
    g_signal_connect(window, "map", G_CALLBACK(on_window_map), overlay);
    g_signal_connect(drawing_area, "resize", G_CALLBACK(on_drawing_area_resize), overlay);

    overlay->tick_id = gtk_widget_add_tick_callback(drawing_area, on_tick, overlay, NULL);

    return overlay;
}

void overlay_present(Overlay *overlay) {
    if (overlay == NULL || overlay->window == NULL) {
        return;
    }

    gtk_window_present(GTK_WINDOW(overlay->window));
    apply_click_through(overlay);
}

void overlay_destroy(Overlay *overlay) {
    if (overlay == NULL) {
        return;
    }

    if (overlay->tick_id != 0 && overlay->drawing_area != NULL) {
        gtk_widget_remove_tick_callback(overlay->drawing_area, overlay->tick_id);
        overlay->tick_id = 0;
    }

    if (overlay->window != NULL) {
        g_signal_handlers_disconnect_by_data(overlay->window, overlay);
        if (overlay->css_provider != NULL) {
            GdkDisplay *display = gtk_widget_get_display(overlay->window);
            if (display != NULL) {
                gtk_style_context_remove_provider_for_display(
                    display, GTK_STYLE_PROVIDER(overlay->css_provider)
                );
            }
        }
        gtk_window_destroy(GTK_WINDOW(overlay->window));
        overlay->window = NULL;
        overlay->drawing_area = NULL;
    }

    g_clear_object(&overlay->css_provider);
    g_clear_pointer(&overlay->empty_input_region, cairo_region_destroy);
    g_free(overlay);
}
