# Slac Launcher

Консольный лаунчер Minecraft на C++20.

Что умеет:
- аккаунты: офлайн, Ely.by (через authlib-injector), Microsoft (device code flow)
- сборки (инстансы): vanilla и Fabric, у каждой своя папка `.minecraft`
- общие библиотеки/ассеты/версии, параллельная загрузка с проверкой SHA1
- моды с Modrinth: поиск и установка вместе с обязательными зависимостями
- при создании сборки версия сразу скачивается; во время любой загрузки появляется окно с процентами, скоростью и кнопкой «Отмена»
- вход Microsoft как в Prism: код копируется сам, страница открывается сама, есть таймер и отмена
- свой логотип: `resources/logo.png` (и `resources/icon.ico` для exe), см. `tools/make_icon.py`

## Сборка (Windows, Visual Studio + vcpkg)

```
git clone https://github.com/microsoft/vcpkg
vcpkg\bootstrap-vcpkg.bat
set VCPKG_ROOT=C:\путь\к\vcpkg

cmake -B build -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

Linux/macOS: то же самое, только `export VCPKG_ROOT=...` и `./bootstrap-vcpkg.sh`.

## Использование

```
SlacLauncher account add-offline Steve
SlacLauncher create test 1.21.1 fabric
SlacLauncher mod add test fabric-api
SlacLauncher mod add test sodium
SlacLauncher play test
```

Первый запуск создаёт `data/config.json`:

```json
{ "javaPath": "java", "msClientId": "", "memoryMb": 4096 }
```

- `javaPath`: путь к java.exe нужной версии (1.20.5+ требует Java 21, 1.18-1.20.4 Java 17).
- `msClientId`: ID вашего приложения из Azure (нужен только для входа через Microsoft). Чтобы вход работал без настройки, впишите ID в `kBuiltinMsClientId` в `src/launcher.hpp`.

## Известные ограничения

- Версии старше ~1.19 используют старую схему natives (распаковка из jar): не реализовано.
- Forge/NeoForge/Quilt не поддержаны (нужен запуск их installer).
- Токены хранятся в `accounts.json` открытым текстом. Дальше стоит шифровать (Windows DPAPI).
- Java не скачивается автоматически.
- Новые Azure-приложения Mojang сначала нужно одобрить (форма aka.ms/AppRegInfo), иначе вход Microsoft вернёт ошибку.
- Код не компилировался в среде, где он писался, возможны мелкие правки при первой сборке.
