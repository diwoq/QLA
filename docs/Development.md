# QLA · Development

[Overview](../README.md)　·　[Download](https://github.com/diwoq/QLA/releases)　·　[Documentation](Documentation.md)　·　**Development**

**English** / [Русский](Development.ru.md)

---

## Building QLA

For Windows x64, install the Visual Studio C++ build tools, Python 3 and the project dependencies. Run these commands from the repository root in an x64 developer prompt.

```bat
git submodule update --init --recursive
Build-QLA-Release.cmd
```

The script builds Release and writes a ZIP to `build/packages/`. Run `Build-QLA-Release.cmd -PackageOnly` to repack an existing build. Neither command installs the game.

See the [build workflow](../.github/workflows/build.yml) for Linux and macOS dependencies, build commands and packaging steps.

## Architecture

QLA builds two native client modules from shared sources. The server protocol selects `cgame` for Quake Live or `cgame_q3a` for Quake III Arena. QLA uses its bundled modules. The server component supports Quake Live only.

The four modules (including `ui` and `qagame`) ship in `baseq3/iobin.pk3`. QLA assets and defaults ship in `baseq3/pak01.pk3`.

OSP2-BE, BaseQ3A, Q3A51 and Ratmod serve as references for [Quake III Arena client behavior](../CGAME-Q3A.md) (in Russian).

Run `qla.exe --version` to check the [QLA version](../code/qcommon/qla_version.h) and [Quake Zero revision](../code/qcommon/upstream_version.h). See the [merge history](agents/UPSTREAM-LOG.md).

## Compatibility

🟢 Working · 🟡 Partial or needs verification · 🔴 Broken

Empty cells have no recorded status.

| Feature | BaseQ3 | OSP | BaseQ3A | Q3A51 | Ratmod |
| --- | :---: | :---: | :---: | :---: | :---: |
| Connection | 🟢 | 🟢 | 🟢 | 🟢 | 🟢 |
| Movement | 🟢 | 🟢 | 🟢 | | 🟢 |
| Scoreboard | 🟢 | 🟢 | 🟢 | 🟢 | 🟢 |
| Spectating | 🟢 | 🟢 | 🟢 | 🟢 | 🟢 |
| Demo playback | | | | | |

## Roadmap

The [Q3A checklist](../Q3A-CHECKLIST.md) tracks in-game verification, including pure servers, map downloads and demo playback. The [protocol 68 plan](../Q3A-68-PLAN.md) covers implementation details. Both documents are in Russian.
