#include "sms/sms.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

static void step(sms::Machine& m, uint8_t buttons) {
    auto frame = m.frame_count;
    m.pad[0] = buttons;
    m.audio.clear();
    m.run_frame();
    assert(m.frame_count == frame + 1);
    assert(m.ram[0] == uint8_t(~buttons));
    assert(!m.audio.empty());
}

int main() {
    // IN A,($DC) / LD ($C000),A / JP $0000. No game code or data.
    std::vector<uint8_t> image(0x8000);
    const uint8_t loop[] = {0xdb, 0xdc, 0x32, 0, 0xc0, 0xc3, 0, 0};
    std::copy(std::begin(loop), std::end(loop), image.begin());
    sms::Machine m{};
    assert(m.load_rom(image, nullptr));
    m.reset();
    m.run_cpu = sms::run_interpreter;
    step(m, 0);
    m.psg.write(0x85);
    m.psg.write(0x10);
    m.psg.write(0x90);
    const auto checkpoint = m;
    for (unsigned i = 0; i < 64; ++i) step(m, i);
    const auto expected = m;
    m = checkpoint;
    for (unsigned i = 0; i < 64; ++i) step(m, i);
    assert(m.z.cyc == expected.z.cyc && m.z.pc == expected.z.pc);
    assert(std::equal(std::begin(m.ram), std::end(m.ram), expected.ram));
    assert(m.audio == expected.audio);
    std::puts("PASS: 64 input masks replayed from an in-memory checkpoint");
}
