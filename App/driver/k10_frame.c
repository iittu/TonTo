#include "driver/k10_ble.h"

/* The BLE module (PhyPlus) only forwards MCU data framed like stock does
 * (0x801aaf0): AB CD len16 payload crc16 DC BA, CRC-16 poly 0x8408 (reflected,
 * init 0xFFFF, inverted) over the payload. Unframed bytes are dropped. */
uint16_t K10_BLE_Crc8408(const uint8_t *p, uint16_t n)
{
    uint16_t c = 0xFFFF;
    while (n--) {
        c ^= *p++;
        for (uint8_t i = 0; i < 8; i++)
            c = (c & 1) ? (uint16_t)((c >> 1) ^ 0x8408) : (uint16_t)(c >> 1);
    }
    return (uint16_t)~c;
}
