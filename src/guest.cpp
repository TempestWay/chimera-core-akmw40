#include <cstdint>
#include <cstdio>
#include <cstring>
#include <emulibc.h>
#include <waterbox_slots.h>
#include <gl-bridge.h>
#include "host/game.h"
#include "render/gl.h"
#include "render/renderer.h"

static constexpr int W = 1024, H = 576;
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
    session->engine = 0;
    std::string detail;
    auto *art = new render::ArtPack;
    if (!session->load(data, &detail) || !art->load(art_name, &detail)) {
        snprintf(message, sizeof message, "AKMW40: %s", detail.c_str());
        error = message;
        return 0;
    }
    session->options.art = art;
    session->options.widescreen = true;
    session->view_w = 341;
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
    machine->audio.clear();
    session->frame(buttons, 0, pause_pressed);
    if (!session->cur) return;
    if (context != chimera_gl_context_id() && !setup_video()) return;
    renderer->set_frame(*session->cur, machine->vdp.fb);
    render::View view;
    view.aspect = float(W) / H;
    view.scale = render::scene_scale(H, 4, session->options.art->scale());
    renderer->draw(target, view, uint32_t(machine->frame_count));
    // The post-processing pass writes to the readback target.
    renderer->finish();
    if (device->read(target, *pixels))
        for (auto &p : *pixels)
            p = (p & 0xff00ff00u) | ((p >> 16) & 255) | ((p & 255) << 16);
}

ECL_EXPORT uint32_t *GetVideoBgra() { return pixels ? pixels->data() : nullptr; }
ECL_EXPORT int GetVideoWidth() { return W; }
ECL_EXPORT int GetVideoHeight() { return H; }
ECL_EXPORT int16_t *GetAudio() { return machine ? machine->audio.data() : nullptr; }
ECL_EXPORT int GetAudioSampleCount() { return machine ? machine->audio.size() / 2 : 0; }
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
