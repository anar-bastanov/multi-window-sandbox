# Multi Window Sandbox

It is a small native Windows prototype where several borderless app windows act as one shared space for magnetic balls. The balls exist in global desktop coordinates. A ball is visible only through the app windows. When two app windows overlap, the visible domain connects; when windows separate, the visible domain splits.

![Preview](res/preview.png)

## Requirements

- Windows 10 or newer
- CMake 3.20 or newer
- A C++17 compiler
- Visual Studio Build Tools or Visual Studio with the Desktop C++ workload

> [!TIP]
> The app uses native Win32/GDI rendering and should run on ordinary Windows systems. However, performance may decrease on battery power due to system power-saving behavior.

## Build

The precompiled `.exe` along with the default config file can be downloaded from the latest [GitHub Releases](https://github.com/anar-bastanov/multi-window-sandbox/releases/latest).

For manual builds, run the following command from the project folder:

```bat
build.bat
```

The build script executes:

```bat
cmake -S . -B build
cmake --build build --config Release
```

> [!TIP]
> If Visual Studio and its required components are correctly installed but you still get an error during build, try running the script from a [Developer Shell](https://learn.microsoft.com/en-us/visualstudio/ide/reference/command-prompt-powershell?view=visualstudio).

## Run

The final `.exe` is placed somewhere under `build\`. Launch the program manually, or:

```bat
run.bat
```

The run script checks common output locations, including:

```text
build\MultiWindowSandbox.exe
build\Release\MultiWindowSandbox.exe
build\Debug\MultiWindowSandbox.exe
build\bin\MultiWindowSandbox.exe
build\bin\Release\MultiWindowSandbox.exe
build\bin\Debug\MultiWindowSandbox.exe
```

## Controls

| Action | Control |
|---|---|
| Move a window | Drag inside the window |
| Resize a window | Drag an edge or corner |
| Maximize/restore | Double-click inside the window |
| Create a new window | `N` |
| Close focused window | `Q` |
| Minimize focused window | `M` |
| Quit | `Esc` |

## Configuration

Edit `mwsconfig.ini` before running the app.

Common values:

```ini
ball_count=700
ball_radius=5.0
ball_gap=4.85
gravity=370.0
attraction_radius=48.0
window_carry=0.0
initial_windows=2
```

Useful performance values:

```ini
substeps=2
separation_iterations=2
max_neighbors=16
```

## License

Copyright &copy; 2026 Anar Bastanov <br>
Distributed under the [MIT License](http://www.opensource.org/licenses/mit-license.php).
