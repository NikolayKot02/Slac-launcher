# Собирает Release-версию лаунчера, кладёт всё нужное в dist\SlacLauncher и делает установщик.
# Запуск из папки проекта (PowerShell):   .\tools\make-installer.ps1
# или из cmd:                             powershell -ExecutionPolicy Bypass -File tools\make-installer.ps1
# Готовый установщик: installer\Output\SlacLauncher-Setup-<версия>.exe
# Версия берётся из src\updater.hpp (#define SLAC_VERSION).
param(
    [string]$QtDir = "C:/Qt/6.12.1/msvc2022_64",
    [string]$Vcpkg = "C:/vcpkg"
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root

# Visual Studio (MSVC x64)
$dll = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\Tools\Microsoft.VisualStudio.DevShell.dll" |
    Select-Object -First 1
if (-not $dll) { throw "Не найдена Visual Studio" }
Import-Module $dll.FullName
Enter-VsDevShell -VsInstallPath $dll.Directory.Parent.Parent.FullName -DevCmdArguments "-arch=x64" -SkipAutomaticLocation 2>$null | Out-Null
Set-Location $root

# Сборка
$build = "out/build/x64-release"
cmake -S . -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl `
    "-DCMAKE_TOOLCHAIN_FILE=$Vcpkg/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows `
    "-DCMAKE_PREFIX_PATH=$QtDir" "-DQt6_DIR=$QtDir/lib/cmake/Qt6"
if ($LASTEXITCODE -ne 0) { throw "cmake configure завершился с ошибкой" }
# Число параллельных компиляций: каждому cl.exe с Qt и nlohmann-json нужно ~1.5–2 ГБ памяти.
# Без ограничения Ninja запускает по процессу на каждое ядро, и при нехватке памяти
# компилятор падает с «C1060: компилятору не хватает размера кучи».
$freeGb = [math]::Floor((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB)
$jobs = [math]::Max(1, [math]::Min([Environment]::ProcessorCount, [math]::Floor($freeGb / 2)))
Write-Host "Сборка в $jobs поток(ов), свободно памяти: $freeGb ГБ"
cmake --build $build --parallel $jobs
if ($LASTEXITCODE -ne 0) { throw "Сборка завершилась с ошибкой" }

# Папка с программой (то же, что делает GitHub Actions)
$dist = "dist/SlacLauncher"
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item "$build/*.exe", "$build/*.dll" $dist
$skip = @("CMakeFiles", "vcpkg_installed", ".cmake", ".qt", "Testing")
Get-ChildItem $build -Directory |
    Where-Object { $skip -notcontains $_.Name -and $_.Name -notlike "*_autogen" } |
    ForEach-Object { Copy-Item $_.FullName -Destination $dist -Recurse }
$crt = Get-ChildItem "$env:VCToolsRedistDir\x64" -Directory -Filter "Microsoft.VC*.CRT" | Select-Object -First 1
Copy-Item "$($crt.FullName)\*.dll" $dist
Remove-Item "$dist/vc_redist*.exe" -ErrorAction SilentlyContinue

# Установщик
$iscc = Get-ChildItem "C:\Program Files*\Inno Setup*\ISCC.exe" | Sort-Object FullName -Descending | Select-Object -First 1
if (-not $iscc) { throw "Не найден Inno Setup (ISCC.exe). Установите его с jrsoftware.org" }
& $iscc.FullName "/DSourceDir=$root\dist\SlacLauncher" installer\SlacLauncher.iss
if ($LASTEXITCODE -ne 0) { throw "Inno Setup завершился с ошибкой" }
Get-ChildItem installer\Output\*.exe | ForEach-Object { "Готово: $($_.FullName)" }
