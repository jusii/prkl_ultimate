/*
 * Host side test for the MultiCore check of the patch loaders.
 *
 *   make -C target/pc/linux/multicoreguard test
 *
 * The real software/application/update_u2p/multicore_guard.h is compiled here,
 * so what runs is the code of the loaders. The flash is an image in memory;
 * its read function notes every byte that is asked for.
 */
#include <stdio.h>
#include <string.h>
#include <vector>
#include "multicore_guard.h"

#define FLASH_SIZE 0x1000000 // 16 MB, as on the machine

static int failures;

struct TestFlash {
    std::vector<uint8_t> image;
    uint32_t app_address;
    uint32_t app_area;
    uint32_t app_bytes_read;
    uint32_t highest_read;      // one past the last byte read
    bool read_elsewhere;        // outside the record and the application's area

    TestFlash(uint32_t address, uint32_t area) : image(FLASH_SIZE, 0xFF), app_address(address), app_area(area),
            app_bytes_read(0), highest_read(0), read_elsewhere(false) { }
};

static void test_read(void *context, uint32_t address, uint32_t length, uint8_t *buffer)
{
    TestFlash *flash = (TestFlash *)context;
    uint32_t record = flash->app_address - MULTICORE_GUARD_BELOW;
    uint64_t end = (uint64_t)address + length;

    bool in_record = (address >= record) && (end <= record + MULTICORE_GUARD_SIZE);
    bool in_app = (address >= flash->app_address) && (end <= (uint64_t)flash->app_address + flash->app_area);
    if (!in_record && !in_app) {
        flash->read_elsewhere = true;
    }
    if (in_app) {
        flash->app_bytes_read += length;
    }
    if (end > flash->highest_read) {
        flash->highest_read = (uint32_t)end;
    }
    for (uint32_t i = 0; i < length; i++) {
        buffer[i] = ((uint64_t)address + i < FLASH_SIZE) ? flash->image[address + i] : 0xEE;
    }
}

// Written apart from the code under test: one bit at a time.
static uint32_t reference_crc32(const uint8_t *data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : (crc >> 1);
        }
    }
    return ~crc;
}

static void put_word(TestFlash &flash, uint32_t address, uint32_t value)
{
    for (int i = 0; i < 4; i++) {
        flash.image[address + i] = (uint8_t)(value >> (8 * i));
    }
}

static void put_record(TestFlash &flash, uint32_t magic, uint32_t length, uint32_t crc, uint32_t check)
{
    uint32_t record = flash.app_address - MULTICORE_GUARD_BELOW;
    put_word(flash, record + 0, magic);
    put_word(flash, record + 4, length);
    put_word(flash, record + 8, crc);
    put_word(flash, record + 12, check);
}

// An application as the flash holds it: the header { load, length, run }, then data.
static uint32_t put_application(TestFlash &flash, uint32_t length, uint8_t seed)
{
    uint32_t at = flash.app_address;
    put_word(flash, at + 0, 0x30000);
    put_word(flash, at + 4, length - 12);
    put_word(flash, at + 8, 0x30000);
    uint32_t value = seed;
    for (uint32_t i = 12; i < length; i++) {
        value = value * 1103515245 + 12345;
        flash.image[at + i] = (uint8_t)(value >> 16);
    }
    return reference_crc32(&flash.image[at], length);
}

enum { HOST_APP = 0x4B2A4 }; // an application of 307,876 bytes

struct Case {
    const char *name;
    bool expect_multicore;
    uint32_t expect_app_bytes;
    void (*build)(TestFlash &flash);
};

static void no_record(TestFlash &flash)
{
    put_application(flash, HOST_APP, 1);
}

static void host_installed(TestFlash &flash)
{
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, HOST_APP, crc, ~(MULTICORE_GUARD_MAGIC ^ HOST_APP ^ crc));
}

static void vendor_reinstalled(TestFlash &flash)
{
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, HOST_APP, crc, ~(MULTICORE_GUARD_MAGIC ^ HOST_APP ^ crc));
    put_application(flash, 0x140000, 2); // another application over the host's
}

static void one_byte_changed(TestFlash &flash)
{
    host_installed(flash);
    flash.image[flash.app_address + HOST_APP - 1] ^= 0x01;
}

static void bad_check_word(TestFlash &flash)
{
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, HOST_APP, crc, ~(MULTICORE_GUARD_MAGIC ^ HOST_APP ^ crc) ^ 0x100);
}

static void check_not_inverted(TestFlash &flash)
{
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, HOST_APP, crc, MULTICORE_GUARD_MAGIC ^ HOST_APP ^ crc);
}

static void bad_magic(TestFlash &flash)
{
    uint32_t magic = 0x54525847; // the four letters the other way round
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, magic, HOST_APP, crc, ~(magic ^ HOST_APP ^ crc));
}

static void length_zero(TestFlash &flash)
{
    put_application(flash, HOST_APP, 1);
    uint32_t crc = 0; // the CRC-32 of nothing
    put_record(flash, MULTICORE_GUARD_MAGIC, 0, crc, ~(MULTICORE_GUARD_MAGIC ^ 0 ^ crc));
}

static void length_huge(TestFlash &flash)
{
    uint32_t crc = put_application(flash, HOST_APP, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, 0xFFFFFFF0, crc, ~(MULTICORE_GUARD_MAGIC ^ 0xFFFFFFF0 ^ crc));
}

static void length_past_end(TestFlash &flash)
{
    uint32_t length = flash.app_area + 4;
    uint32_t crc = reference_crc32(&flash.image[flash.app_address], length);
    put_record(flash, MULTICORE_GUARD_MAGIC, length, crc, ~(MULTICORE_GUARD_MAGIC ^ length ^ crc));
}

static void length_whole_area(TestFlash &flash)
{
    uint32_t length = flash.app_area;
    uint32_t crc = put_application(flash, length, 3);
    put_record(flash, MULTICORE_GUARD_MAGIC, length, crc, ~(MULTICORE_GUARD_MAGIC ^ length ^ crc));
}

static void length_whole_area_changed(TestFlash &flash)
{
    length_whole_area(flash);
    flash.image[flash.app_address + flash.app_area - 1] ^= 0x80;
}

static void header_only(TestFlash &flash)
{
    uint32_t crc = put_application(flash, 12, 1);
    put_record(flash, MULTICORE_GUARD_MAGIC, 12, crc, ~(MULTICORE_GUARD_MAGIC ^ 12 ^ crc));
}

// The record and the host at the addresses of the other FPGA
static void other_layout(TestFlash &flash)
{
    uint32_t mine = flash.app_address;
    flash.app_address = (mine == 0x220000) ? 0x3C0000 : 0x220000;
    host_installed(flash);
    flash.app_address = mine;
}

static const Case cases[] = {
    { "no record (erased)",                      false, 0,        no_record },
    { "valid record, CRC matches",               true,  HOST_APP, host_installed },
    { "valid record, other application",         false, HOST_APP, vendor_reinstalled },
    { "valid record, last byte differs",         false, HOST_APP, one_byte_changed },
    { "check word one bit wrong",                false, 0,        bad_check_word },
    { "check word not inverted",                 false, 0,        check_not_inverted },
    { "magic bytes reversed",                    false, 0,        bad_magic },
    { "length zero",                             false, 0,        length_zero },
    { "length 0xFFFFFFF0",                       false, 0,        length_huge },
    { "length 4 past the end of the area",       false, 0,        length_past_end },
    { "length ends at the end of the area",      true,  0xFFFFFFFF, length_whole_area },
    { "the same, last byte differs",             false, 0xFFFFFFFF, length_whole_area_changed },
    { "length 12 (header only), CRC matches",    true,  12,       header_only },
    { "record and host at the other FPGA's place", false, 0,      other_layout },
};

static void run_layout(uint8_t fpga_type, const char *fpga_name)
{
    uint32_t address, area;
    if (!application_flash_area(fpga_type, &address, &area)) {
        printf("  FAIL  no application area for FPGA type %d\n", fpga_type);
        failures++;
        return;
    }
    printf("\n%s: application 0x%06X, area 0x%06X (to 0x%06X), record 0x%06X\n", fpga_name, address, area,
            address + area, address - MULTICORE_GUARD_BELOW);
    printf("  %-44s %-9s %-9s %10s %9s  %s\n", "flash image", "expected", "result", "app bytes", "read to", "");

    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const Case &c = cases[i];
        TestFlash flash(address, area);
        c.build(flash);
        bool multicore = multicore_host_in_flash(address, area, test_read, &flash);

        uint32_t expect_bytes = (c.expect_app_bytes == 0xFFFFFFFF) ? area : c.expect_app_bytes;
        bool pass = (multicore == c.expect_multicore) && !flash.read_elsewhere && (flash.app_bytes_read == expect_bytes);
        if (!pass) {
            failures++;
        }
        printf("  %-44s %-9s %-9s %10u  0x%06X  %s%s\n", c.name, c.expect_multicore ? "refuse" : "proceed",
                multicore ? "refuse" : "proceed", flash.app_bytes_read, flash.highest_read, pass ? "ok" : "FAIL",
                flash.read_elsewhere ? " (read outside the record and the area)" : "");
    }
}

static void expect(bool condition, const char *what)
{
    printf("  %-66s %s\n", what, condition ? "ok" : "FAIL");
    if (!condition) {
        failures++;
    }
}

int main()
{
    uint32_t address = 0, area = 0;

    printf("MultiCore check of the patch loaders\n\n");
    expect(~multicore_crc32_update(0xFFFFFFFF, (const uint8_t *)"123456789", 9) == 0xCBF43926,
            "CRC-32 of \"123456789\" is 0xCBF43926");
    expect(application_flash_area(2, &address, &area) && (address == 0x220000) && (address + area == 0x400000),
            "XC7A50T: application at 0x220000, area ends at 0x400000");
    expect(application_flash_area(3, &address, &area) && (address == 0x3C0000) && (address + area == 0x580000),
            "XC7A100T: application at 0x3C0000, area ends at 0x580000");
    expect(!application_flash_area(0, &address, &area) && !application_flash_area(1, &address, &area)
            && !application_flash_area(4, &address, &area), "other FPGA types: no area, so no check and no read");

    run_layout(2, "XC7A50T");
    run_layout(3, "XC7A100T");

    printf("\n%s\n", failures ? "FAILED" : "All passed.");
    return failures ? 1 : 0;
}
