# QLA · Документация

[Обзор](../README.ru.md)　·　[Скачать](https://github.com/diwoq/Quake-Live-Arena/releases)　·　**Документация**　·　[Разработка](Development.ru.md)

[English](Documentation.md) / **Русский**

---

## Требования

Для QLA нужны легально приобретённые копии Quake Live и Quake III Arena. Оригинальные ресурсы игр в комплект не входят.

## Установка

1. Распакуйте [ZIP-архив QLA](https://github.com/diwoq/Quake-Live-Arena/releases) в папку **Quake Live**.
2. Скопируйте файлы от `pak0.pk3` до `pak8.pk3` из `Quake III Arena/baseq3/` в `Quake Live/q3a/`.
3. Запустите `qla.exe` и играйте!

## Подключение через консоль

Вместо `<адрес>` укажите адрес и порт сервера. Если протокол известен, его можно задать явно.

| Команда | Игра |
| --- | --- |
| `connect -91 <адрес>` | Quake Live |
| `connect -68 <адрес>` | Quake III Arena |
| `connect -71 <адрес>` | Quake III Arena |

## Настройки

Если `qlaconfig.cfg` отсутствует, при запуске QLA копирует в него настройки из `qzconfig.cfg` в той же папке.

QLA сохраняет настройки в `baseq3/qlaconfig.cfg` и `baseq3/repconfig.cfg` в папке игры. Для отдельного профиля добавьте к команде запуска `+set fs_homepath "путь"`.

QLA подключает архивы Quake III Arena только для протоколов 68 и 71. Скачанные карты сохраняются в `q3a/` внутри профиля под именами PK3 с сервера. Остальные пакеты остаются в `q3a-downloads/`.
