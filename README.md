# JWGUIEngine

**A lightweight, fast, cross-platform C++ GUI framework.**

JWGUIEngine draws every control itself with Skia. Its API is small and regular, a few parts that each do one job, so it is easy to follow and to use correctly, whether you write the code or your coding agent does. Windows, Linux and macOS are supported today.

[![Version 1.0.4](https://img.shields.io/badge/version-1.0.4-blue.svg)](https://github.com/dokdeplus/JWGUIEngine-Package/releases/latest)
[![Windows | Linux | macOS](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg)](#native-on-every-desktop)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](#get-started)
[![MIT License](https://img.shields.io/badge/license-MIT-green.svg)](#license)

![The same engine on Windows, Linux and macOS](img/three-systems.png)

[![Download for Windows](https://img.shields.io/badge/Windows-x64-0078D6?style=for-the-badge)](https://github.com/dokdeplus/JWGUIEngine-Package/releases/latest)
[![Download for Linux x64](https://img.shields.io/badge/Linux-x64-E95420?style=for-the-badge)](https://github.com/dokdeplus/JWGUIEngine-Package/releases/latest)
[![Download for Linux arm64](https://img.shields.io/badge/Linux-arm64-C51A4A?style=for-the-badge)](https://github.com/dokdeplus/JWGUIEngine-Package/releases/latest)
[![Download for macOS](https://img.shields.io/badge/macOS-Apple%20silicon-555555?style=for-the-badge)](https://github.com/dokdeplus/JWGUIEngine-Package/releases/latest)

## What you can build

<table>
<tr>
<td width="50%"><img src="img/kind-1.png" alt="A customer form and a settings window in the Dark theme"></td>
<td width="50%">

### Business and data apps

Forms, lists and settings that people work in all day.

- Edit boxes, combo boxes, date pickers, trees, and lists with columns for many rows.
- Flex and Grid layouts that fit every window size and display scaling.
- Dark and Light themes and string tables, both switched while the app runs.

</td>
</tr>
<tr>
<td width="50%">

### Devices and apps that must not stop

Equipment screens, kiosks and control panels that run for months.

- Device code runs in modules, programs of their own. When one crashes or hangs, the screen stays and the module starts again.
- A new firmware gets a new module next to the others; the app stays as it is.
- Touch screens, an on-screen keyboard, gauges and live charts.

</td>
<td width="50%"><img src="img/kind-2.png" alt="Two device modules, each drawing its own screen inside the app"></td>
</tr>
<tr>
<td width="50%"><img src="img/kind-3.png" alt="JWDocument and JWMediaPlayer"></td>
<td width="50%">

### Media and documents

Play, show and edit the files people open every day.

- Video and music with subtitles and tracks, in one control.
- A word processor's editor with tables and pictures, saving OpenDocument, Word, PDF, Markdown and HTML.
- Markdown shown formatted, and PNG, JPEG, WebP, GIF and BMP pictures.

</td>
</tr>
<tr>
<td width="50%">

### Tools and editors

Apps with menus, panels and many files open at once.

- Menu bars, tabs, dockable panes and tool tips.
- Shortcuts written the way each system shows them (⇧⌘S on macOS), and keys the user can change.
- File dialogs, drag and drop with other programs, files on the clipboard, folders watched for changes.

</td>
<td width="50%"><img src="img/kind-4.png" alt="JWPaint and JWNote"></td>
</tr>
<tr>
<td width="50%"><img src="img/kind-5.png" alt="Settings over a 3D globe, and the Alkkagi game"></td>
<td width="50%">

### Games and 3D

Menus and HUDs over your own OpenGL picture, and whole games.

- The engine's controls drawn over a 3D or game view: the UI gets input first, the game the rest.
- Game pads, read by the game and moving through the UI.
- Animation and drag and drop; five games come as samples.

</td>
</tr>
</table>

Every app in these pictures comes in the package, ready to run (see [Samples](#samples)).

## Why JWGUIEngine

### Light and fast

- **Native code all the way.** C++ and Skia, on the CPU or the GPU for each window. No virtual machine, no browser engine, no script runtime.
- **Quick to start.** HelloScene shows its window about 50 ms after launch (Linux x64).
- **Small to ship.** Your app is one program, often a few hundred kilobytes, next to one engine library. Nothing to install.

### A design you can follow

- **Few parts, each with one job.** Views draw. Layout is a separate tree that only does the math (Flex, Grid, anchors). Style sheets decide the look. None of them reaches into another.
- **One UI thread, plain rules.** Work runs off it with `RunAsync` and comes back with `Post`; a view touched from the wrong thread is reported, not left to corrupt the screen. Each header says which thread may use it.
- **Failures stay small.** Device and driver code can run in modules in their own processes: a crash or a hang there is reported, the module restarts, and the app keeps running.
- **Screens in data or in code.** A screen can be a small XML file or built entirely in C++; both use the same controls.

### Made for agents and for review

- **Everything is text.** Screens (`.jwui`, XML), looks (`.jwss`, CSS-like) and words (JSON). No binary project files, no generated code: an agent writes them, a person reviews the diff.
- **Mistakes are named.** A style sheet error comes with its line and column; a project that cannot load says why.
- **See a screen without a build.** `JWGUIPlayer myapp.jwui --scene Settings` runs it as it is.
- **A guide that matches the code.** Every C++ sample in it was compiled against the engine, and one page is written for agents.

## Native on every desktop

One C++ code base and one project build and run on all three systems. Each one uses its own fonts, input methods (Korean, Japanese, Chinese), file dialogs and display scaling.

| | Windows | Linux | macOS |
|---|---|---|---|
| System | Windows 10 / 11, x64 | x64 or arm64, glibc 2.38 or later (Ubuntu 24.04, Debian 13, Raspberry Pi OS) | macOS 11 or later, Apple silicon |
| Compiler | MSVC x64 (Visual Studio 2026) | GCC 13 or Clang 17 | Apple Clang |
| Build | CMake 3.20+ or `JWGUIEngine.props` | CMake 3.20+ | CMake 3.20+ |

The web is planned.

## Get started

Download the package for your system and unpack it; nothing is installed. Then build the first example:

```sh
cd examples/HelloScene
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release     # Windows: add -A x64
cmake --build build --config Release
```

The screen is a short text file:

```xml
<Scene id="Main" width="420" height="220">
  <Window id="Root" layout="Flex" flexDirection="Column" gap="12" padding="24">
    <Static id="prompt" text="What is your name?"/>
    <EditBox id="nameEdit"/>
    <Button id="helloButton" text="Say hello"/>
    <Static id="answer"/>
  </Window>
</Scene>
```

and the C++ finds its controls by name:

```cpp
class HelloApp : public SceneApplication {
protected:
    void OnSceneLoaded(const std::string& sceneId, UIRenderView* root) override {
        auto button = root->FindByIdAs<UIButton>("helloButton");
        auto name = root->FindByIdAs<UIEditBox>("nameEdit");
        auto answer = root->FindByIdAs<UIStatic>("answer");
        button->ClickEvent.AddListener([=](UIRenderView*, const EventArgs&) {
            answer->SetText("Hello, " + name->GetText() + "!");
        });
    }
};
```

```cmake
find_package(JWGUIEngine 1.0 REQUIRED)
add_executable(Hello Main.cpp)
target_link_libraries(Hello PRIVATE JWGUIEngine::JWGUIEngine)
jwgui_configure_app(Hello PROJECT hello.jwui)
```

`jwgui_configure_app` puts the project inside your program, encrypted, and the engine library next to it. The guide's *Your first C++ app* walks through it in about ten minutes.

**Prefer to see it?** JWGUIEditor, in every package, opens the same file: place and name controls, edit styles and strings, and press **F5** to run the screen. It is a quick way to check a result; you never need it to build an app.

## Samples

Every package has these apps and games, made with the engine, ready to run in `bin`.

| | | | |
|---|---|---|---|
| ![JWMediaPlayer](img/sample-jwmediaplayer.png)<br>JWMediaPlayer | ![JWDocument](img/sample-jwdocument.png)<br>JWDocument | ![JWPaint](img/sample-jwpaint.png)<br>JWPaint | ![JWFiles](img/sample-jwfiles.png)<br>JWFiles |
| ![JWView](img/sample-jwview.png)<br>JWView | ![JWNote](img/sample-jwnote.png)<br>JWNote | ![JWCalculator](img/sample-jwcalculator.png)<br>JWCalculator | ![GLView3D](img/gl-view-3d.png)<br>GLView3D |
| ![Solitaire](img/sample-solitaire.png)<br>Solitaire | ![2048](img/sample-2048.png)<br>2048 | ![Minesweeper](img/sample-minesweeper.png)<br>Minesweeper | ![Alkkagi](img/sample-alkkagi.png)<br>Alkkagi |

## Documentation

The user guide is in every package: open `docs/index.html`, in English or Korean, from disk with no server. It covers getting started, every control, the C++ guide, the editor and the file formats.

## License

The **MIT License** (`LICENSE`): use JWGUIEngine in your own programs, commercial ones included, and ship apps made with it. The engine's source is not public. Parts written by others (Skia, SDL, FFmpeg, ICU, fonts, ...) keep their own licenses, listed in `THIRD_PARTY_NOTICES.txt`.

## Versions

| Version | Date | Highlights |
|---|---|---|
| [1.0.4](https://github.com/dokdeplus/JWGUIEngine-Package/releases/tag/v1.0.4) | 2026-12 | Linux on 64-bit Arm; video and music; a rich text editor; modules in their own processes and crash reports; an on-screen keyboard and game pads; responsive layout. New samples JWMediaPlayer, JWDocument, JWCalculator, JWCapture. Rebuild your app. |
| [1.0.3](https://github.com/dokdeplus/JWGUIEngine-Package/releases/tag/v1.0.3) | 2026-11-07 | Linux (x64) and macOS; the GL View and UI over a game; game pads; faster Korean text. Rebuild your app. |
| 1.0.2 | 2026-10-11 | Fixes from a review of the view core; new hooks for custom controls. |
| 1.0.1 | 2026-10-10 | The editor starts in English. |
| 1.0.0 | 2026-10-10 | First release. |

The full list of changes is on each [release](https://github.com/dokdeplus/JWGUIEngine-Package/releases).
