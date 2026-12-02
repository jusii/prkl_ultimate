/*
 * multicore_guard.h
 *
 * Tells whether the application in the SPI flash is the MultiCore boot host
 * (Jondalar/TRX64U-MultiCore, spec T271, D9 and D17). The patches do nothing
 * on such a machine: there a patch is started by the host, from a .txp.
 *
 * The host keeps a record of four little-endian words 0x1000 below the
 * application: { magic, length, crc, check }. A vendor update leaves that
 * record in place, so the record alone does not say the host is installed:
 * the application must also still have the CRC the record names.
 *
 * Plain functions over a read callback, so the same code runs in both loaders
 * and in the test on the build host. Nothing here writes.
 */
#ifndef MULTICORE_GUARD_H
#define MULTICORE_GUARD_H

#include <stdint.h>

#define MULTICORE_GUARD_MAGIC  0x47585254 // the flash holds 54 52 58 47
#define MULTICORE_GUARD_BELOW  0x1000     // the record's distance below the application
#define MULTICORE_GUARD_SIZE   16

// Reads 'length' bytes at flash address 'address' into 'buffer'.
typedef void (*flash_read_t)(void *context, uint32_t address, uint32_t length, uint8_t *buffer);

// Where the application lives in flash depends on the FPGA: the bitstream of
// the XC7A100T is larger, so its application starts higher. The sizes are the
// FLASH_ID_APPL entries of the tables in w25q_flash.cc.
static inline bool application_flash_area(uint8_t fpga_type, uint32_t *address, uint32_t *size)
{
    switch (fpga_type) {
    case 2: // XC7A50T
        *address = 0x220000;
        *size    = 0x1E0000;
        return true;
    case 3: // XC7A100T
        *address = 0x3C0000;
        *size    = 0x1C0000;
        return true;
    }
    return false;
}

// The CRC-32 of zlib (reflected 0xEDB88320), four bits at a time. Start with
// 0xFFFFFFFF and invert the result.
static inline uint32_t multicore_crc32_update(uint32_t crc, const uint8_t *data, uint32_t length)
{
    static const uint32_t table[16] = {
        0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
        0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C
    };
    while (length--) {
        crc ^= *(data++);
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return crc;
}

static inline uint32_t multicore_word(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// True only when the record is valid and the application in flash is the one
// it describes. Reads the record, and the application only behind a valid
// record with a length that fits the application's area.
static inline bool multicore_host_in_flash(uint32_t app_address, uint32_t app_area_size, flash_read_t read, void *context)
{
    uint8_t buffer[256];

    read(context, app_address - MULTICORE_GUARD_BELOW, MULTICORE_GUARD_SIZE, buffer);
    uint32_t magic  = multicore_word(buffer + 0);
    uint32_t length = multicore_word(buffer + 4);
    uint32_t crc    = multicore_word(buffer + 8);
    uint32_t check  = multicore_word(buffer + 12);

    if (magic != MULTICORE_GUARD_MAGIC) {
        return false;
    }
    if (check != ~(magic ^ length ^ crc)) {
        return false;
    }
    if ((length == 0) || (length > app_area_size)) {
        return false;
    }

    uint32_t found = 0xFFFFFFFF;
    uint32_t address = app_address;
    while (length) {
        uint32_t now = (length > sizeof(buffer)) ? sizeof(buffer) : length;
        read(context, address, now, buffer);
        found = multicore_crc32_update(found, buffer, now);
        address += now;
        length -= now;
    }
    return ~found == crc;
}

#endif
