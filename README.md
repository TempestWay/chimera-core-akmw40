# chimera-core-akmw40
Experimental [Chimera](https://github.com/ToolAssisted-run/chimera) core using the SMS hardware and Z80 interpreter from [AKMW40](https://github.com/mr-finster/akmw40). No ROM or game artwork is included.

## First build

Download the `akmw40-x86_64` artifact from the [tested workflow run](https://github.com/TempestWay/chimera-core-akmw40/actions/runs/49675382622) while it is retained. Extract `akmw40.chimeraCore` into Chimera's `cores` folder. Create a project with AKMW40 and select your own raw 128 KiB, headerless `.sms` file. The intended test cartridge is the USA/Europe Rev 1 release. The loader checks size only.

Use the arrow keys, Z and X for buttons 1 and 2, and Enter for Pause. The core exposes RAM and VRAM, 256 × 192 video and 48 kHz stereo PSG output.

This milestone runs the interpreter in miniBox. The recompiled game path, enhanced art, widescreen, FM and Miracle Run are outside this build. Commercial gameplay has yet to be tested.

## Verification

The [guest workflow](.github/workflows/core.yml) pins both upstream revisions and builds an x86-64 guest. A synthetic Z80 loop reads the controller port into RAM. The miniBox host saves state, tests 64 input masks, restores state and repeats the checks, including audio sample counts. The native test runs separately. Neither requires a commercial ROM.

Chimera for Windows x86-64 at `414da0c9` ran the synthetic cartridge for 120 frames. Right and button 1 produced the expected active-low port byte `0xE7`. This checks input delivery, not gameplay accuracy.
