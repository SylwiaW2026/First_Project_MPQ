# MPQ Inspector

MPQ Inspector is an Android read-only MPQ browser backed by StormLib. The app
currently opens an archive selected through Android's Storage Access Framework,
lists files exposed by the archive's file list, shows file sizes, and previews
small text files. It does not modify or export archive contents yet.

The repository also contains `mpqfs`, a C99 MPQ v1 reader/writer library used
by the native tests. The Android browser currently uses StormLib through JNI.

## Build the Android app

Requirements: JDK 17, Android SDK, Android NDK, and Gradle 8.1.1.

```sh
git clone --recurse-submodules https://github.com/SylwiaW2026/First_Project_MPQ.git
cd First_Project_MPQ
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.

## Use the app

1. Launch MPQ Inspector and tap **Wybierz archiwum MPQ**.
2. Select an `.mpq` archive in the Android document picker.
3. Filter the listed paths or select a file to see its uncompressed size.
4. Small `.txt`, `.h`, `.cpp`, `.json`, `.ini`, `.xml`, and `.cfg` files can be
   previewed as UTF-8 text. Previews are limited to 256 KiB.

The selected archive is copied to the app's private cache before native
inspection. The app uses SAF and does not request broad storage permissions.

## Build and run native tests

Requirements: CMake, a C99 compiler, zlib, and bzip2 development libraries.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
./build/mpqfs_test
```

The test suite does not require game archives. The `writer_save_file_layout`
test skips its optional comparison when `share_0.sv` is not present.

## Continuous integration

GitHub Actions runs the native test suite and builds the Android debug APK on
pushes and pull requests to `main`. The APK is uploaded as the
`mpq-viewer-debug-apk` workflow artifact.

## Planned work

- Stream extraction to SAF destinations and archive-wide export.
- Complete MPQ inventory and metadata export.
- Devilution/DevilutionX item data indexing and JSON/CSV output.
- CLI commands and integration fixtures that do not redistribute copyrighted
  game data.

The MPQ format support and DevilutionX data layouts vary by archive/version;
item indexing must be validated against user-provided archives.
