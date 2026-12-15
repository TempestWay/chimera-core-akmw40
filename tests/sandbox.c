#include "minibox.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static mb_return result;
static mb_host *host;
static void check(void) {
    if (*result.error_message) {
        fprintf(stderr, "%s\n", result.error_message);
        exit(1);
    }
}
static intptr_t read_stream(uintptr_t stream, uint8_t *out, uintptr_t n) {
    return fread(out, 1, n, (FILE *)stream);
}
static int32_t write_stream(uintptr_t stream, const uint8_t *in, uintptr_t n) {
    return fwrite(in, 1, n, (FILE *)stream) == n ? 0 : -1;
}
static void mount_data(const char *name, const void *bytes, size_t size) {
    FILE *f = tmpfile();
    assert(f && fwrite(bytes, 1, size, f) == size);
    rewind(f);
    wbx_mount_file(host, name, read_stream, (uintptr_t)f, false, &result);
    check();
    fclose(f);
}
static uintptr_t symbol(const char *name) {
    wbx_get_proc_addr(host, name, &result);
    check();
    assert(result.data);
    return (uintptr_t)result.data;
}
int main(void) {
    mb_memory_layout_template layout = {32<<20,4<<20,4<<20,4<<20,32<<20};
    FILE *guest = fopen("build/core.wbx", "rb");
    assert(guest);
    wbx_create_host(&layout, "core.wbx", read_stream, (uintptr_t)guest, &result);
    check();
    host = (mb_host *)result.data;
    fclose(guest);
    static const uint8_t cart[131072] = {0xdb,0xdc,0x32,0,0xc0,0xc3,0,0};
    const char slots[] = "{\"cart\":[\"test.sms\"]}";
    mount_data("slots", slots, sizeof slots - 1);
    mount_data("test.sms", cart, sizeof cart);
    wbx_activate_host(host, &result); check();
    typedef int (MB_GUEST_ABI *query)(void);
    typedef void (MB_GUEST_ABI *set)(int,int);
    typedef void (MB_GUEST_ABI *frame)(uint64_t);
    typedef uint8_t *(MB_GUEST_ABI *memory)(int);
    typedef void *(MB_GUEST_ABI *buffer)(void);
    query init = (query)symbol("Init"), count = (query)symbol("GetAudioSampleCount");
    set button = (set)symbol("SetButton");
    frame step = (frame)symbol("FrameAdvance");
    memory domain = (memory)symbol("GetMemoryDomainPtr");
    buffer video = (buffer)symbol("GetVideoBgra"), audio = (buffer)symbol("GetAudio");
    assert(init() == 1);
    wbx_deactivate_host(host, &result); check();
    wbx_seal(host, &result); check();
    wbx_activate_host(host, &result); check();
    step(0);
    assert(domain(0)[0] == 255);
    FILE *state = tmpfile();
    assert(state);
    wbx_save_state(host, write_stream, (uintptr_t)state, &result); check();
    int samples[64];
    for (int pass = 0; pass < 2; ++pass) {
        if (pass) {
            rewind(state);
            wbx_load_state(host, read_stream, (uintptr_t)state, &result); check();
            assert(domain(0)[0] == 255);
        }
        for (int mask = 0; mask < 64; ++mask) {
            for (int i = 0; i < 6; ++i) button(i, (mask >> i) & 1);
            step(0);
            assert(domain(0)[0] == (255 ^ mask));
            assert(video() && audio() && count() > 0 && count() <= 2048);
            if (!pass) samples[mask] = count();
            else assert(samples[mask] == count());
        }
    }
    fclose(state);
    wbx_deactivate_host(host, &result); check();
    wbx_destroy_host(host, &result); check();
    puts("miniBox passed: slots, inputs, RAM, audio counts and state replay");
}
