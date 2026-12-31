/*
 * Dropout concealment of the DMA packer (Normotone).
 *
 * What:       plays a 50 Hz kick body through the real pack_audio_half() with
 *             one late buffer, and compares the largest waveform step with the
 *             replay of the previous buffer that it replaces. Also checks that
 *             a stream without dropout is packed exactly as before, that a
 *             long dropout fades to silence, and that a full-scale restart
 *             never leaves the 24-bit range.
 * Accessors:  tools/dsp_test/Makefile gap target.
 * Affiliates: AudioCodecManager.c pack_hold(), pack_resume().
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t __attribute__((may_alias)) dma_word_t;
#define SAMPLE_S24_MAX 8388607
#define SAMPLE_S24_MIN (-8388608)
#define PACK_RAMP 32
static int16_t dma_buffer[AUDIO_DMA_FRAMES * 8] __attribute__((aligned(4)));
static int16_t dma_buffer2[AUDIO_DMA_FRAMES * 8] __attribute__((aligned(4)));
static sample_mx_t audioOutBuffer[2][AUDIO_DMA_FRAMES * 2];
static sample_mx_t audioOutBuffer2[2][AUDIO_DMA_FRAMES * 2];
static uint8_t ready_queue[2], ready_head, ready_count, pack_gap;
static uint32_t audioCodec_underrunCount;
static int32_t pack_last[2][2];
static void audioCodec_accountQueueState(void) {}
#include "gap_new.c"

#define BUFS 40
static int32_t out[BUFS][AUDIO_DMA_FRAMES];

static int32_t unpack(const int16_t *hw)
{
    return (int32_t)(((uint32_t)(uint16_t)hw[0] << 16) | (uint16_t)hw[1]) >> 8;
}

/* One DMA half: `ready` = 0 is a dropout. Returns the left channel. */
static void play(int n, int ready, const sample_mx_t *src)
{
    if (ready) {
        memcpy(audioOutBuffer[0], src, sizeof(audioOutBuffer[0]));
        memcpy(audioOutBuffer2[0], src, sizeof(audioOutBuffer2[0]));
        ready_queue[ready_head] = 0u;
        ready_count = 1u;
    }
    pack_audio_half((uint8_t)(n & 1));
    for (int i = 0; i < AUDIO_DMA_FRAMES; i++)
        out[n][i] = unpack(&dma_buffer[((n & 1) ? AUDIO_DMA_FRAMES * 4 : 0) + 4 * i]);
}

static void kick(sample_mx_t *buf, int n)
{
    for (int i = 0; i < AUDIO_DMA_FRAMES; i++)
        buf[2*i] = buf[2*i + 1] = (sample_mx_t)(5.0e6 *
            sin(2.0 * 3.14159265358979 * 50.0 * (n * AUDIO_DMA_FRAMES + i) / 44108.0));
}

static int32_t max_step(const int32_t *x, int n)
{
    int32_t m = 0;
    for (int i = 1; i < n; i++)
        if (abs(x[i] - x[i-1]) > m) m = abs(x[i] - x[i-1]);
    return m;
}

int main(void)
{
    sample_mx_t buf[AUDIO_DMA_FRAMES * 2];
    static int32_t replay[BUFS][AUDIO_DMA_FRAMES];
    int32_t clean, worst_hold = 0, worst_replay = 0;
    int fail = 0;

    for (int n = 0; n < BUFS; n++) {            /* no dropout: untouched */
        kick(buf, n);
        play(n, 1, buf);
        for (int i = 0; i < AUDIO_DMA_FRAMES; i++)
            fail |= out[n][i] != buf[2*i];
    }
    clean = max_step(out[0], BUFS * AUDIO_DMA_FRAMES);
    for (int gap = 1; gap < BUFS - 1; gap++) {  /* one late buffer, any phase */
        int32_t s;
        for (int n = 0, r = 0; n < BUFS; n++) {
            if (n != gap) { kick(buf, r++); }
            play(n, n != gap, buf);
            for (int i = 0; i < AUDIO_DMA_FRAMES; i++) replay[n][i] = buf[2*i];
        }
        s = max_step(out[0], BUFS * AUDIO_DMA_FRAMES);
        if (s > worst_hold) worst_hold = s;
        s = max_step(replay[0], BUFS * AUDIO_DMA_FRAMES);
        if (s > worst_replay) worst_replay = s;
        memset(pack_last, 0, sizeof(pack_last));
    }
    printf("largest step: clean %d, replay %d, hold %d\n", clean, worst_replay, worst_hold);
    fail |= worst_hold > 2 * clean;

    for (int i = 0; i < 2 * AUDIO_DMA_FRAMES; i++) buf[i] = 20000000;
    play(0, 1, buf);
    for (int k = 0; k < 400; k++) play(1, 0, buf);
    printf("after 400 dropouts: %d\n", out[1][AUDIO_DMA_FRAMES - 1]);
    fail |= abs(out[1][AUDIO_DMA_FRAMES - 1]) > 1024;
    play(0, 1, buf);                             /* restart at +full scale */
    play(1, 0, buf);
    for (int i = 0; i < 2 * AUDIO_DMA_FRAMES; i++) buf[i] = -20000000;
    play(0, 1, buf);
    for (int i = 1; i < AUDIO_DMA_FRAMES; i++) fail |= out[0][i] > out[0][i-1];
    printf("%s\n", fail ? "FAIL" : "ok");
    return fail;
}
