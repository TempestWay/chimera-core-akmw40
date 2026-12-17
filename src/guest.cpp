#include <cstdint>
#include <cstdio>
#include <cstring>
#include <emulibc.h>
#include <waterbox_settings.h>
#include <waterbox_slots.h>
#include <gl-bridge.h>
#include "host/game.h"
#include "host/menu.h"
#include "ak_syms.h"
#include "render/gl.h"
#include "render/renderer.h"

static constexpr int H = 576;
static int W = 1024;
static bool shadows;
// The game keeps its original clock. Higher presentation rates insert
// interpolated frames, with input sampled on the first tick of each group.
static int fps, frame_phase, ticks, tick, sample_start, sample_count;
static constexpr int clock_hz = 3579545, cycles = 59736;

static bool choice(const char *key, const char *value) {
    char buf[48];
    return wbx_setting_str(key, buf, sizeof buf) >= 0 && !strcmp(buf, value);
}

ECL_EXPORT int GetVsyncNumerator() { return fps ? fps : clock_hz; }
ECL_EXPORT int GetVsyncDenominator() { return fps ? 1 : cycles; }
static game::Game *session;
static gfx::Device *device;
static gfx::Texture *target;
static render::Renderer *renderer;
static std::vector<uint32_t> *pixels;
static bool gpu;
static uint64_t context;
static char message[512];

ECL_EXPORT void SetGpuBridge(uint64_t address) {
    gpu = chimera_gl_install(reinterpret_cast<chimera_gl_bridge_fn>(address));
}

static bool setup_video() {
    const char *missing = nullptr;
    if (!gpu || !gl::load(chimera_gl_lookup, &missing)) {
        snprintf(message, sizeof message, "OpenGL bridge required (%s)", missing ? missing : "enable GPU");
        return false;
    }
    std::string detail;
    device = gfx::make_gl_device(&detail);
    renderer = new render::Renderer;
    if (!device || !renderer->init(device, &detail)) {
        snprintf(message, sizeof message, "Renderer: %s", detail.c_str());
        return false;
    }
    const auto &rom = session->m.rom;
    if (rom.size() > sym::rom_tiles_numbers + 43 * 8)
        renderer->set_rom_font(&rom[sym::rom_oneBppCharacters], &rom[sym::rom_tiles_numbers]);
    target = device->texture(W, H, gfx::Format::RGBA8, gfx::kTarget | gfx::kSampled);
    context = chimera_gl_context_id();
    return target != nullptr;
}

static sms::Machine *machine;
static uint8_t buttons;
static bool pause_pressed;
static const char *error = "";

ECL_EXPORT const char *GetLoadError() { return error; }

ECL_EXPORT int Init() {
    char name[1024] = "rom";
    if (wbx_slot_count("cart") > 0 && !wbx_slot_name("cart", 0, name, sizeof name)) {
        error = "Invalid cartridge slot";
        return 0;
    }
    FILE *file = fopen(name, "rb");
    if (!file) {
        error = "Missing cartridge";
        return 0;
    }
    std::vector<uint8_t> data(128 * 1024);
    const auto n = fread(data.data(), 1, data.size(), file);
    const bool complete = n == data.size() && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    if (!complete) {
        error = "Expected a raw 128 KiB .sms file without a copier header";
        return 0;
    }
    char art_name[1024];
    if (!wbx_slot_name("art", 0, art_name, sizeof art_name)) {
        error = "Select alexkidd16.pack from AKMW40";
        return 0;
    }
    session = new game::Game;
    session->rewind_on = false;
    session->show_timer = false;
    session->engine = 0;
    std::string detail;
    auto *art = new render::ArtPack;
    if (!session->load(data, &detail) || !art->load(art_name, &detail)) {
        snprintf(message, sizeof message, "AKMW40: %s", detail.c_str());
        error = message;
        return 0;
    }
    session->options.art = choice("art", "original") ? nullptr : art;
    W = choice("widescreen","off") ? 768 : choice("widescreen","16x10") ? 922 :
        choice("widescreen","21x9") ? 1344 : choice("widescreen","32x9") ? 2048 : 1024;
    session->options.widescreen = W != 768;
    session->view_w = (W + 1) / 3;
    session->options.shadows = shadows = wbx_setting_bool("shadows", 1);
    session->options.hud = wbx_setting_bool("hud", 1);
    render::g_shake_on = wbx_setting_bool("deathScreenShake", 1);
    session->food = choice("food", "hamburger") ? 1 : 0;
    session->set_fm(choice("music", "fm"));
    fps = choice("frameRate","120") ? 120 : choice("frameRate","144") ? 144 :
          choice("frameRate","165") ? 165 : choice("frameRate","240") ? 240 : 0;
    machine = &session->m;
    pixels = new std::vector<uint32_t>(W * H);
    if (!setup_video()) {
        error = message;
        return 0;
    }
    machine->audio.reserve(4096);
    return 1;
}

ECL_EXPORT void SetButton(int32_t index, int32_t down) {
    if (index == 6) pause_pressed = down != 0;
    if (index < 0 || index >= 6) return;
    const unsigned bit = 1u << index;
    if (down) buttons |= bit;
    else buttons &= ~bit;
}

ECL_EXPORT void FrameAdvance(uint64_t) {
    if (!machine) return;
    if (tick == ticks) {
        tick = 0;
        ticks = 1;
        if (fps) {
            frame_phase += fps * cycles;
            ticks = frame_phase / clock_hz;
            frame_phase %= clock_hz;
        }
        machine->audio.clear();
        session->frame(buttons, 0, pause_pressed);
    }
    const int samples = int(machine->audio.size() / 2);
    sample_start = samples * tick / ticks;
    ++tick;
    sample_count = samples * tick / ticks - sample_start;
    if (!session->cur) return;
    if (context != chimera_gl_context_id() && !setup_video()) return;
    renderer->set_frame(*session->cur, machine->vdp.fb, &machine->vdp.rec);
    render::View view;
    view.aspect = float(W) / H;
    view.t = float(tick) / ticks;
    view.fx = shadows ? render::Fx3d::Diorama : render::Fx3d::Off;
    view.strength = 0.5f;
    if (session->options.art)
        view.scale = render::scene_scale(H, 4, session->options.art->scale());
    renderer->draw(target, view, uint32_t(machine->frame_count));
    const auto &hud = session->cur->hud;
    if (session->options.hud || hud.end_on || hud.count >= 0 || !hud.banner.empty())
        draw_hud(*renderer, W, H, hud);
    // The post-processing pass writes to the readback target.
    renderer->finish();
    if (device->read(target, *pixels))
        for (auto &p : *pixels)
            p = (p & 0xff00ff00u) | ((p >> 16) & 255) | ((p & 255) << 16);
}

ECL_EXPORT uint32_t *GetVideoBgra() { return pixels ? pixels->data() : nullptr; }
ECL_EXPORT int GetVideoWidth() { return W; }
ECL_EXPORT int GetVideoHeight() { return H; }
ECL_EXPORT int16_t *GetAudio() { return machine ? machine->audio.data() + 2 * sample_start : nullptr; }
ECL_EXPORT int GetAudioSampleCount() { return sample_count; }
ECL_EXPORT int GetMemoryDomainCount() { return machine ? 2 : 0; }
ECL_EXPORT const char *GetMemoryDomainName(int i) {
    return i == 0 ? "RAM" : i == 1 ? "VRAM" : nullptr;
}
ECL_EXPORT uint8_t *GetMemoryDomainPtr(int i) {
    if (!machine) return nullptr;
    return i == 0 ? machine->ram : i == 1 ? machine->vdp.vram : nullptr;
}
ECL_EXPORT int64_t GetMemoryDomainSize(int i) {
    return i == 0 ? sizeof machine->ram : i == 1 ? sizeof machine->vdp.vram : 0;
}
ECL_EXPORT int GetMemoryDomainWritable(int i) { return i == 0 || i == 1; }
