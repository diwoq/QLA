[🇬🇧 **English**](README.md) · [🇷🇺 Русский](README.ru.md)

# QLA

**Two Games. One Client.**

QLA is a cross-platform, open-source game engine that brings Quake Live and Quake III Arena together in a single client.

The goal is to let players switch between servers for either game without restarting the application, using one interface, a shared configuration, and the same set of client features.

Development focuses on expanding client features and supporting modern server infrastructure while preserving the original gameplay of both games.

## Key features

- One client for Quake Live and Quake III Arena.
- Seamless switching between games.
- A unified server browser.
- Shared settings and a modern user interface.
- Extensive visual customization.
- Support for modern server extensions and network protocols.
- Playback of original demos from both games.
- Local play.
- Steam integration for Quake Live.
- Windows, Linux, and macOS support.

## Technical foundation

QLA is based on [Quake Zero](https://github.com/foressssst/quakezero) and draws on OSP2-BE for client components and features.

The client modules share a codebase and are built as separate native libraries for each game. The appropriate module is selected automatically.

QLA uses its own bundled client modules. Loading third-party client mods is outside the project's scope.

Development focuses on the client. The server component supports Quake Live only.

## Requirements

QLA requires legally acquired copies of both games:

- Quake Live
- Quake III Arena

The original game assets are distributed separately.

## Windows test build

Run `Build-QLA-Release.cmd` from a configured Visual Studio x64 build environment with Python 3 and the project dependencies installed. The script builds Release and writes a ZIP to `build/packages/`. Use `Build-QLA-Release.cmd -PackageOnly` to repack an existing build. Neither mode installs the game.

Extract the ZIP into your Quake Live directory and run `qla.exe` or `qla-vulkan.exe`. Keep the renderer DLLs and SDL3 next to the executable. `baseq3/iobin.pk3` contains the four native modules, and `baseq3/pak01.pk3` contains QLA assets and defaults.

Place your original Quake III Arena `pak0.pk3` through `pak8.pk3` and extra map PK3s directly in `q3a/`. To use another directory, set `fs_q3aPakPath` to its full path. The Q3A search path is active for protocols 68 and 71 only. Server downloads stay in `q3a-downloads/` in your profile.

By default, QLA reads and writes `baseq3/qzconfig.cfg` and `baseq3/repconfig.cfg` in the game directory. Use `+set fs_homepath "path"` for a separate location.

Run `qla.exe --version` for the [QLA version](code/qcommon/qla_version.h) and [Quake Zero base](code/qcommon/upstream_version.h). See the [merge history](docs/agents/UPSTREAM-LOG.md).

## Development status

**Alpha — active development.**

The project is at an early stage. The features listed above describe the project's goals and may be only partially implemented.

[Quake III Arena compatibility checklist (Russian)](Q3A-CHECKLIST.md)

## License

The source code is licensed under the [GNU General Public License v2.0 (GPLv2)](COPYING.txt).
