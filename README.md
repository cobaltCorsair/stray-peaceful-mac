# Stray Peaceful Mode for macOS

A small open-source mod for the native Steam version of **Stray 1.5** on
Apple Silicon Macs.

It makes the cat effectively invisible and harmless to Zurks and Sentinels:

- Sentinels cannot detect, lock on to, or become aggressive toward the cat.
- Zurk swarms cannot see the cat.
- Individual Zurks cannot initiate an attack, jump onto the cat, or attach
  themselves to it.
- Meowing remains audible because several story sections require the player to
  lure Zurks. They may move toward the sound but cannot attack the cat.

The mod does not replace game assets, edit save files, or modify the installed
game executable. It is loaded into the running game with
`DYLD_INSERT_LIBRARIES` and patches only the relevant native functions in
memory.

> [!IMPORTANT]
> This is an unofficial fan project. It is not affiliated with BlueTwelve
> Studio, Annapurna Interactive, or Valve. Game updates may change the native
> symbols and require an updated build of the mod.

## Compatibility

- Native macOS Steam build of Stray 1.5
- Apple Silicon (`arm64`)
- macOS 12 or later

The included compatibility probe checks all required symbols before the mod is
used. The library also refuses to apply partial patches when a required symbol
is missing.

## Build

Install Apple's Xcode Command Line Tools, clone the repository, and run:

```bash
make check
```

The signed library will be created at:

```text
build/StrayPeaceful.dylib
build/stray-peaceful-launcher
```

`make check` uses the default Steam installation path. If Stray is installed
elsewhere, pass the app path explicitly:

```bash
make check APP="/path/to/Stray.app"
```

## Install

Steam on macOS does not support the Linux-style
`DYLD_INSERT_LIBRARIES=... %command%` launch option. The project therefore
builds a small native launcher that sets the environment variable and replaces
itself with the real game process.

Open Steam → Stray → Properties → General → Launch Options and enter:

```text
"/absolute/path/to/stray-peaceful-mac/build/stray-peaceful-launcher" %command%
```

Replace `/absolute/path/to/stray-peaceful-mac` with the actual clone location,
then restart the game.

## Verify

After launching Stray, inspect:

```text
~/Library/Logs/StrayPeaceful.log
```

A successful load ends with:

```text
Peaceful mode: 13/13 safeguards enabled
```

The current build was tested in the Rooftops chapter: Zurks did not detect or
attack the cat.

## Uninstall

Clear Steam Launch Options and restart the game. No original game files need
to be restored.

## Русская инструкция

Мод предназначен для нативной Steam-версии **Stray 1.5** на Mac с Apple
Silicon. Стражи не замечают кота, а зурки не видят его, не прыгают на него и
не могут прицепиться. Мяуканье оставлено слышимым, поскольку оно используется
в обязательных сюжетных приманках.

Сборка:

```bash
make check
```

Затем укажите абсолютный путь к собранному launcher в Steam → Stray →
«Свойства» → «Общие» → «Параметры запуска»:

```text
"/абсолютный/путь/stray-peaceful-mac/build/stray-peaceful-launcher" %command%
```

На macOS Steam не понимает Linux-вариант
`DYLD_INSERT_LIBRARIES=... %command%`, поэтому используется нативный
launcher. Для удаления мода достаточно стереть эту строку из параметров
запуска.

## License

[MIT](LICENSE)
