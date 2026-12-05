#include <stdint.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    if (CHAR_BIT != 8 || sizeof(uint32_t) != 4 || sizeof(float) != 4) {
        return 1;
    }

    printf("Host pointer size: %zu bytes\n", sizeof(void *));
    return 0;
}
