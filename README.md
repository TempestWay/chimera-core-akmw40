# AKMW40 for Chimera

Experimental **Games** integration of [AKMW40](https://github.com/mr-finster/akmw40) for [Chimera](https://github.com/ToolAssisted-run/chimera). Version 0.2 runs the recompiled Rev 1 game through `game::Game` and draws the remastered scene with AKMW40's OpenGL renderer. The old 0.1 SMS interpreter prototype has a different project format.

## Start a new project

1. Download the `akmw40-x86_64` artifact from a successful [miniBox workflow](https://github.com/TempestWay/chimera-core-akmw40/actions/workflows/core.yml). Extract `akmw40.chimeraCore` into Chimera's `cores` directory. Keep 0.1 separately for existing movies.
2. In a new project choose **Games → AKMW40**. Use a build of Chimera with the OpenGL bridge and a compatible GPU.
3. For **Alex Kidd Rev 1**, select your own headerless 128 KiB `.sms` file (SHA-1 `6d052e0cca3f2712434efd856f733c03011be41c`).
4. For **40 Year art**, select the `alexkidd16.pack` generated locally by AKMW40 v1.2.1. Keep both files available when reopening the project. Never upload them to the repository.

Arrow keys move, Z and X are buttons 1 and 2, and Enter is Pause. Use a game button at the title screen. This integration targets Classic mode, 1024 × 576 output, stereo PSG audio and RAM/VRAM inspection. The standalone app's launcher, mode selector, FM controls and settings menus are outside the scope of this build. GPU output may vary across drivers. Verify replay before relying on a movie for TAS.

## Build and test

The workflow pins the upstream game and miniBox revisions. It uses the upstream code generator in an ephemeral checkout, builds the guest and uploads only the core archive. The native frame workflow and the historical sandbox test exercise the interpreter prototype. They do not validate the remastered renderer.

For local testing with your own files, run the following commands with Chimera's command-line runner in your path.

```sh
chimera-run --new-project test.chimeraProject akmw40.chimeraCore --file cart=game.sms --file art=alexkidd16.pack
chimera-run --project test.chimeraProject akmw40.chimeraCore --files . --gpu --frames 180 --record test.txt --screenshot 179=title.tga
```
