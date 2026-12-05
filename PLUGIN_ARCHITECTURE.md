# FluxBar Plugin API v1 — архитектурная основа / Foundation

Поддерживаются только декларативные JSON-манифесты с провайдером local-clock.
Пример: [plugins/demo-clock/manifest.json](plugins/demo-clock/manifest.json).
Это реальные местные часы в отдельном FluxBarPluginHost, а не случайная или
демонстрационная системная телеметрия. Произвольные QML, JS, DLL, EXE, команды,
пути импорта и сетевые провайдеры не поддерживаются и отклоняются.
Публичный SDK, новые providers и магазин остаются будущими этапами.

## Установка и разрешения / Installation and permissions

Studio → Плагины позволяет выбрать локальный JSON либо установить пример.
Установка сохраняет только нормализованный манифест в AppLocalData/plugins/v1;
соседние файлы/архивы не копируются. Ссылки, junctions и неизвестные поля
отклоняются. Плагин устанавливается отключённым. Для включения требуется явно
разрешить clock.read; список прав v1 состоит только из этого разрешения.

Внешний registry расширяет WidgetCatalog до создания WidgetEngine. Установленные
типы имеют ID plugin:PLUGIN_ID/WIDGET_ID и доступны во всех семи зонах.
Просмотр каталога/установленный, но неиспользуемый плагин не запускает Host.
Несколько экземпляров делят один процесс и источник. Отключение последнего
потребителя прекращает процесс/таймеры. Ошибка источника не завершает FluxBar.

Root plugins.version=1 содержит bounded installed records: manifest, enabled,
grants. Настройки сохраняются QSaveFile через SettingsManager. Профили не могут
устанавливать плагины или предоставлять права. Удаление исключает только типы
этого плагина из текущей компоновки и сохранённых профилей одной записью,
останавливает Host и удаляет принадлежащий ему JSON. Другие виджеты и личные
данные не удаляются. Ошибка записи сохраняет предыдущую активную конфигурацию.

## Манифест / Manifest

manifestVersion=1, apiVersion=1, kind=declarative, id, localized name{ru,en},
version, permissions:[clock.read], widgets. ID имеет ограниченный dotted формат,
имена ≤80 символов, файл ≤32768 bytes, ≤16 widgets, ≤32 installed plugins.
Widget требует id/name/provider=local-clock; иконка только встроенная clock.
Геометрия/форматы ограничены движком; интервалы 1000–60000 мс. Неизвестная версия,
провайдер или разрешение отклоняются. Исходный пакет не исполняется.

## IPC и жизненный цикл / IPC and lifecycle

Фиксированный Host из папки приложения запускается QProcess без shell и без
manifest-specified аргументов. Environment содержит только Windows/TEMP/PATH,
без токенов интеграций. IPC — приватные stdin/stdout pipes, JSONL UTF-8:

```json
{"protocol":1,"id":1,"op":"initialize","manifest":{},"grants":["clock.read"]}
{"protocol":1,"id":1,"ok":true,"data":{"ready":true,"apiVersion":1}}
{"protocol":1,"id":2,"op":"sample"}
{"protocol":1,"id":2,"ok":true,"data":{"state":"ready","timestamp":"2026-12-05T12:00:00.000+03:00","unixMs":1796461200000,"time":"12:00:00","date":"2026-12-05"}}
```

В initialize передаётся полный валидный manifest (пустой объект выше обозначает
место для него, не допустимый пакет). ID возрастают; один запрос ожидает ответа.
Host не собирает данные до initialize. sample читает текущие часы; parent делит
результат между представлениями. EOF/shutdown завершает Host. Некорректный,
неожиданный, устаревший ответ переводит источник в error, не выдаётся как свежий.
Deadline 3с, автоматические retries аварии ограничены двумя с backoff в минуту;
ручная retry явная. Frame≤65536 bytes, input≤131072 bytes, depth≤8,
≤32 fields/object, ≤128 array items, строки≤4096, ≤32 frames/read cycle.

## Ограничения Windows / Windows constraints

До initialize прикрепляется Job Object: 128 МиБ committed process memory,
один процесс, CPU hard cap 10%, kill-on-job-close. Ошибка применения закрывает
источник; elevation не запрашивается. API находятся в platform/windows.
Закрытие родителя уничтожает Job/Host; stdin EOF — дополнительный путь выхода.

Это ограничения ресурсов и разделение аварий, **не полная sandbox**. Job не
запрещает доступ к файлам/сети сам по себе. Поэтому v1 выполняет только собственный
Host с фиксированным allowlisted провайдером. Недоверенный native-код потребует
отдельного restricted-token/AppContainer launcher и проверяемого broker.
[Qt QProcess](https://doc.qt.io/qt-6.8/qprocess.html),
[Windows Job Objects](https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects).

Plugin Host связан только с Qt Core/протоколом; shell, recovery, Watchdog,
Credential Manager, clipboard и медиасессии в него не передаются.
