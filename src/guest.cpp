#include <cstdint>
#include <cstdio>
#include <cstring>
#include <emulibc.h>
#include <waterbox_slots.h>
#include "sms/sms.h"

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
    machine = new sms::Machine{};
    if (!machine->load_rom(data, nullptr)) {
        error = "Invalid cartridge size";
        return 0;
    }
    machine->reset();
    machine->run_cpu = sms::run_interpreter;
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
    machine->pad[0] = buttons;
    machine->pause = pause_pressed;
    machine->audio.clear();
    machine->run_frame();
}

ECL_EXPORT uint32_t *GetVideoBgra() { return machine ? machine->vdp.fb : nullptr; }
ECL_EXPORT int GetVideoWidth() { return sms::kWidth; }
ECL_EXPORT int GetVideoHeight() { return sms::kHeight; }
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
