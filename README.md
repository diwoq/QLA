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

QLA is based on ioquakelive and draws on OSP2-BE for client components and features.

The client modules share a codebase and are built as separate native libraries for each game. The appropriate module is selected automatically.

QLA uses its own bundled client modules. Loading third-party client mods is outside the project's scope.

Development focuses on the client. The server component supports Quake Live only.

## Requirements

QLA requires legally acquired copies of both games:

- Quake Live
- Quake III Arena

The original game assets are distributed separately.

## Development status

**Pre-Alpha — active development.**

The project is at an early stage. The features listed above describe the project's goals and may be only partially implemented.

[Quake III Arena compatibility checklist (Russian)](Q3A-CHECKLIST.md)

## License

The source code is licensed under the [GNU General Public License v2.0 (GPLv2)](COPYING.txt).
