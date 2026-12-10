/* Build on the host with the production modem and frame CRC. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app/k10_aprs_modem.h"
#include "driver/k10_ble.h"

static int loopback(uint8_t *frame, size_t size, struct aprs_packet *packet)
{
    struct aprs_modulator tx;
    struct aprs_demodulator rx = {0};
    aprs_modulator_start(&tx, frame, size, 300);
    double phase = 0;
    unsigned accumulator = 0;
    int count = 0;
    for (unsigned word; (word = aprs_modulator_step(&tx));) {
        unsigned hz = word == 12389 ? 1200 : 2200;
        accumulator += 8000;
        while (accumulator >= 1200) {
            phase += 6.283185307179586 * hz / 8000;
            int sample = (int)(1400 * sin(phase));
            if (aprs_receive_sample(&rx, sample, packet))
                count++;
            accumulator -= 1200;
        }
    }
    return count;
}

int main(void)
{
    uint8_t f[38];
    struct aprs_packet pkt;
    assert(K10_BLE_Crc8408((const uint8_t *)"123456789", 9) == 0x906e);
    aprs_position_frame(f, "N0TEST", "3100.01N", "12100.02E");
    assert(!memcmp(f + 16, "!3100.01N/12100.02E[", 20));
    assert(loopback(f, sizeof(f), &pkt) == 1);
    assert(!strcmp(pkt.sender, "N0TEST"));
    assert(!strcmp(pkt.text, "!3100.01N/12100.02E["));
    f[13] |= 30; /* maximum SSID */
    uint16_t crc = K10_BLE_Crc8408(f, 36);
    f[36] = crc;
    f[37] = crc >> 8;
    assert(loopback(f, sizeof(f), &pkt) == 1);
    assert(!strcmp(pkt.sender, "N0TEST-15"));
    f[37] ^= 1;
    assert(loopback(f, sizeof(f), &pkt) == 0);
    uint8_t msg[96];
    unsigned len = aprs_message_frame(msg, "N0TEST", "TEST-15", "HELLO");
    assert(len == 34 && loopback(msg, len, &pkt) == 1);
    assert(!strcmp(pkt.text, ":TEST-15  :HELLO"));
    assert(!aprs_message_frame(msg, "N0TEST", "TOO-LONG-99", "HELLO"));
    puts("APRS position, FCS, Bell 202 waveform, SSID and corrupt-frame rejection passed");
}
