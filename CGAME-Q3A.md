# Реестр отличий cgame_q3a от QLZ

`cgame_q3a` обслуживает протоколы 68 и 71. Обычный `connect` начинает с 91 и при обнаружении сервера Quake III Arena выбирает общий профиль Q3A. Обе DLL собираются из общих исходников под ABI iqz v8, а `CGAME_Q3A` включает код этого профиля. Загрузка ресурсов и базовый сетевой обмен описаны в [плане протокола 68](Q3A-68-PLAN.md).

При изменении поведения добавляйте в реестр отличие от QLZ, источник правил и статус игровой проверки. Для исправления уже описанного поведения обновляйте соответствующую строку.

## Игровые данные и интерфейс

На протоколах 68 и 71 движок добавляет в userinfo `cl_guid` из SteamID текущего аккаунта. Формат — 32 шестнадцатеричных символа в верхнем регистре, MD5 строки `iqz-q3a-guid-v1:<SteamID64>`. При поздней готовности Steam клиент отправляет обновление userinfo. Игровая проверка на сервере ожидается.

| Область | Поведение в cgame_q3a | Код |
|---|---|---|
| Идентификатор мода | Значение cvar `osp_client` можно посмотреть в консоли. Формат `1008_QLA_<версия движка>` использует `PRODUCT_VERSION`, например `1008_QLA_3.1.6-preview-2`. Клиент передаёт это значение в `userinfo` только в профиле Q3A при подключении и последующих обновлениях. Ключ `qla` передаёт версию движка в обоих режимах, а cvar `qla` скрыт из Tab-дополнения. | [cl_main.c](code/client/cl_main.c), [cvar.c](code/qcommon/cvar.c), [q_shared.h](code/qcommon/q_shared.h) |
| Configstrings | Профиль Q3A переводит индексы Q3A в индексы, используемые cgame. Для `CS_GAME_VERSION` читает слот 20 и ожидает `baseq3-1`. Обновления модовых слотов 806 и 912 обрабатываются по исходным индексам. | [cg_main.c](code/cgame/cg_main.c), [cg_servercmds.c](code/cgame/cg_servercmds.c) |
| Снапшоты и режимы | Используются Q3A-индексы `stats` и `persistant`, флаги движения и номера событий Q3A. Серверный `g_gametype=4` переводится в CTF. | [bg_public.h](code/game/bg_public.h), [cg_servercmds.c](code/cgame/cg_servercmds.c) |
| Предметы и оружие | Таблица начинается с предметов baseq3a. OSP добавляет зелёную броню в слот 36 после флагов, а QLZ хранит её в слоте 4. При отсутствии модели OSP клиент использует модель QLZ. Flight обрабатывается как powerup. Используются Q3A-границы касания предметов, лимит подбора ammo 200 и Q3A-интервалы BFG и grapple. | [bg_misc.c](code/game/bg_misc.c), [cg_weapons.c](code/cgame/cg_weapons.c) |
| Цвет гранат | Для OSP и q3msk клиент читает владельца из `otherEntityNum`, который заполняет `fire_grenade` на OSP2-BE. Команда и индивидуальный цвет берутся из данных владельца. В Clan Arena (серверный `g_gametype=5`) и при неизвестном владельце клиент использует общий `cg_weaponColor_grenade`. Проверка отрисовки в матче ожидается. | [cg_ents.c](code/cgame/cg_ents.c), [cg_servercmds.c](code/cgame/cg_servercmds.c) |
| Таблица счёта и команда | Строка `scores` содержит 14 полей на игрока в Q3A и 18 в QLZ. Панель команды в Q3A берёт часть данных из `clientinfo`, включая локацию. | [cg_servercmds.c](code/cgame/cg_servercmds.c), [cg_draw.c](code/cgame/cg_draw.c) |
| Замороженные союзники в OSP | Сервер OSP2-BE в `FT_CopyToBody` передаёт номер владельца ледяного тела в `otherEntityNum`. По этому номеру клиент показывает ник по настройкам прицела и надголовных имён, а также метку заморозки над телом. Игровая проверка на сервере ожидается. | [cg_draw.c](code/cgame/cg_draw.c), [cg_players.c](code/cgame/cg_players.c) |
| Разморозка в OSP | При активном Freeze Tag (CS 873) событие `EV_OBITUARY` с `MOD_UNKNOWN` означает разморозку союзником по формату OSP2-BE (`FT_CheckThaw`). В ленте показывается значок разморозки. Событие не запускает звук фрага. Игровая проверка на сервере ожидается. | [cg_event.c](code/cgame/cg_event.c) |
| Звук попадания и фрага | Для Q3A подтверждением фрага служит событие смерти `EV_OBITUARY`. Данные здоровья и брони цели используются отдельно от подтверждения фрага. | [cg_event.c](code/cgame/cg_event.c), [cg_playerstate.c](code/cgame/cg_playerstate.c) |
| Цифры урона | В профиле Q3A клиент добавляет в `userinfo` `cg_damagePlums` (`1`, если штатный список `cg_damagePlum` содержит оружие, иначе `0`) и отдельную маску `cg_damagePlumsWeapons`. Маска по формату OSP2-BE: `1` gauntlet, `2` MG, `4` SG, `8` GL, `16` RL, `32` LG, `64` RG, `128` PG, `256` BFG. `511` включает все виды оружия, `0` выключает все. Самостоятельная сущность события `83` несёт получателя в `otherEntityNum`, урон в `time` и позицию в `pos`. Фильтрует оружие сервер. Без номера оружия цифры рисуются отдельными попаданиями, а режим цвета по оружию использует цвет по урону. | [cl_main.c](code/client/cl_main.c), [cg_event.c](code/cgame/cg_event.c), [cg_effects.c](code/cgame/cg_effects.c) |

## Предсказание

В OSP Freeze Tag значение `CS 873` включает распознавание ледяного тела по отдельной сущности `ET_PLAYER` с маркером battlesuit и пустым оружием. Прокси команды исключается. В `CS_SCORES1/2` первое число задаёт очки, второе поступает в HUD как число живых. [cg_players.c](code/cgame/cg_players.c) · [cg_servercmds.c](code/cgame/cg_servercmds.c)

| Правило | Поведение в cgame_q3a | Код |
|---|---|---|
| Baseq3a по умолчанию | Повторяет `usercmd` с учётом `pmove_fixed` и `pmove_msec` из `CS_SYSTEMINFO`. Обычное движение округляет скорость по правилам Q3A. Высота ступени по умолчанию 18 единиц в Q3A и 22 в QLZ. | [cg_predict.c](code/cgame/cg_predict.c), [bg_pmove.c](code/game/bg_pmove.c) |
| OSP | `CS 806` задаёт VQ3, CQ3, Promode и CPMA-бит. Настройки влияют на ускорение, управление в воздухе, прыжки, воду и ступени. Из `CS_SYSTEMINFO` также читаются `pmove_accurate` и `pmove_float`. | [cg_servercmds.c](code/cgame/cg_servercmds.c), [bg_pmove.c](code/game/bg_pmove.c), [bg_slidemove.c](code/game/bg_slidemove.c) |
| Фиксированный шаг OSP | При отсутствии `pmove_fixed` в `CS_SYSTEMINFO` OSP может передать его через `CS 809`. При фиксированном шаге клиент обновляет углы даже для команд, чей интервал движения уже проигран. `cg_showmiss 2` выводит параметры режима и скорости до и после replay при коррекции. | [cg_servercmds.c](code/cgame/cg_servercmds.c), [cg_predict.c](code/cgame/cg_predict.c) |
| q3msk | Распознаётся по `.Admin` в `CS_SERVERINFO`. Присутствие `CS 912`, включая значение `"0"`, включает ветку движения со штатным step-up. Положительное значение задаёт FPS lock. Настройки оружия читаются отдельно из `CS 806`. | [cg_servercmds.c](code/cgame/cg_servercmds.c), [bg_pmove.c](code/game/bg_pmove.c), [bg_slidemove.c](code/game/bg_slidemove.c) |
| Проход сквозь игроков | `g_altFlags` задаёт проход сквозь союзников (`1 << 30`) и противников (`1 << 29`). Фильтр применяется при трассировке движения. | [bg_public.h](code/game/bg_public.h), [cg_predict.c](code/cgame/cg_predict.c) |
| Проход сквозь PLAYERCLIP | `g_altFlags` с флагом `1 << 17` убирает `CONTENTS_PLAYERCLIP` из маски движения. Геометрия с `CONTENTS_SOLID` продолжает блокировать игрока. | [cg_predict.c](code/cgame/cg_predict.c) |
| Overbounce | `g_altFlags` с флагом `1 << 24` включает одностороннюю коррекцию скорости на земле в OSP. Для q3msk cgame вычисляет состояние overbounce локально и восстанавливает его по `commandTime` при повторном проигрывании команд. | [bg_pmove.c](code/game/bg_pmove.c), [cg_predict.c](code/cgame/cg_predict.c) |
| Оружие | `Pmove` предсказывает смену оружия, интервалы стрельбы, пустой магазин, расход боеприпасов и событие выстрела. OSP меняет часть таймингов по `CS 806`. Для дробовика применяются 11 дробин VQ3 или 16 в режимах OSP с изменённым рисунком. Отрисовка rail в Q3A использует серверное событие. | [bg_pmove.c](code/game/bg_pmove.c), [cg_weapons.c](code/cgame/cg_weapons.c), [cg_event.c](code/cgame/cg_event.c) |

## Статус проверки

- **Сборка.** DLL Q3A и QLZ скомпилированы и слинкованы в Release x64. Проверены экспорты Q3A DLL и целостность проверочного `iobin.pk3`.
- **Игровая сверка.** Для baseq3a, OSP и q3msk предстоит сверить предсказание со снапшотами на одинаковом `commandTime`. Отдельные сценарии для проверки включают смену оружия, дробовик, проход сквозь игроков и PLAYERCLIP, приземления с overbounce и q3msk с отсутствующим, нулевым и положительным `CS 912`.
- **Отложено.** Metarena/OSDF (`phy_*`), qalive/A51, локальное предсказание попаданий и ранний спавн снарядов.
- **Цифры урона.** На целевом Q3A-сервере проверить оба ключа в первом `connect`, маски `511`, `0` и `64` с обновлением в матче, отключение через `cg_damagePlum 0` и отрисовку полученного события. После возврата на протокол 91 проверить штатные цифры урона.
- **Идентификатор мода.** Сборка Release x64 прошла. Предстоит проверить `osp_client` при подключении и обновлении `userinfo` на Q3A-сервере. Текущий OSP2-BE ищет `1008_OSP2_be`. Для распознавания QLA серверу потребуется проверка префикса `1008_QLA_`.
