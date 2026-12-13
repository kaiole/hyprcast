# Cascade

Shortcuts stack up from the bottom. The newest two stay full size, while
older ones shrink and fade. Each row shows a past action, not which keys
are still down.

## Try it

Cascade comes with the overlay. Merge these settings into
`~/.config/hyprcast/overlay.toml` for a stack of keycaps without a panel:

```toml
[window]
width = 420
height = 320
anchor = "bottom-right"

[display]
panel_visibility = "never"

[theme]
id = "cascade"

[theme.options]
visible_groups = 6
group_alignment = "right"
motion = "full"
```

## Adjust the stack

- For a left-hand stack, use `anchor = "bottom-left"` and
  `group_alignment = "left"`.
- If you see fewer rows than expected, increase the window height or
  reduce the cap `height` and `row_spacing`. Very long shortcuts shrink
  to fit the width.
- Set `depth_scale` and `depth_opacity` to `1.0` to keep older rows the
  same size and opacity as new ones.
- Set `motion = "reduced"` to stop rows sliding into place. To also
  disable the idle fade, set `fade_duration_ms = 0` under `[expiration]`.

See [theme.toml](theme.toml) for all options, including cap colors and font
size. Config changes apply on save. After editing the theme files, run
`hyprcast-overlay restart`.
