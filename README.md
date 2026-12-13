# Hyprcast

Hyprcast shows your keystrokes on screen in Hyprland for screencasts, tutorials and live demos.

- Start and stop capture with a keybind.
- Choose from [five themes](#themes) or [make your own in QML](docs/themes.md#make-a-theme).
- [Customize](docs/configuration.md) the layout, colors and key labels in TOML. Changes apply on save.
- [Choose which keyboards to show](docs/configuration.md#keyboard-filter).
- Keep input from [session locks](#privacy) such as `hyprlock` off screen.

<p align="center">
  <img alt="Hyprcast displaying keystrokes in Hyprland" src="docs/demo.avif" />
</p>

## Install

Hyprcast has two parts, and each is installed its own way:

- The **plugin** runs inside Hyprland and has to be built for the exact Hyprland you run. [hyprpm](https://wiki.hypr.land/hyprland-plugins/using-plugins/), Hyprland's plugin manager, builds it and builds it again when Hyprland changes.
- The **overlay** is the program that shows the keys. It is an ordinary package, and a Hyprland update does not touch it.

Both need Hyprland with Lua config.

### Plugin

```sh
hyprpm update
hyprpm add https://github.com/kaiole/hyprcast
hyprpm enable hyprcast
```

The first command fetches the headers of your Hyprland, and the second builds the plugin against them. Besides what hyprpm itself requires, the build needs CMake 3.27+, GCC with C++23 support and network access, to download libjson. If your distribution packages development files separately, it also needs those of Hyprland's dependencies.

### Overlay

On Arch Linux:

```sh
curl -O https://raw.githubusercontent.com/kaiole/hyprcast/main/PKGBUILD
makepkg -si
```

This builds the `main` branch and installs the package `hyprcast-git`: `hyprcast-overlay` in `/usr/bin` and the example themes in `/usr/share/hyprcast/themes`.

Elsewhere, build it [from source](#from-source).

### Updating

- **After a Hyprland update**, run `hyprpm update`: the plugin refuses to load into a Hyprland it was not built for, and this builds it again. The overlay stays as it is.
- **To update Hyprcast**, run `hyprpm update` and then `hyprpm reload -f` for the plugin, and install the overlay again (on Arch, the same two commands). Then end the running overlay with `hyprcast-overlay quit`: the next `hyprcast-overlay toggle` starts the new one. `hyprcast-overlay restart` is not enough, because it keeps the running program.

Update both parts together. The overlay refuses to capture with a plugin from another version of the protocol and tells you which of the two to replace.

### From source

Requirements:

- CMake 3.27+, Ninja and GCC with C++23 support
- Plugin: Hyprland headers matching your running version, Lua 5.5, libdrm, libinput, libudev, pixman, wayland-server, libxkbcommon
- Overlay: Qt 6.5+ (Core, Gui, Network, Qml, Quick), LayerShellQt, libxkbcommon, toml++ 3.4+ (downloaded if not installed)
- Tests, built by default: GoogleTest (downloaded if not installed) and hyprutils

```sh
cmake --preset release
cmake --build --preset release
cmake --install build/release --prefix "$HOME/.local"
```

This builds both parts. Add `-DHYPRCAST_BUILD_PLUGIN=OFF` to the first command for the overlay alone, when hyprpm builds the plugin, and `-DBUILD_TESTING=OFF` to leave the tests out. The first command needs network access: it downloads libjson for the plugin, and toml++ and GoogleTest if they are not installed.

This installs `hyprcast-overlay` to `~/.local/bin`, `libhyprcast.so` to `~/.local/lib`, and the example themes to `~/.local/share/hyprcast/themes`. The key binding below needs `~/.local/bin` on the `PATH` of your Hyprland session.

A plugin built this way is yours to keep current: build and install again after every Hyprland update, and after updating Hyprcast reload it with `hyprctl plugin unload` and then `hyprctl plugin load` with its path, or restart Hyprland.

## Setup

Load the plugin and bind a key in your Hyprland config:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("hyprpm reload")
end)

hl.bind("SUPER + O", hl.dsp.exec_cmd("hyprcast-overlay toggle"))
```

`hyprpm reload` loads every plugin enabled in hyprpm; leave it out if your config already has it. For a plugin built from source, load the file instead:

```lua
hl.exec_cmd("hyprctl plugin load " .. os.getenv("HOME") .. "/.local/lib/libhyprcast.so")
```

Press `Super + O` to start capture. Press it again to stop.

> [!WARNING]
> **Capture stays on when the keys fade.** Passwords typed in a terminal or other ordinary window can appear on screen. If you're unsure whether capture is on, run `hyprcast-overlay quit` before typing anything private. See [Privacy](#privacy).

## Configure

Create `~/.config/hyprcast/overlay.toml`:

```toml
[window]
anchor = "bottom-right"

[appearance]
font_size = 28
background_opacity = 0.8

[theme]
id = "keycaps"
```

Changes apply on save. See [configuration](docs/configuration.md) for all settings.

## Themes

Set `id` under `[theme]` in `overlay.toml`. See [theme options and suggested window sizes](docs/themes.md#use-a-theme).

| Theme | Preview |
|---|:---:|
| `builtin:default` | <img src="docs/previews/default.png" width="540" alt="Shortcuts shown as a line of plain text" /> |
| `keycaps` | <img src="docs/previews/keycaps.png" width="540" alt="A row of keycaps grouped by shortcut" /> |
| `text-held` | <img src="docs/previews/text-held.png" width="540" alt="Keycaps above a row of modifiers with Ctrl held" /> |

| `ledger` | `cascade` |
|:---:|:---:|
| <img src="docs/previews/ledger.png" width="330" alt="A vertical timeline of shortcuts" /> | <img src="docs/previews/cascade.png" width="330" alt="A stack of keycaps with older shortcuts fading into the background" /> |

## Privacy

- Capture starts off. Toggling it off or quitting the overlay stops capture. By default the keys fade after three seconds of inactivity, even while capture is on.
- No keyboard input is sent to the overlay while the session is locked by a session-lock screen such as `hyprlock`. If capture was on, it resumes after unlocking.
- A password typed anywhere else, such as a terminal, a polkit prompt or a locker that is an ordinary window, is shown like any other input while capture is on.
- Keystrokes go over a local Unix socket under `$XDG_RUNTIME_DIR`, to one overlay at a time.
- Themes run as code with your user's permissions. Only install themes you trust.

## Contributing

[Report a bug](https://github.com/kaiole/hyprcast/issues), improve the docs or send a fix. See [Contributing](CONTRIBUTING.md) for how to get started and when to discuss an idea first.

Want to share a look you made? [Build and publish a theme](docs/themes.md#make-a-theme) without compiling Hyprcast.

## License

[MIT](LICENSE)
