# QLA · Documentation

[Overview](../README.md)　·　[Download](https://github.com/diwoq/Quake-Live-Arena/releases)　·　**Documentation**　·　[Development](Development.md)

**English** / [Русский](Documentation.ru.md)

---

## Requirements

QLA requires legally acquired copies of Quake Live and Quake III Arena. Original game assets are not included.

## Installation

1. Extract the [QLA ZIP](https://github.com/diwoq/Quake-Live-Arena/releases) into your **Quake Live** folder.
2. Copy `pak0.pk3` through `pak8.pk3` from `Quake III Arena/baseq3/` to `Quake Live/q3a/`.
3. Run `qla.exe` and play!

## Connecting from the console

Replace `<address>` with the server address and port. Use a protocol flag if you know the server protocol.

| Command | Game |
| --- | --- |
| `connect -91 <address>` | Quake Live |
| `connect -68 <address>` | Quake III Arena |
| `connect -71 <address>` | Quake III Arena |

## Configuration

If `qlaconfig.cfg` is missing, QLA copies `qzconfig.cfg` from the same folder on startup.

QLA stores settings in `baseq3/qlaconfig.cfg` and `baseq3/repconfig.cfg` under the game directory. To use a separate profile, add `+set fs_homepath "path"` to the launch command.

QLA loads the Quake III Arena archives only for protocols 68 and 71. Downloaded maps keep their server PK3 names in your profile’s `q3a/` folder. Other packages stay in `q3a-downloads/`.
