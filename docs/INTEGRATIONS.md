# Интеграции и системные данные v0.0.3

Исследовано и проверено 2026-11-30. Неполученные показатели остаются неизвестными;
демонстрационные значения в production-источниках отсутствуют.

## Codex

Используется официальный Codex App Server по stdio: дочерний `codex.exe app-server
--stdio`, JSON-RPC initialize с clientInfo, initialized, account/rateLimits/read.
Читается bucket codex из rateLimitsByLimitId с fallback на rateLimits. usedPercent
преобразуется в остаток, resetsAt трактуется как Unix seconds. Отсутствующий/null
лимит не превращается в 100%. Возвращаются реальные длительности обоих окон.

Поиск codex.exe: PATH, Windows package family через Package API, установленный
WindowsApps; пользователь может задать абсолютный путь в настройках. Проверен
установленный codex-cli 0.171.0-alpha.13.2. Живой Qt Test получил оба лимита и reset
из текущей авторизации. Значения меняются во времени и не фиксируются в исходниках.

Адаптер выключен по умолчанию. При включении опрашивает раз в 5 минут и вручную,
таймаут запроса 20 с, stdout ограничен 1 МиБ; stderr отбрасывается. После ответа
stdin закрывается, завершается только собственный дочерний сервер. При отключении
таймер и процесс останавливаются, данные скрываются. FluxBar не читает auth.json,
браузерные токены или чаты; авторизацией и внешним запросом управляет сам Codex.
Без установленного/авторизованного клиента показывается соответствующая ошибка.

Источник: [Codex App Server](https://developers.openai.com/codex/app-server/).

## Happ VPN

Проверен установленный Windows-клиент Happ 4.1.3.604. Найдены Happ.exe, happd.exe,
компоненты core/TUN и зарегистрированная схема happ. Официальные App management
документы описывают ссылки/подписки и provider configuration; поддерживаемый
Windows status/control RPC для чтения активного сервера, трафика подписки и срока
подписки не подтверждён. Приватные порты, файлы подписок и внутренние протоколы
не исследовались через извлечение личной конфигурации.

Реализована ограниченная платформа-обёртка: запуск установленного Happ.exe,
проверка процесса по полному пути, признак поднятого интерфейса с alias Happ.
Ни один из этих признаков не доказывает соединение. connectionVerified всегда
false до появления подтверждённого публичного контракта. Подключение/отключение,
сервер, тариф и лимит не имитируются. Общая скорость Windows-интерфейса доступна
в сетевом виджете; это не статистика подписки Happ. Виджет выключен по умолчанию.

Источники: [Happ developer docs](https://www.happ.su/main/dev-docs),
[App management](https://www.happ.su/main/dev-docs/app-management).

## GPU, сеть, питание

- GPU: DXGI перечисляет первый аппаратный адаптер. Документированные PDH counters
  GPU Engine / GPU Adapter Memory читают загрузку самого занятого движка и общую
  память адаптера. DXGI QueryVideoMemoryInfo не используется как общая VRAM:
  этот API сообщает бюджет/использование вызывающего процесса.
- Температура: необязательная установленная NVML из System32 для единственной
  точно совпадающей NVIDIA-карты. DLL не скачивается и не поставляется. На Intel/
  AMD или при недоступном датчике выводится «Датчик недоступен». Multi-GPU выбор
  и другие документированные поставщики температуры остаются развитием.
- Интернет: GetIfTable2, 64-битные счётчики октетов, монотонное время, разность
  двух отсчётов. Выбирается один интерфейс (маршрут по умолчанию или ручной выбор);
  loopback, внутренние filter/endpoint interfaces исключаются. Смена интерфейса/
  сброс счётчика требует нового baseline. Суммирования physical + TUN нет.
- Батарея: GetSystemPowerStatus, включая питание и оставшееся время. Unknown и
  отсутствие батареи различаются; время не вычисляется из процента заряда.

SystemWidgets выполняет чтение в QtConcurrent без перекрытия запросов. Отключённый
источник не опрашивается; завершение уже начатого чтения не возвращает его в UI.
При выключении GPU PDH query закрывается; при полном выключении таймер остановлен.

Источники: [PDH](https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhaddenglishcounterw),
[GetIfTable2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getiftable2),
[GetSystemPowerStatus](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getsystempowerstatus),
[NVML](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html).

## Музыка и календарь

C++/WinRT GlobalSystemMediaTransportControlsSessionManager, MTA worker, ограниченные
async ожидания, текущая/выбранная реальная сессия. Читаются metadata, playback,
timeline, capabilities; доступны только поддержанные плеером toggle/next/previous.
Обложка ограничена 2 МиБ, загружается при смене трека, хранится только в памяти.
Сбой обложки не отбрасывает metadata. Опрос 2 с, прекращается вместе с виджетом.
Нет медиасессий — отдельное idle-состояние. Плееры без GSMTC не поддерживаются.

Календарь локальный: Qt MonthGrid/DayOfWeekRow, текущий день, навигация месяцев,
выбор даты. Внешние события/учётные записи календаря не подключаются.

Источник: [Windows Media Control](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager).
