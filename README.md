# Femme Slide

A lightweight, standalone native Wayland desktop overlay written in **C17** using **GTK4**, **gtk4-layer-shell**, **Cairo**, and **GdkPixbuf**. It displays a transparent, click-through character sprite gliding horizontally across the bottom edge of your screen, bouncing and flipping direction at both screen boundaries.
## Version 1.1
- Added some new animation: `default` (Left to Right), `inverted` (Right to Left), `fullscreen` (All 4 side of the screen), `bounce`(Bounce when hitting the corner.)
## Version 1.0.0
- **No Python**, no Electron, no Qt, no SDL, no X11/XWayland.
- **No floating windows**: uses the Wayland `zwlr_layer_shell_v1` protocol (`femme-slide` namespace, exclusive zone `0`, keyboard interactivity `NONE`).
- **True click-through**: applies an empty Cairo input region (`cairo_region_create()`) to the underlying `GdkSurface` on realize, map, and resize.
- **Smooth frame-clock animation**: driven by `gtk_widget_add_tick_callback()` with monotonic frame delta time (`dt`).
- **Zero per-frame decoding or heap allocations**: static sprites are scaled, horizontally flipped, and pre-rendered into `CAIRO_FORMAT_ARGB32` surfaces once at startup. Animated GIF/WebP frames advance only when their frame delay elapses.
- **Fully independent**: works with or without iNiR or QuickShell and never modifies desktop configs or global GTK themes.

## Quick Start

```bash
# Install on Arch Linux / pacman-based distros
chmod +x install.sh uninstall.sh
./install.sh

# Run with the default sprite (faces left by default, so pass --flip)
femme-slide --image /usr/local/share/femme-slide/femmeslide.gif --flip

# Run in the background (so you can close the terminal)
nohup femme-slide --image /usr/local/share/femme-slide/femmeslide.gif --flip >/dev/null 2>&1 &

# Stop it
pkill -x femme-slide
```

## Project Structure

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── install.sh
├── uninstall.sh
├── assets/
│   └── femmeslide.gif
├── include/
│   ├── animation.h
│   ├── app.h
│   ├── config.h
│   ├── overlay.h
│   └── sprite.h
└── src/
    ├── animation.c
    ├── app.c
    ├── config.c
    ├── main.c
    ├── overlay.c
    └── sprite.c
```

## Dependencies (Arch Linux / pacman)

```bash
sudo pacman -S --needed gcc cmake ninja pkgconf gtk4 gtk4-layer-shell cairo gdk-pixbuf2 glib2
```

For animated WebP sprite support, optionally install:

```bash
sudo pacman -S --needed webp-pixbuf-loader
```

## Manual Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

The compiled executable is `build/femme-slide`.

> **Note on `libgtk4-layer-shell.so` load order:** `CMakeLists.txt` links `gtk4-layer-shell-0` **before** `gtk4` with `-Wl,--no-as-needed`, placing `libgtk4-layer-shell.so` ahead of `libgtk-4.so` in the binary's `DT_NEEDED` table. This avoids needing `LD_PRELOAD` at runtime.

You can verify the link order after building:

```bash
readelf -d build/femme-slide | grep NEEDED
```

`libgtk4-layer-shell.so` should appear before `libgtk-4.so`.

## Install and Uninstall

### Install

```bash
chmod +x install.sh uninstall.sh
./install.sh
```

`install.sh`:
1. Verifies Arch Linux / `pacman` availability.
2. Installs required dependencies with `pacman -S --needed` (never runs `pacman -Syu`).
3. Builds in Release mode using CMake + Ninja.
4. Installs `/usr/local/bin/femme-slide` (`0755`) and `/usr/local/share/femme-slide/femmeslide.gif` (`0644`).
5. Does **not** modify Niri, iNiR, or global GTK configuration files.

### Uninstall

```bash
./uninstall.sh
```

Removes `/usr/local/bin/femme-slide` and `/usr/local/share/femme-slide/femmeslide.gif`. Removes `/usr/local/share/femme-slide/` only if it is empty, preserving any user-provided images.

## CLI Options & Usage Examples

| Option | Description | Default |
| --- | --- | --- |
| `-i`, `--image PATH` | Path or `file://` URI to sprite image (PNG, GIF, or WebP) | required unless `--startup` |
| `-H`, `--height PIXELS` | Target sprite height in logical pixels (`1..4096`), aspect ratio preserved | `140` |
| `-s`, `--speed PIXELS_PER_SECOND` | Horizontal glide speed (`0..10000`) | `40` |
| `-a`, `--animation=MODE` | default (right to left), bounce, inverted (left to right), or fullscreen (all four edges) | `default` |
| `-l`, `--layer overlay\|top\|bottom` | Wayland layer-shell layer | `overlay` |
| `-m`, `--margin-bottom PIXELS` | Distance from the bottom edge in logical pixels (`0..4096`) | `0` |
| `-f`, `--flip` | Invert horizontal flip (use when the source image faces left) | `false` |
| `-S`, `--startup` | Startup mode: uses default `/usr/local/share/femme-slide/femmeslide.gif` with `--flip` enabled | `false` |
| `-v`, `--version` | Print version and exit | — |
| `-h`, `--help` | Show CLI help and exit | — |

### Common Examples

```bash
# 1. Default animated GIF sprite with calm glide speed (40 px/s)
femme-slide --image /usr/local/share/femme-slide/femmeslide.gif --flip

# 2. Custom animated GIF (both plain paths and file:// URIs work)
femme-slide --image ~/path/to/sprite.gif

# 3. If your GIF/PNG faces LEFT by default, add --flip so it faces the direction it moves
femme-slide --image ~/path/to/sprite.gif --flip

# 4. Slower or faster glide
femme-slide --image ~/path/to/sprite.gif --flip --speed 25
femme-slide --image ~/path/to/sprite.gif --flip --speed 80

# 5. Smaller sprite on the bottom layer, lifted 40px above a dock/bar
femme-slide --image ~/path/to/sprite.gif --height 96 --layer bottom --margin-bottom 40

# 6. Silence the harmless GTK4 Vulkan swapchain resize warning on startup
GSK_RENDERER=cairo femme-slide --image ~/path/to/sprite.gif --flip

# 7. Stop running instance(s)
pkill -x femme-slide
```

### Updating After Rebuilding

If you already installed once and rebuilt with `cmake --build build --parallel`:

```bash
sudo install -Dm755 build/femme-slide /usr/local/bin/femme-slide
```

## Optional Niri Integration

Add the following to your `~/.config/niri/config.kdl` (not modified automatically by installation):

```kdl
layer-rule {
    match namespace="^femme-slide$"
    shadow {
        off
    }
}

// Startup mode (uses default femmeslide.gif with flipping enabled):
spawn-at-startup "/usr/local/bin/femme-slide" "--startup"

// Or customize speed / height / another sprite:
// spawn-at-startup "/usr/local/bin/femme-slide" "--startup" "--speed" "30"
// spawn-at-startup "/usr/local/bin/femme-slide" "--image" "/home/YOU/path/to/sprite.gif" "--flip" "--speed" "35"
```

After reloading Niri, you can inspect the active layer surface:

```bash
niri msg layers
```

You should see a surface with namespace `femme-slide` on your configured layer (`Overlay`, `Top`, or `Bottom`).

To validate a Niri config file before reloading:

```bash
niri validate -c ~/.config/niri/config.kdl
```

## Optional iNiR Integration

Femme Slide is **not** a QuickShell/QML widget and should not be imported into iNiR's internal widget tree. If you use iNiR, launch Femme Slide as an independent external process:

- Start it from your Niri `spawn-at-startup` entry above, **or**
- Trigger it from an iNiR keybind / launcher action invoking:
  ```bash
  /usr/local/bin/femme-slide --image /usr/local/share/femme-slide/femmeslide.gif --flip
  ```
- To stop it:
  ```bash
  pkill -x femme-slide
  ```

## Verifying Transparency and Click-Through

1. **Transparency:** Place a high-contrast window (e.g., terminal or browser) along the bottom edge of the screen. Only the opaque/anti-aliased pixels of the sprite should be visible; there should be no rectangular background box or drop shadow.
2. **Click-through:** Wait for the sprite to pass directly over a button, text field, or terminal scroll area along the bottom edge. Click and scroll directly on the sprite — events should pass straight through to the underlying window without focusing or interrupting it.
3. **Exclusive zone:** Tiled windows must extend all the way to the bottom edge without being pushed up or resized.

## Memory Measurement

After launching in your Wayland session, measure actual resident memory (RSS) and CPU usage:

```bash
ps -o pid,rss,vsz,pcpu,comm -p "$(pgrep -x femme-slide)"
```

(`rss` is reported in KiB.)

## Troubleshooting

- **`Wayland compositor does not support zwlr_layer_shell_v1`**
  - Confirm you are running under a Wayland compositor that supports `wlr-layer-shell` (e.g., Niri, Sway, Hyprland), not X11 or XWayland.
  - Ensure `GDK_BACKEND` is not forced to `x11`.
- **Window appears as a normal floating window instead of a layer overlay**
  - Verify `libgtk4-layer-shell.so` appears before `libgtk-4.so` in `readelf -d $(command -v femme-slide) | grep NEEDED`.
  - As a temporary diagnostic, test with `LD_PRELOAD=/usr/lib/libgtk4-layer-shell.so femme-slide --image /usr/local/share/femme-slide/femmeslide.gif --flip`.
- **`vkAcquireNextImageKHR(): VK_ERROR_OUT_OF_DATE_KHR` warning on startup**
  - Harmless GTK4 Vulkan swapchain resize warning triggered when Niri sends the initial layer surface width. To avoid it, run with `GSK_RENDERER=cairo` (or `GSK_RENDERER=ngl`).
- **Sprite moves backwards (facing left while gliding right)**
  - Your source image faces left by default. Pass `-f` / `--flip` to invert the horizontal flip.
- **Animated WebP does not animate or fails to load**
  - Install `webp-pixbuf-loader` (`sudo pacman -S --needed webp-pixbuf-loader`).
- **Sprite is clipped or positioned above/below expected height**
  - Adjust `--margin-bottom PIXELS` and ensure no conflicting panel or dock overlaps the same margin.
