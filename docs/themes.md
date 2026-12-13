# Themes

## Use a theme

[Compare the five included themes](../README.md#themes), then set one in `~/.config/hyprcast/overlay.toml`. For example:

```toml
[theme]
id = "keycaps"

[theme.options]
key_background = "#394b66"
spacing = 8
```

| Theme | Options | Suggested size |
|---|---|---|
| `builtin:default` | none | default |
| `keycaps` | [theme.toml](../overlay/examples/themes/keycaps/theme.toml) | default |
| `ledger` | [theme.toml](../overlay/examples/themes/ledger/theme.toml) | `width = 320`, `height = 220` |
| `text-held` | [README](../overlay/examples/themes/text-held/README.md) | `width = 600`, `height = 140` |
| `cascade` | [README](../overlay/examples/themes/cascade/README.md) | `width = 420`, `height = 320` |

Set the size under `[window]`. When switching themes, remove any `[theme.options]` the new theme doesn't support. Each example's `theme.toml` lists its options and defaults.

## Install a theme

Copy the theme folder to `~/.local/share/hyprcast/themes/<id>/`, then run:

```sh
hyprcast-overlay restart
```

Themes are also searched in `/usr/local/share/hyprcast/themes` and `/usr/share/hyprcast/themes`. If two folders have the same ID, the one in your home directory wins.

Themes are QML code that runs with your user's permissions. Only install themes you trust.

## Make a theme

You only need two files and an installed overlay. This theme shows the most recent input as a single line of mint-green text, without a panel.

Create `~/.local/share/hyprcast/themes/mint/`. In that folder, save **`theme.toml`**:

```toml
[theme]
id = "mint"
name = "Mint"
api_version = 1
entry = "Main.qml"

[options.accent]
type = "color"
default = "#72d6b0"
description = "Text color."
```

Next to it, save **`Main.qml`**:

```qml
import QtQuick

Text {
    anchors.fill: parent
    text: hyprcast.displayHistory.displayText
    textFormat: Text.PlainText
    color: hyprcast.options.accent
    font.pixelSize: hyprcast.settings.fontSize
    horizontalAlignment: Text.AlignRight
    verticalAlignment: Text.AlignVCenter
    elide: Text.ElideLeft
}
```

`Text.PlainText` keeps typed markup like `<b>` literal. `Text.ElideLeft` keeps the newest keys in view when the line gets too long.

If the overlay is running, run `hyprcast-overlay restart` so it discovers the new folder. Replace the theme sections in `~/.config/hyprcast/overlay.toml` with:

```toml
[theme]
id = "mint"
```

Turn capture on if it's off and type a few keys. To try a different color, add this to `overlay.toml` and save:

```toml
[theme.options]
accent = "#ffbc70"
```

Config changes apply on save. For a QML change, try `Text.AlignLeft` instead of `Text.AlignRight`, then run `hyprcast-overlay restart`. Capture stays as it is. If the QML fails to load, the command prints the error and the overlay shows the built-in theme until a restart loads yours.

For a theme that draws each key separately, see [Keycaps](../overlay/examples/themes/keycaps). To share yours, publish the folder in your own repository with a screenshot, the theme ID and any recommended window size. People can [install it](#install-a-theme) without rebuilding Hyprcast.

## Theme API

### `theme.toml`

The `id` must match the folder name. `entry` is relative to that folder. Use `api_version = 1` for the API below.

- `id`: lowercase letters, digits, `.`, `_`, `-`. `builtin.*` is reserved.
- Option names: lowercase letters, digits, `_`, starting with a letter.
- Option types: `boolean`, `integer`, `number`, `string`, `enum`, `color`.
- Every option needs `default`. `integer` and `number` can set `minimum` and `maximum`. `enum` needs `values = ["a", "b"]`.
- Unknown keys and invalid values are errors.

### QML

`Main.qml` must have a visual root such as `Item` or `Rectangle`. It gets the overlay's full size. The theme draws everything, including the panel background.

The theme reads everything from one object, `hyprcast`:

| Property | Contents |
|---|---|
| `displayHistory` | Model of current input, with symbols and repeat counts applied. Use this one. |
| `expiredDisplayHistory` | Same, for history that is fading out |
| `displayHistory.displayText` | Whole history as plain text |
| `displayHistory.displayRichText` | Whole history as rich text (repeat counts as subscript) |
| `history`, `expiredHistory` | Raw models, without symbols or repeat counts |
| `historyCount`, `expiredHistoryCount` | Row counts |
| `fading`, `fadeDurationMs` | Whether expired history is fading, and for how long |
| `heldKeyItems` | Held keys: `{ kind, identity, label }` |
| `heldKeys`, `heldKeyCount` | Held key labels and count |
| `settings` | Config values in camelCase, e.g. `settings.fontSize`, `settings.panelBorderWidth` |
| `options` | This theme's options, e.g. `options.accent` |
| `version`, `themeId` | API version and theme ID |

`displayHistory` row roles:

| Role | Contents |
|---|---|
| `entryId` | Stable ID, for use as a delegate key |
| `kind` | `text`, `key`, or `chord` |
| `text` | Typed text (for `text`) |
| `key`, `modifiers` | Key and modifiers (for `key` and `chord`) |
| `label` | Raw label |
| `displayLabel`, `displayKey`, `displayModifiers` | Labels with symbols applied |
| `counted`, `repeatCount` | Whether the row is a repeat group, and its count |

The overlay decides when history expires. Animate fading with `fading` and `fadeDurationMs`, but don't use the animation to remove history.

Properties and roles not listed here may change.
