# FluxBar

**Настраиваемая панель, верхний островок и виджеты для Windows 11.**

[Скачать для Windows 11 x64](https://github.com/NeyT31/FluxBar-Releases/releases/download/v0.0.7-rc3/FluxBar-0.0.7-rc3-win-x64.zip) · [Страница RC3 и SHA-256](https://github.com/NeyT31/FluxBar-Releases/releases/tag/v0.0.7-rc3)

![FluxBar Studio: настройка нижней панели](docs/screenshots/studio.png)

FluxBar Studio позволяет настроить виджеты, темы и профили. [Flux Island](docs/screenshots/island.png) показывает время, календарь и управление воспроизведением. По умолчанию FluxBar работает рядом со штатной панелью задач. Режим её замены включается отдельно.

## Собрать самостоятельно

Для RC3 использовались Windows 11 x64, Visual Studio 2022 Community с компонентом «Разработка классических приложений на C++», MSVC v143, Windows SDK 10.0.26100 и Qt 6.12.1 для MSVC 2022 x64. Нужен CMake 3.25 или новее для файла пресетов. Для простоты клонируйте проект в путь без кириллицы и пробелов.

```powershell
$env:FLUXBAR_QT_DIR = 'C:\Qt\6.12.1\msvc2022_64'
cmake --preset windows-msvc
cmake --build --preset release
$env:PATH = "$env:FLUXBAR_QT_DIR\bin;$env:PATH"
ctest --preset release
```

[Подробности сборки](docs/BUILD.md) · [Архитектура](docs/ARCHITECTURE.md) · [Зависимости и лицензии](docs/DEPENDENCIES.md) · [Сообщить об ошибке](https://github.com/NeyT31/FluxBar-Releases/issues/new)

Здесь опубликован исходный код, использованный для **RC3**, с обновлённой публичной документацией. Самостоятельная сборка не обещает побайтового совпадения с готовым ZIP. RC3 остаётся предрелизом.

## Лицензия

Код FluxBar распространяется по [MIT](LICENSE). Qt, Microsoft runtime и прочие сторонние компоненты сохраняют свои лицензии. Уведомления для готовой сборки находятся в `Third-party/NOTICE.txt` внутри ZIP релиза.
