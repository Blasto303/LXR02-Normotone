/*
 * Output limiter (Normotone).
 *
 * What:       feeds low and high tones and noise from -20 to +12 dBFS to the
 *             real mixer_outputLimiter() and checks the ceiling, the return to
 *             unity gain, and that the gain never adds a step to a tone.
 *             With an argument, runs one named case (ARM instruction count).
 * Accessors:  tools/dsp_test/Makefile limiter and armcost-limiter targets.
 * Affiliates: mixer.c mixer_outputLimiter().
 */
#define MIXER_LIM_FS       8388352.0f
#define MIXER_LIM_TRIM     0.59566214f
#define MIXER_LIM_CEIL     (0.95f * MIXER_LIM_FS)
#define MIXER_LIM_RELEASE  0.99097f
static uint32_t mixer_clipCount;
#include "limiter.c"

static sample_mx_t buf[64];

static void tone(float hz, float amp, uint32_t block)
{
    for (uint32_t i = 0; i < 32; i++) {
        const float x = amp * MIXER_LIM_FS *
            (float)sin(2.0 * M_PI * hz * (double)(block * 32u + i) / 44108.0);
        buf[2 * i] = (sample_mx_t)x;
        buf[2 * i + 1] = (sample_mx_t)(0.7f * x);
    }
}

int main(int argc, char **argv)
{
    static const float hz[] = { 45.0f, 60.0f, 110.0f, 1000.0f, 9000.0f };
    static const float amp[] = { 0.1f, 0.9f, 1.3f, 1.6f, 2.2f, 4.0f };
    int fail = 0;

    if (argc > 1) {                 /* cost: silent, quiet, release, attack */
        const char c = argv[1][0];
        float g = (c == 'r') ? 0.5f : 1.0f;

        if (c == 'a') {             /* worst: full ramp, all over */
            for (int i = 0; i < 64; i++)
                buf[i] = (sample_mx_t)((1.9f + 0.005f * (float)i) * MIXER_LIM_FS);
        } else if (c != 's') {
            tone(60.0f, 0.3f, 7u);
        }
        if (argc < 3)
            mixer_outputLimiter(buf, &g);
        return 0;
    }
    for (unsigned h = 0; h < 5; h++)
        for (unsigned a = 0; a < 6; a++) {
            float g = 1.0f, prev = 0.0f, step = 0.0f, peak = 0.0f;
            const float natural = amp[a] * MIXER_LIM_TRIM * 2.0f *
                sinf((float)M_PI * hz[h] / 44108.0f);

            for (uint32_t b = 0; b < 700; b++) {
                tone(hz[h], amp[a], b);
                mixer_outputLimiter(buf, &g);
                for (int i = 0; i < 32; i++) {
                    const float y = (float)buf[2 * i] / MIXER_LIM_FS;

                    step = fmaxf(step, fabsf(y - prev));
                    peak = fmaxf(peak, fabsf(y));
                    prev = y;
                }
            }
            if (peak > 0.9501f || step > 1.02f * natural) {
                printf("%.0f Hz x%.1f: peak %.4f, step x%.3f\n",
                       hz[h], amp[a], peak, step / natural);
                fail = 1;
            }
            if (amp[a] < 1.3f && g != 1.0f)
                fail = 1;
            for (uint32_t b = 0; b < 1400; b++) {
                tone(hz[h], 0.1f, b);
                mixer_outputLimiter(buf, &g);
            }
            if (g != 1.0f)
                fail = 1;
        }
    srand(1);
    {
        float g = 1.0f;

        for (int b = 0; b < 20000; b++) {
            for (int i = 0; i < 64; i++)
                buf[i] = (sample_mx_t)(((float)rand() / (float)RAND_MAX - 0.5f) *
                                       (float)(b % 17) * MIXER_LIM_FS);
            mixer_outputLimiter(buf, &g);
            for (int i = 0; i < 64; i++)
                if (fabsf((float)buf[i]) > 0.9501f * MIXER_LIM_FS)
                    fail = 1;
        }
    }
    puts(fail ? "FAIL" : "ok");
    return fail;
}

#ifdef QEMU_START
/* Linux user-mode entry for qemu-arm: main(argc, argv), then exit(0). */
__attribute__((naked, used)) void _start(void)
{
    __asm volatile("ldr r0, [sp]\n add r1, sp, #4\n bl main\n"
                   "movs r0, #0\n movs r7, #1\n svc 0\n");
}
#endif
