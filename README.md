# Slac Launcher

A desktop launcher for **Minecraft: Java Edition** on Windows, written in C++20 and Qt 6.

<p align="center"><img src="resources/logo.png" width="160" alt="Slac Launcher logo"></p>

## Features

- **Instances** — every instance has its own game folder, Minecraft version, mod loader
  (vanilla, **Fabric**, **Quilt**, **Forge** or **NeoForge**), memory, JVM arguments and Java. Version and loader can be
  changed later in the instance settings. Instances can be grouped, renamed and deleted.
- **Export and import** — save an instance as a **Modrinth** pack (`.mrpack`), a **CurseForge** pack (`.zip`)
  or a full **Slac Launcher** pack (`.slacpack`), choosing which folders go in, and create instances from any of
  these files. A pack file can also be dragged onto the launcher window or opened with it from Explorer.
- **Worlds** — add worlds from a folder or `.zip`, rename, copy, save as `.zip` or delete them (deleted worlds go to
  the Recycle Bin). Each world has its own **data packs** from Modrinth.
- **Servers** — the same list as the game's *Multiplayer* menu: add, edit, remove and reorder servers.
- **Mods, resource packs and shaders** from **Modrinth** and **CurseForge**
  - search with icons, full descriptions and images;
  - select several at once and pick a specific version before installing;
  - required dependencies are downloaded automatically;
  - installed content: enable/disable with a checkbox, change version, update all, remove.
- **Java** — the right Java runtime for each Minecraft version is downloaded automatically
  (Mojang runtimes), or can be installed / chosen manually per instance.
- **Accounts** — Microsoft (device code sign-in), Ely.by (in the browser or with login and password) and offline.
  Accounts are stored encrypted (see [Where data is stored](#where-data-is-stored)).
- **Console** — game output is shown inside the launcher (no extra cmd window);
  it can open automatically when the game starts. The log of the last run is kept in `console.log`.
  The **Share** button uploads the log to [mclo.gs](https://mclo.gs) and copies the link.
- **All Minecraft versions** — from the newest releases down to old betas and alphas.
- **Updates** — the launcher checks GitHub Releases in the background on startup (or with the *Updates*
  button), shows the release notes and installs the new version over the old one, keeping your data.
- **Languages** — English, Russian and Ukrainian are built in and switch instantly; Polish and other
  languages are loaded from a separate GitHub repository (see [Translations](#translations)).

## Download

Get the latest build from the **Releases** page:

- `SlacLauncher-Setup-<version>.exe` — installer. Installs for the current user, no admin rights,
  into `%APPDATA%\Slac Launcher`.
- `SlacLauncher-<version>-portable-win64.zip` — portable version: extract anywhere and run
  `SlacLauncher.exe`.

### Where data is stored

Instances, accounts and settings are stored in the `data` folder next to `SlacLauncher.exe`.
If that folder is not writable (e.g. the launcher is in Program Files), `%APPDATA%\Slac\Slac Launcher`
is used instead. The `LAUNCHER_HOME` environment variable overrides both.

`data/accounts.json` is encrypted with Windows DPAPI and can only be read by the same Windows user on the same
computer. If you move a portable copy to another PC, add your accounts again (the old file is kept as
`accounts.json.unreadable`). Older unencrypted files are encrypted automatically on first start.

## Building from source

Requirements (Windows):

- Visual Studio 2022 with the C++ workload (MSVC x64)
- Qt **6.12.1** for `msvc2022_64` (other Qt 6 versions should work too)
- [vcpkg](https://github.com/microsoft/vcpkg) — dependencies come from `vcpkg.json`
  (curl, openssl, nlohmann-json, libwebp, miniz)
- CMake 3.21+ and Ninja (both ship with Visual Studio)

`CMakePresets.json` expects Qt in `C:/Qt/6.12.1/msvc2022_64` and vcpkg in `C:/vcpkg` —
change the paths there if yours differ. Then open the folder in Visual Studio, CLion or Rider and
choose the **x64 Debug** / **x64 Release** preset, or build from a *Developer PowerShell*:

```powershell
cmake --preset x64-release
cmake --build out/build/x64-release
```

The build copies Qt DLLs and plugins next to the executable (`windeployqt`).

### CurseForge API key

The CurseForge catalog needs an API key ([console.curseforge.com](https://console.curseforge.com)).
The key is **not stored in the repository**. Add it as a repository secret `CURSEFORGE_API_KEY`
(*Settings → Secrets and variables → Actions*): the **Build** workflow writes it into
`kBuiltinCurseForgeKey` in [`src/launcher.hpp`](src/launcher.hpp) on the build machine before compiling,
so every build and release works with CurseForge out of the box.
Local builds have no built-in key unless you put one there yourself (don't commit it).
A key entered in the launcher settings always takes precedence.

### Ely.by sign-in via the website

"Sign in with browser" uses Ely.by OAuth2: the launcher opens the Ely.by sign-in page and receives the
result on `http://127.0.0.1:25595/ely` (PKCE, no client secret needed). Register an application at
[account.ely.by/dev/applications](https://account.ely.by/dev/applications) with the type
**Desktop application** (the *Website* type does not allow loopback redirect addresses) and add its
client id as the repository secret `ELY_CLIENT_ID` — the **Build** workflow writes it into `src/accounts.hpp`.
Without it only the login/password sign-in is available.

Targets:

- `SlacLauncher` — the GUI launcher;
- `slac-cli` — a console version (accounts, instances, mods, translation export).

### Installer

Install [Inno Setup](https://jrsoftware.org/isinfo.php) 6 or 7 and run:

```powershell
powershell -ExecutionPolicy Bypass -File tools\make-installer.ps1
```

It builds the Release version, collects everything into `dist\SlacLauncher` and creates
`installer\Output\SlacLauncher-Setup-<version>.exe`.

## Releasing

The launcher version is defined in one place — `SLAC_VERSION` in [`src/updater.hpp`](src/updater.hpp).
The installer and the CI read it from there.

1. Bump `SLAC_VERSION`.
2. Write the release notes in `release-notes/<version>.md` (English) and push.
3. On GitHub: **Actions → Make Release → Run workflow** (optionally add a description).

The workflow builds the launcher, creates the tag `v<version>` and a GitHub Release with the installer
and the portable zip. Every push also runs the **Build** workflow, whose artifacts are available in
the Actions tab.

## Translations

Interface strings are written in Russian in the code (`T("…")` in the GUI, `tl("…")` in the core) and
translated through [`src/i18n_table.inc`](src/i18n_table.inc).

Translations can also live in a separate GitHub repository — set its address in
`SLAC_TRANSLATIONS_REPO` in [`src/updater.hpp`](src/updater.hpp). The launcher downloads
`languages.json` and `<code>.json` files from it on startup, caches them in `data/translations` and applies
them on the fly, so translations can be fixed and new languages added without releasing a new launcher.
To generate the files for that repository (keys are the English texts):

```powershell
slac-cli translations export translations-repo
```

## Console version

```
slac-cli account add-offline Steve
slac-cli create test 1.21.1 fabric
slac-cli mod add test fabric-api
slac-cli mod add test sodium
slac-cli play test
```

Run `slac-cli` without arguments to see all commands.

## Project structure

| Path | Contents |
|---|---|
| `src/` | core library: accounts, versions, instances, Java, mods (Modrinth / CurseForge), modpacks, worlds, updates, i18n |
| `src/gui/` | Qt interface |
| `resources/` | logo, window icon, exe icon |
| `installer/` | Inno Setup script and installer translations |
| `release-notes/` | release notes for each version (used by the release workflow) |
| `tools/` | installer and logo scripts |
| `.github/workflows/` | CI build and release workflows |

## Known limitations

- Forge and NeoForge are installed with their official installers; very old Forge versions (before 1.13) may not support automatic installation.
- Microsoft sign-in needs an approved Azure application ID (`kBuiltinMsClientId` in `src/launcher.hpp`
  or *Microsoft Client ID* in the settings).


## I`m using cloude code for gui
