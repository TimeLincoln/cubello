# Cubello

A native PC port of the WiiWare game **Art Style: CUBELLO** (USA, `WPRE`) for Linux and Windows, made by static
recompilation: the game's code is translated to C++ and compiled for the PC. Mouse or controller gyro replaces the Wii
Remote's pointer. The renderer is Vulkan (Direct3D 12 as the fallback on Windows), and controllers go through SDL 3.

**There is no game in this repository or its releases:** no code, graphics, sounds or levels. You need your own WAD of the
USA version. The launcher makes the game from it on your computer.

## Playing

Get the AppImage or the zip from the [releases](../../releases).

1. Put the WAD next to the app, or choose it from the launcher with O.
2. Press Enter (A on a controller). The launcher unpacks the WAD, translates the game's code, compiles it and starts it.
   Nothing needs to be installed, and it doesn't use the internet.

After that the app goes straight into the game. The WAD is only read. Its unpacked files are kept, so it isn't needed again.

Files are kept in `~/.local/share/Cubello` or `%LOCALAPPDATA%\Cubello`; with the launcher's portable option, in `CubelloData`
next to the app. Don't share that folder: it holds the game.

| Wii Remote | Mouse and keyboard | Controller |
|---|---|---|
| Aim | Mouse | Gyro, left stick |
| A | Left click, Space | South button, right trigger |
| B | Right click, Left Shift | East button, left trigger |
| + / - | Enter / Backspace | Start / Back |
| HOME | Esc, H | Guide |
| Centre the gyro | | Right stick click |
| Fullscreen | F11 | |

F10 opens the settings: render resolution, anti-aliasing, display mode, window size, aspect ratio, V-Sync, volume and controls.

## Building

The port's own files are in [`projects/cubello`](projects/cubello): `tools/` translates and builds for development,
`linux/build-appimage.sh` and `windows/build-zip.sh` make the packages, and `launcher/` is the launcher. The head of each
script says what it needs. The game's unpacked files are needed to build; what is generated from them stays out of git and
out of the packages.

## Credits

- Uses code from [NSMB Wii Multiplayer Recompilation](https://github.com/WitherBlitz/NSMB-Wii-Multiplayer-Recompilation) by
  **WitherBlitz**, which this is a fork of
- [WiiCompiled](https://github.com/patchzyy/Wiicompiled) by patchzyy and contributors: the translator and the runtime
- [Aurora](https://github.com/encounter/aurora) and [decomp-toolkit](https://github.com/encounter/decomp-toolkit)
- The rest is in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and
  [the launcher's list](projects/cubello/launcher/licenses/TOOLS.md)

The port was written with Claude.

## License

[GPL-3.0](LICENSE), with the credit term in [NOTICE.md](NOTICE.md). The launcher's look (`menu_look`, `menu_font`) is AGPL-3.0.

Not affiliated with or endorsed by Nintendo or skip Ltd.
