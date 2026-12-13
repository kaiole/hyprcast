# Contributing

Bug reports, fixes and documentation improvements are welcome. Small fixes
can go straight to a pull request. For features, new dependencies or large
refactors, please [open an issue](https://github.com/kaiole/hyprcast/issues)
first so we can discuss the idea before you spend time on it.

- **Reporting a bug?** Include your Hyprland version, what you did, what you
  expected and what happened. Use dummy input in recordings and check them
  for private information before sharing.
- **Editing docs?** Check the links and examples you changed. No local build
  needed.
- **Making a theme?** You can [build and share it](docs/themes.md#make-a-theme)
  in your own repository. Please ask first if you'd like to add a bundled
  theme.

## What makes a good change

Focus on one problem. We're unlikely to merge unrelated cleanup, cosmetic
rewrites or abstractions without a concrete use case.

The plugin runs inside Hyprland and sees every keystroke. Privacy and
compositor stability come first. If you work on capture or the compositor,
read the [invariants and their tests](AGENTS.md#invariants). Don't weaken
a test, warning or privacy guarantee to get a change through.

AI-assisted contributions are welcome. Review and test what you submit.
You should be able to explain the problem, how your change works and how
you verified it, regardless of what tools you used.

## Building and testing

Install the [source build requirements](README.md#from-source) plus Clang
with its AddressSanitizer and UndefinedBehaviorSanitizer runtimes. For the
full checks you'll also need `clang-format` and `clang-tidy`.

```sh
cmake --workflow --preset dev
```

This configures, builds and tests in `build/dev`. The tests use temporary
directories, not your desktop session. **Never load the sanitizer-built
plugin from `build/dev` into a compositor.**

While working, rebuild and run the relevant tests. For example, for a change
to the capture rules:

```sh
cmake --build --preset dev
ctest --preset dev -R 'SessionTest\.'
```

See the [directory map](AGENTS.md#directory-map) if you're not sure where
to start. The rest of `AGENTS.md` is a reference, not a required read.

## Opening a pull request

- Explain the problem, the fix and what you tested. For a visual change,
  a screenshot or short recording helps.
- For a behaviour change, include a test that fails without the change.
  For user-visible changes, update `README.md` or `docs/`.
- Explain any [wire protocol](AGENTS.md#wire-protocol) changes and any
  edits or removals of tests listed under [invariants](AGENTS.md#invariants).
- For [adapter](#changes-to-the-hyprland-adapter) or
  [packaging](#changes-to-packaging) changes, run the manual checks below.

We prefer [Conventional Commits](https://www.conventionalcommits.org/)
and one commit per logical change, but neither is required.

CI must pass before merge. If you can, run the same checks locally before
submitting code (formatting, layering, lint, sanitizer and GCC builds):

```sh
env -u WAYLAND_DISPLAY -u WAYLAND_SOCKET -u DISPLAY \
    -u HYPRLAND_INSTANCE_SIGNATURE XDG_RUNTIME_DIR="$(mktemp -d)" ./check
```

## Changes to the Hyprland adapter

`plugin/adapter/` cannot be tested without a compositor. After a change to it,
or to try a new Hyprland release, run the steps below in your own session and
name the Hyprland version (`hyprctl version`) in the pull request. They are
for a person at the machine: a coding agent never runs any of them.

1. Build: `cmake --workflow --preset release`. Never the `dev` build.
2. Clear the way: `hyprctl plugin list`. If a hyprcast plugin is loaded, unload
   it with `hyprctl plugin unload <its path>`, since two copies cannot share
   the socket. End a running overlay with `hyprcast-overlay quit`.
3. Load: `hyprctl plugin load "$PWD/build/release/plugin/libhyprcast.so"`.
   `hyprctl plugin list` shows `hyprcast`.
4. Start: `build/release/overlay/hyprcast-overlay toggle` in a terminal. Type
   in another window: the keys appear.
5. Toggle: run the same command from a second terminal. The overlay hides and
   typing shows nothing. Run it again: typing shows again.
6. Lock: with capture on, lock the session (`hyprlock`), type a few keys,
   unlock. Nothing typed while locked appears; keys typed after unlocking do.
7. Restart: `build/release/overlay/hyprcast-overlay restart` prints nothing,
   exits 0, and the window comes back with capture still on.
8. Unload: `build/release/overlay/hyprcast-overlay quit` exits 0 and the
   overlay is gone; then
   `hyprctl plugin unload "$PWD/build/release/plugin/libhyprcast.so"`.
   Hyprland keeps running, `hyprctl plugin list` no longer shows the plugin,
   and Hyprland's log has no hyprcast error.
9. Load again whatever step 2 unloaded.

## Changes to packaging

`./check` runs neither `hyprpm.toml` nor `PKGBUILD`. After a change to one of
them, or to a CMake option it passes, try it yourself. Like the steps above,
these are for a person: a coding agent never runs any of them.

- `hyprpm.toml`: push the commit and unload any hyprcast plugin, as in step 2
  above. Then `hyprpm add <repository URL> <commit>` and
  `hyprpm enable hyprcast`: `hyprctl plugin list` shows `hyprcast`.
  `hyprpm remove hyprcast` takes it out again.
- `PKGBUILD`: `makepkg -f` in a directory that holds nothing else. It builds
  `main` from GitHub, so for a change that is not merged yet, add
  `#branch=<your branch>` to the entry in `source` for the test.
  `pacman -Qlp` on the package lists `hyprcast-overlay`, the example themes
  and the licence, and no `libhyprcast.so`.
