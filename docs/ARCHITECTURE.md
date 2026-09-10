# Архитектура и соответствие NFSPluginSDK

Ориентир — [NFSPluginSDK, Game.MW05](https://github.com/berkayylmao/NFSPluginSDK/tree/d238bdffc648498840d17133edb256fa0310d355/NFSPluginSDK/Game.MW05),
ревизия `d238bdffc648498840d17133edb256fa0310d355`.
SDK задаёт имена игровых типов, методов и порядок интерфейсов. Адреса,
смещения вторичных интерфейсов и машинные сигнатуры относятся к поддерживаемому
`speed.exe` и находятся в `src/nfs/mw05/`.

## Слои и направление зависимостей

| Каталог | Ответственность |
| --- | --- |
| `core/` | Доступ к памяти процесса, запись патчей, конфигурационные файлы, логирование, простые значения вроде `Vector3`. |
| `nfs/mw05/` | Низкий уровень: адреса, layout, vtable-слоты, calling-convention metadata и восстановленные аудиообъекты. |
| `nfs/` | Представления игровых интерфейсов и адаптеры native-сервисов: автомобили, погоня, гонка, FEng, звук, спавн, столкновения. |
| `hooks/install_*.cpp` | Проверка сигнатур, установка перехватов, создание и публикация trampolines. |
| `hooks/*_bridge.cpp` | Перевод native ABI в вызовы прикладного объекта. |
| `contracts/` | Данные между производителем и потребителем: запрос состояния музыки, назначение клавиш. |
| `campaign/`, `pursuit/`, `race/`, `player/`, `audio/`, `hud/` | Состояние и правила полицейской роли. |
| `career/` | Прикладная интеграция полицейского профиля, гаража, выдачи машин и меню. Native FEng остаётся в `nfs/`. |
| `runtime/` | Связывание подсистем, обработка игровых событий и последовательность операций. |
| `plugin.cpp`, `dllmain.cpp` | Вход в мод и запуск runtime. |

```mermaid
flowchart TD
    Entry[DLL entry] --> Runtime[PoliceRuntime]
    Runtime --> Policy[Полицейские правила и состояние]
    Runtime --> Native[Представления и сервисы nfs]
    Runtime --> Installer[GameHookInstaller]
    Installer --> Core[core и nfs/mw05]
    Native --> Core
    Policy --> Contract[contracts и простые значения]
    Native --> Contract
    Bridge[Native callbacks и ABI bridge] --> Runtime
```

`GameHookInstaller` получает `GameHookCallbacks`, хранилище оригинальных
функций и логирование. Он не читает настройки полицейского режима и не владеет
игроком или погоней. Runtime решает, какие хуки устанавливать; установщик
решает, позволяет ли конкретный участок native-кода безопасно это сделать.
Callback уведомления о MusicFlow публикует сохранённый оригинал в аудиоадаптер
сразу после установки соответствующего перехвата.

`PoliceRuntime` — внутренний объект интеграции, а не чистая модель игры.
Его реализации разделены по сценариям: `initialization`, `callbacks`,
`controller`, `membership`, `detection`, `targets`, `backup`, `arrests`,
`race`, `hud`, `speech`, `siren`, `frontend`, `abilities`.
Native-наблюдения и согласование нескольких подсистем остаются здесь;
правила отдельных контроллеров и их состояние находятся в прикладных каталогах.

## Игровые типы и локальные представления

`*View` хранит заимствованный указатель и не создаёт игровой объект.
Его нельзя накладывать на игровую память через `reinterpret_cast<View*>`.
`GetNativeObject()` возвращает указатель на соответствующий тип SDK;
`IsValid()` выполняет локальные проверки, но не продлевает жизнь объекта.

| Представление | Тип SDK / смысл указателя |
| --- | --- |
| `AITargetView` | `MW05::AITarget` |
| `IPursuitView` | `MW05::IPursuit`, вторичный интерфейс `AIPursuit` |
| `IVehicleView` | `MW05::IVehicle` |
| `IVehicleAIView` | `MW05::IVehicleAI`, возвращаемый `IVehicle::GetAIVehiclePtr` |
| `ISimableView` | `MW05::ISimable` |
| `IPerpetratorView` | `MW05::IPerpetrator` |
| `GRaceStatusView` | `MW05::GRaceStatus` |
| `GRacerInfoView` | Запись гонщика, разрешаемая через `GRaceStatus` и индекс. |

`IPursuit*` и первичный `AIPursuit*` имеют разные начала отсчёта смещений.
Аналогично `IVehicleAI*` не означает первичный адрес `AIVehicle`.
Имена старых обёрток `CAIPursuit` и `CAIVehicle` скрывали это различие.

Методы, представляющие native-вызов, используют имена SDK:
`GetNumCops`, `GetPursuitDuration`, `GetCoolDownTimeRemaining`,
`GetCoolDownTimeRequired`, `GetTimeToBackupSpawned`, `GetPursuitStatus`,
`PursuitMeterCanShowBusted`, `GetNumCopsRemainingInWave`,
`GetVehicleName`, `GetAIVehiclePtr`, `ComputeHeading`.
Представления сохраняют проверки доступности: например, `ComputeHeading`
сообщает, удалось ли получить направление, тогда как native-метод SDK
возвращает `void`.

`GetArrestProgress`, `ReportPerpSighted`, `RestoreActiveChaseFromPlayerSight`,
`SetHeatRange`, `PublishPoliceResult`, `CommitRacerBust`, фильтры столкновений
и `CopSpawnService` — локальные операции адаптации. Они не объявляются
методами upstream SDK. `PursuitStatus::Unknown` также является локальным
значением для недоступного интерфейса; значения 0–4 совпадают с
`MW05::ePursuitStatus`.

## Граница ABI

`nfs/mw05/types.hpp` содержит совместимые предварительные объявления типов
SDK. SDK не включён целиком и не является новой зависимостью сборки.
Обёртки используют явные MSVC x86 calling conventions, rebasing и проверенные
слоты вместо наследования игровых C++ интерфейсов в MinGW.

`interface_slots.hpp` задаёт 81 слот `IPursuit` и 36 слотов `IPursuitAI`.
Остальные обозначения слотов погони вычисляются из этого перечисления.
Bridge игрока назначает каждый thunk по имени слота; его первые два поля
по-прежнему содержат vtable и COM owner. Native-код, lifetime и владение
игровыми объектами не следует менять под видом переименования типов.

Новый native-вызов добавляется в `nfs/` с проверенным ABI. Новое полицейское
правило добавляется в соответствующий прикладной контроллер. Их связывание
выполняется в runtime через именованную операцию. Общие `nfs`-адаптеры и
установщики хуков не должны подключать прикладные контроллеры.

## Проверка изменений

При рефакторинге сверены состав методов runtime, пути CMake и локальных
include, направления зависимостей и порядок обоих интерфейсов по указанной
ревизии SDK. Это проверка исходников, а не компиляция или проверка поведения.
Сборка, загрузка ASI и игровые переходы требуют отдельных проверок.
