/*
 * prog_flash.cc
 *
 *  Created on: May 19, 2016
 *      Author: gideon
 */

#include "prog_flash.h"
#include <string.h>
#include <stdio.h>
#include "screen.h"
#include "dump_hex.h"
#include <stdarg.h>
#include "small_printf.h"

// Progress output goes either to a whole screen (the updaters) or to a
// window (the patch loaders).
struct FlashOut {
    Screen *screen;
    Window *window;
};

static int out_print(const FlashOut& out, const char *fmt, ...)
{
    va_list ap;
    int ret = -1;

    va_start(ap, fmt);
    if (out.window) {
        ret = _my_vprintf(Window :: _put, (void **)out.window, fmt, ap);
    } else if (out.screen) {
        ret = _my_vprintf(Screen :: _put, (void **)out.screen, fmt, ap);
    }
    va_end(ap);
    return ret;
}

static bool flash_buffer_at(Flash *flash, const FlashOut& out, int address, bool header, void *buffer, void *buf_end, const char *version, const char *descr);

static bool my_memcmp(const FlashOut& out, void *a, void *b, int len)
{
    uint32_t *pula = (uint32_t *)a;
    uint32_t *pulb = (uint32_t *)b;
    len >>= 2;
    while(len--) {
        if(*pula != *pulb) {
            out_print(out, "ERR: %p: %8x, %p %8x.\n", pula, *pula, pulb, *pulb);
            return false;
        }
        pula++;
        pulb++;
    }
    return true;
}

bool flash_buffer(Flash *flash, Screen *screen, int id, void *buffer, void *buf_end, const char *version, const char *descr)
{
	t_flash_address image_address;
	flash->get_image_addresses(id, &image_address);
	int address = image_address.start;
	return flash_buffer_at(flash, screen, address, image_address.has_header, buffer, buf_end, version, descr);
}

bool flash_buffer_length(Flash *flash, Screen *screen, int address, bool header, void *buffer, uint32_t length, const char *version, const char *descr)
{
    char *buf_end = (char *)buffer;
    buf_end += length;
    return flash_buffer_at(flash, screen, address, header, buffer, buf_end, version, descr);
}

bool flash_buffer_at(Flash *flash, Screen *screen, int address, bool header, void *buffer, void *buf_end, const char *version, const char *descr)
{
    FlashOut out = { screen, NULL };
    return flash_buffer_at(flash, out, address, header, buffer, buf_end, version, descr);
}

bool flash_buffer(Flash *flash, Window *window, int id, void *buffer, void *buf_end, const char *version, const char *descr)
{
	t_flash_address image_address;
	flash->get_image_addresses(id, &image_address);
	int address = image_address.start;
	return flash_buffer_at(flash, window, address, image_address.has_header, buffer, buf_end, version, descr);
}

bool flash_buffer_length(Flash *flash, Window *window, int address, bool header, void *buffer, uint32_t length, const char *version, const char *descr)
{
    char *buf_end = (char *)buffer;
    buf_end += length;
    return flash_buffer_at(flash, window, address, header, buffer, buf_end, version, descr);
}

bool flash_buffer_at(Flash *flash, Window *window, int address, bool header, void *buffer, void *buf_end, const char *version, const char *descr)
{
    FlashOut out = { NULL, window };
    return flash_buffer_at(flash, out, address, header, buffer, buf_end, version, descr);
}

static bool flash_buffer_at(Flash *flash, const FlashOut& out, int address, bool header, void *buffer, void *buf_end, const char *version, const char *descr)
{
	static int last_sector = -1;
	int length = (int)buf_end - (int)buffer;
	if (length > 9000000) {
		return false;
	}
    int page_size = flash->get_page_size();
    int page = address / page_size;
    char *p;
    char *verify_buffer = new char[page_size]; // is never freed, but the hell we care!

    //out_print(out, "            \n");
    if(header) {
        out_print(out, "Flashing  \033\027%s\033\037,\n  version \033\027%s\033\037..\n", descr, version);
        uint8_t *bin = new uint8_t[length+16];

        // For backward compatibility reasons, the length is always stored as BIG ENDIAN
        // The bootloader should deal with this, regardless of the endianness of the CPU.
        uint32_t ul = (uint32_t)length;
        bin[0] = ul >> 24;
        bin[1] = (ul >> 16) & 0xFF;
        bin[2] = (ul >> 8) & 0xFF;
        bin[3] = ul & 0xFF;

        memset(bin+4, 0, 12);
        strcpy((char*)bin+4, version);
        memcpy(bin+16, buffer, length);
        length+=16;
        p = (char *)bin;
    }
    else {
        if (out.window) {
            out_print(out, "Flashing \033\027%s\033\021...      \n\n", descr);
        } else {
            out_print(out, "Flashing  \033\027%s\033\037..      \n", descr);
        }
        p = (char *)buffer;
    }

	bool do_erase = flash->need_erase();
	int sector;
    while(length > 0) {
		if (do_erase) {
			sector = flash->page_to_sector(page);
			if (sector != last_sector) {
				last_sector = sector;
				//printf("Erasing     %d   \n", sector);
				if(!flash->erase_sector(sector)) {
			        printf("Erase failed...\n");
					last_sector = -1;
					return false;
				}
			}
		}
        out_print(out, "Programming %d  \r", page);
        int retry = 3;
        while(retry > 0) {
            retry --;
            if(!flash->write_page(page, p)) {
                out_print(out, "Programming error on page %d.\n", page);
                continue;
            }
            if (do_erase) { // HACK: For AT45, which does not need to erase, we do not verify either; because write page size = 528 and read page size = 512. ;-)
                flash->read_page(page, verify_buffer);
                if(!my_memcmp(out, verify_buffer, p, page_size)) {
                    out_print(out, "Verify failed on page %d.\n", page, retry);
                    // out_print(out, "%p %p %d\n", verify_buffer, p, page_size);
                    dump_hex_verify(p, verify_buffer, page_size);
                    continue;
                }
            }
            retry = -2;
        }
        if(retry != -2) {
			last_sector = -1;
            printf("Programming failed...\n");
            return false;
        }
        page ++;
        p += page_size;
        length -= page_size;
    }
    return true;
}
