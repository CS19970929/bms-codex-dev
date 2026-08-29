#include <stdint.h>
#include <stdio.h>

static uint32_t mix_u32(uint32_t value)
{
    value ^= value >> 16U;
    value *= UINT32_C(0x7FEB352D);
    value ^= value >> 15U;
    value *= UINT32_C(0x846CA68B);
    value ^= value >> 16U;
    return value;
}

int main(void)
{
    static const uint32_t vectors[] = {
        UINT32_C(0),
        UINT32_C(1),
        UINT32_C(0x12345678),
        UINT32_C(0xFFFFFFFF)
    };
    uint32_t checksum = UINT32_C(0);
    size_t index;

    for (index = 0U; index < (sizeof(vectors) / sizeof(vectors[0])); ++index)
    {
        checksum ^= mix_u32(vectors[index]);
    }

    (void)printf("quality-smoke:%08lX\n", (unsigned long)checksum);
    return 0;
}
