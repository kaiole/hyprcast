# Contributing

Hyprcast sees every key typed in the session, so the rules about what leaves
the compositor come before any feature. They are listed, with the tests that
hold them, under [Invariants](AGENTS.md#invariants).

[`AGENTS.md`](AGENTS.md) is the technical guide: components, wire protocol,
invariants, presets and conventions. Coding agents load it, and it is the
reference for people too. This file covers what happens around the code.

## Setting up

Install the requirements listed under [From source](README.md#from-source),
then:

```sh
cmake --workflow --preset dev
```

This configures, builds and tests in `build/dev` with the sanitizers on. The
tests use temporary directories of their own, not your session's. Never load
the plugin from `build/dev` into a compositor.

## Before you open a pull request

- `./check` passes. [Verifying a change](AGENTS.md#verifying-a-change) has the
  command to run it with. CI runs the same script on every pull request, and
  `main` takes only pull requests on which it passed.
- A change in behaviour comes with a test that fails without it.
- A change a user can see updates `README.md` or `docs/`.
- Commits follow [Conventional Commits](AGENTS.md#commits), one per logical
  change.

Say so in the description, with the reason, when a pull request

- changes or removes a test named under [Invariants](AGENTS.md#invariants), or
- changes the [wire protocol](AGENTS.md#wire-protocol).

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
