# AxGram Desktop 7.6.0

Apply the [submodule patches](../../patches/README.md) before configuring CMake. Supply your own TDESKTOP_API_ID and TDESKTOP_API_HASH.

## Linux x86-64

Build the Release target with the Telegram Desktop Linux build environment.

Strip the resulting `out/Release/AxGram` executable and run `Telegram/build/package-linux-appimage.sh` with the source directory, stripped executable, executable linuxdeploy AppImage and output directory. The packaged application uses system GTK 3 and FUSE 2.

## Windows x64

Use the Windows dependency layout and Visual Studio toolchain described in the project build documentation. Configure x64 with the API settings, native auto-update disabled and archive database encryption disabled. Build the `Telegram` target in Release and run `Telegram/build/package_windows.ps1` with the binary directory, Inno Setup compiler and `-WithoutUpdater`.
