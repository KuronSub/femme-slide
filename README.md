# Femme Roomba

A lightweight, standalone native Wayland desktop overlay written in **C17** using **GTK4**, **gtk4-layer-shell**, **Cairo**, and **GdkPixbuf**. It displays a transparent, click-through character sprite gliding horizontally across the bottom edge of your screen, bouncing and flipping direction at both screen boundaries.

- **No Python**, no Electron, no Qt, no SDL, no X11/XWayland.
- **No floating windows**: uses the Wayland `zwlr_layer_shell_v1` protocol (`femme-roomba` namespace, exclusive zone `0`, keyboard interactivity `NONE`).
- **True click-through**: applies an empty Cairo input region (`cairo_region_create()`) to the underlying `GdkSurface` on realize, map, and resize.
- **Smooth frame-clock animation**: driven by `gtk_widget_add_tick_callback()` with monotonic frame delta time (`dt`).
- **Zero per-frame decoding or heap allocations**: static sprites are scaled, horizontally flipped, and pre-rendered into `CAIRO_FORMAT_ARGB32` surfaces once at startup. Animated GIF/WebP frames advance only when their frame delay elapses.
- **Fully independent**: works with or without iNiR or QuickShell and never modifies desktop configs or global GTK themes.

## Project Structure

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
├── install.sh
├── uninstall.sh
├── assets/
│   └── femme-roomba.png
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

The compiled executable is `build/femme-roomba`.

> **Note on `libgtk4-layer-shell.so` load order:** `CMakeLists.txt` links `gtk4-layer-shell-0` **before** `gtk4` with `-Wl,--no-as-needed`, placing `libgtk4-layer-shell.so` ahead of `libgtk-4.so` in the binary's `DT_NEEDED` table. This avoids needing `LD_PRELOAD` at runtime.

You can verify the link order after building:

```bash
readelf -d build/femme-roomba | grep NEEDED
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
4. Installs `/usr/local/bin/femme-roomba` (`0755`) and `/usr/local/share/femme-roomba/femme-roomba.png` (`0644`).
5. Does **not** modify Niri, iNiR, or global GTK configuration files.

### Uninstall

```bash
./uninstall.sh
```

Removes `/usr/local/bin/femme-roomba` and `/usr/local/share/femme-roomba/femme-roomba.png`. Removes `/usr/local/share/femme-roomba/` only if it is empty, preserving any user-provided images.

## CLI Options & Usage Examples

| Option | Description | Default |
| --- | --- | --- |
| `-i`, `--image PATH` | Path to sprite image (PNG, GIF, or WebP) — **required** | — |
| `-H`, `--height PIXELS` | Target sprite height in logical pixels (`1..4096`), aspect ratio preserved | `140` |
| `-s`, `--speed PIXELS_PER_SECOND` | Horizontal glide speed (`0..10000`) | `40` |
| `-l`, `--layer overlay\|top\|bottom` | Wayland layer-shell layer | `overlay` |
| `-m`, `--margin-bottom PIXELS` | Distance from the bottom edge in logical pixels (`0..4096`) | `0` |
| `-f`, `--flip` | Invert horizontal flip (use when the source image faces left) | `false` |
| `-v`, `--version` | Print version and exit | — |
| `-h`, `--help` | Show CLI help and exit | — |

Examples:

```bash
# Run with default sprite and settings
femme-roomba --image /usr/local/share/femme-roomba/femme-roomba.png

# Smaller, faster sprite placed on the bottom layer above a 40px dock
femme-roomba --image /usr/local/share/femme-roomba/femme-roomba.png \
  --height 96 --speed 180 --layer bottom --margin-bottom 40

# Run with an animated GIF/WebP (requires matching GdkPixbuf loader)
femme-roomba --image ~/Pictures/sprites/roomba.gif --height 128 --speed 100
```

## Optional Niri Integration

Add the following to your `~/.config/niri/config.kdl` (not modified automatically by installation):

```kdl
layer-rule {
    match namespace="^femme-roomba$"
    shadow {
        off
    }
}

spawn-at-startup "/usr/local/bin/femme-roomba" "--image" "/usr/local/share/femme-roomba/femme-roomba.png"
```

After reloading Niri, you can inspect the active layer surface:

```bash
niri msg layers
```

You should see a surface with namespace `femme-roomba` on your configured layer (`Overlay`, `Top`, or `Bottom`).

To validate a Niri config file before reloading:

```bash
niri validate -c ~/.config/niri/config.kdl
```

## Optional iNiR Integration

Femme Roomba is **not** a QuickShell/QML widget and should not be imported into iNiR's internal widget tree. If you use iNiR, launch Femme Roomba as an independent external process:

- Start it from your Niri `spawn-at-startup` entry above, **or**
- Trigger it from an iNiR keybind / launcher action invoking:
  ```bash
  /usr/local/bin/femme-roomba --image /usr/local/share/femme-roomba/femme-roomba.png
  ```
- To stop it:
  ```bash
  pkill -x femme-roomba
  ```

## Verifying Transparency and Click-Through

1. **Transparency:** Place a high-contrast window (e.g., terminal or browser) along the bottom edge of the screen. Only the opaque/anti-aliased pixels of the sprite should be visible; there should be no rectangular background box or drop shadow.
2. **Click-through:** Wait for the sprite to pass directly over a button, text field, or terminal scroll area along the bottom edge. Click and scroll directly on the sprite — events should pass straight through to the underlying window without focusing or interrupting it.
3. **Exclusive zone:** Tiled windows must extend all the way to the bottom edge without being pushed up or resized.

## Memory Measurement

After launching in your Wayland session, measure actual resident memory (RSS) and CPU usage:

```bash
ps -o pid,rss,vsz,pcpu,comm -p "$(pgrep -x femme-roomba)"
```

(`rss` is reported in KiB.)

## Troubleshooting

- **`Wayland compositor does not support zwlr_layer_shell_v1`**
  - Confirm you are running under a Wayland compositor that supports `wlr-layer-shell` (e.g., Niri, Sway, Hyprland), not X11 or XWayland.
  - Ensure `GDK_BACKEND` is not forced to `x11`.
- **Window appears as a normal floating window instead of a layer overlay**
  - Verify `libgtk4-layer-shell.so` appears before `libgtk-4.so` in `readelf -d $(command -v femme-roomba) | grep NEEDED`.
  - As a temporary diagnostic, test with `LD_PRELOAD=/usr/lib/libgtk4-layer-shell.so femme-roomba --image /usr/local/share/femme-roomba/femme-roomba.png`.
- **Animated WebP does not animate or fails to load**
  - Install `webp-pixbuf-loader` (`sudo pacman -S --needed webp-pixbuf-loader`).
- **Sprite is clipped or positioned above/below expected height**
  - Adjust `--margin-bottom PIXELS` and ensure no conflicting panel or dock overlaps the same margin.
