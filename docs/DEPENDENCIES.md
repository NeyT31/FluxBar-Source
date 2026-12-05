# Зависимости и распространение

## Кандидат 0.0.7 на Qt 6.12.1

Используется официальный Qt 6.12.1 MSVC x64 (qtbase, qtdeclarative, qtsvg).
Не применяйте к этому кандидату старые DLL или параметры по умолчанию из QA
сборок ниже. Для самостоятельной сборки явно задайте расположение нового SDK:

```powershell
./scripts/build.ps1 -QtDir 'C:\Qt\6.12.1\msvc2022_64'
./scripts/deploy.ps1 -QtDir 'C:\Qt\6.12.1\msvc2022_64'
```

Эта команда deploy предназначена для локальной QA, а не для публикации.
Кандидат раскладывается в пустой каталог; используется системный D3DCompiler
Windows 11. Qt SDK, исходники сторонних библиотек и готовая сборка не входят
в Git. Исходники соответствующих модулей Qt:
https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/

Часть ниже документирует исходную локальную QA сборку 0.0.7 на Qt 6.8.3, а
не состав этого кандидата.


Локальный toolchain: MSVC 2022 v143, Windows SDK 10.0.26100, CMake, Qt 6.8.3.
aqtinstall используется только для загрузки официальных архивов Qt; Python,
aqtinstall и CMake не входят в runtime FluxBar. DLL Qt подключаются динамически.

Используемые runtime-модули Qt: Core, Gui, Widgets, Qml/Quick/QuickControls2,
Concurrent, дополнительные runtime-зависимости согласно windeployqt. Qt Test
используется только при сборке тестов. Inno Setup ещё не подключён.

Qt доступен под коммерческой лицензией либо условиями open source, включая
LGPLv3 для соответствующих модулей. Выбор LGPL требует выполнения её условий;
динамическая линковка сама по себе не является полным аудитом соответствия.
Нужно предоставить лицензии, notices, возможность замены библиотек и применимые
исходники/предложения исходников и проверить third-party components конкретной
сборки. Набор GPL-only модулей не добавлять без отдельного лицензионного решения.

Перед публичной поставкой нужен полный инвентарь именно dist/FluxBar и
проверка Qt SBOM (`C:/Qt/6.8.3/msvc2022_64/sbom`), лицензий MSVC runtime и
third-party notices. Текущая dist-папка — локальная QA-сборка, не публичный релиз.
Код FluxBar в публичном снимке RC3 лицензирован по MIT; сторонние компоненты сохраняют свои лицензии.

Источники:
- https://doc.qt.io/qt-6/licensing.html
- https://doc.qt.io/qt-6/licenses-used-in-qt.html
- https://doc.qt.io/qt-6.8/windows-deployment.html

Системные показатели:
- https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes
- https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-globalmemorystatusex

v0.0.3 дополнительно использует штатные библиотеки Windows PDH, DXGI, IP Helper,
Power API, C++/WinRT Windows Media Control. windowsapp.lib — системный import lib;
новых сторонних runtime-пакетов для этих источников нет. NVML динамически и
необязательно загружается из установленного драйвера, DLL не распространяется.
Codex App Server и Happ — отдельные установленные пользовательские приложения;
их бинарные файлы/авторизация/конфигурация не входят в dist и репозиторий.
