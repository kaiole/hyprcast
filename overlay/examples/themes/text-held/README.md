# Keycaps with live modifiers (`text-held`)

The top row shows recent keystrokes. The bottom row lights up Ctrl, Shift,
Alt and Super while you hold them. Only presses seen during capture count:
a modifier you were already holding when capture started may not light up.

## Try it

This theme comes with the overlay. Merge these settings into
`~/.config/hyprcast/overlay.toml`:

```toml
[window]
width = 600
height = 140

[theme]
id = "text-held"

[theme.options]
dock_alignment = "center"
show_altgr = false
motion = "full"
```

## Adjust the two rows

- Set `show_altgr = true` to give AltGr its own slot, separate from Alt.
- Set `dock_alignment` to `"left"` or `"right"` to move the modifiers.
  The top row always aligns to the right.
- Set `motion = "reduced"` to disable both the arrival animation and the
  movement of pressed modifiers. The idle fade still follows `[expiration]`.
- If the caps look small, increase the window height. The theme reserves
  space for both rows even when `show_held_keys = false`. For just one row,
  try the `keycaps` theme instead.

See [theme.toml](theme.toml) for all options, including cap colors and font
size. Config changes apply on save. After editing the theme files, run
`hyprcast-overlay restart`.

## Updating an older config

If the overlay rejects an old option, start with the example above. Remove
`depth_scale`, `depth_opacity`, `layout` and `compact_held_fraction`. Use
`dock_alignment` instead of `held_side`. The dock now shows modifiers only.

Both rows share `height`, `font_size`, `padding_x`, `radius` and the cap colors
instead of separate `held_*` styles. Use `dock_spacing` between modifiers,
`inner_padding` above and below the rows, and `history_padding_x` under
`[appearance]` for the sides.
