# Build with Visual Studio 2019

This repository targets **Visual Studio 2019**, the **v142** C++ toolset, **C++17**, and **x64**. Machine-specific dependency paths stay outside Git.

## Prerequisites

- Visual Studio 2019 with the **Desktop development with C++** workload
- A Windows 10 SDK installed through Visual Studio Installer
- MySQL Connector/C++ 8.x, x64
- OpenSSL, x64, with MSVC-compatible import libraries
- Optional: Cairo through Visual Studio's vcpkg integration for PDF export

The Advanced project uses the existing MySQL Connector/C++ integration and OpenSSL SHA-256 code. These dependencies are not vendored into the repository. Cairo is auto-detected: without its headers the application still builds, while PDF export reports that the optional feature is unavailable.

## One-time local setup

1. Copy `Local.Build.props.example` to `Local.Build.props`.
2. Edit the MySQL and OpenSSL paths in `Local.Build.props` for your computer.
3. Copy `config.ini.example` to `config.ini` and replace the placeholders with local database values.
4. Never commit either local file. Both are ignored.

The default paths in the template are examples only. The project checks required include/library directories before compilation and reports a clear error if a path is missing.

## Build in the IDE

1. Open `Workshop1_Danil.sln` in Visual Studio 2019.
2. Select `Debug | x64` for development or `Release | x64` for a portfolio build.
3. Choose **Build > Build Solution**.

Outputs are written to `bin\x64\<Configuration>\`. Intermediate files go to `obj\`.

The post-build step copies available MySQL/OpenSSL runtime DLLs and the MySQL `plugin` directory from the configured runtime paths. Visual Studio starts the program with the repository root as its working directory so the ignored `config.ini` is found.

## Command-line build

Run from a Visual Studio 2019 Developer Command Prompt:

```bat
msbuild Workshop1_Danil.sln /m /p:Configuration=Debug /p:Platform=x64
```

Use `Release` instead of `Debug` for an optimized build.

## Troubleshooting

- **v142 toolset missing:** install MSVC v142 in Visual Studio Installer.
- **MySQL or OpenSSL directory error:** correct `Local.Build.props`.
- **LNK1104 for a dependency:** confirm the library is x64 and the configured directory contains the named `.lib` file.
- **Runtime DLL error:** confirm the configured runtime directory contains the required x64 DLLs, then rebuild.
- **PDF export unavailable:** install Cairo with MSVC-compatible x64 libraries (vcpkg integration is the simplest route) and rebuild; CSV/TXT export remains available without it.
