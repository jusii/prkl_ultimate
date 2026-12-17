/*
 * kickstart.cc (for C64U)
 * (c) SpiffyCrew, GideonZ, ...
 */

#include "update_common.h"
#include "checksums.h"
#include "i2c_drv.h"
#include "wifi_cmd.h"
#include "product.h"
#include "usb_base.h"
#include "w25q_flash.h"
#include "multicore_guard.h"

#define REQUIRED_FPGA_VERSION     0x26 // "126"
// The Wi-Fi module firmware of the official release the patches sit on.
// The patches never write the module, so this is the one they need.
#define REQUIRED_ESP32_MAJOR      1
#define REQUIRED_ESP32_MINOR      14

extern uint32_t _ultimate_app_start;
extern uint32_t _ultimate_app_end;

static void status_callback(void *user)
{
    UserInterface *ui = (UserInterface *)user;
    ui->update_progress(NULL, 1);
}


// Reads the SPI flash with the command the boot ROM loads the application
// with. The SoftPatch has no flash driver, and this cannot write.
static void read_flash(void *context, uint32_t address, uint32_t length, uint8_t *buffer)
{
    portENTER_CRITICAL();
    SPI_FLASH_CTRL = SPI_FORCE_SS; // drive CSn low
    SPI_FLASH_DATA = W25Q_ContinuousArrayRead_LowFrequency;
    SPI_FLASH_DATA = uint8_t(address >> 16);
    SPI_FLASH_DATA = uint8_t(address >> 8);
    SPI_FLASH_DATA = uint8_t(address);
    while (length--) {
        *(buffer++) = SPI_FLASH_DATA;
    }
    SPI_FLASH_CTRL = SPI_FORCE_SS | SPI_LEVEL_SS;
    portEXIT_CRITICAL();
}

// With the MultiCore boot host in flash a patch is started by the host, from
// a .txp. Neither loader starts or writes anything then.
static bool multicore_installed(uint8_t fpga_type)
{
    uint32_t address, size;
    if (!application_flash_area(fpga_type, &address, &size)) {
        return false;
    }
    return multicore_host_in_flash(address, size, read_flash, NULL);
}

#ifndef KICKBURN
_Noreturn
void jump_n_run(uint32_t address)
{
    void (*jump_jump)() = (void (*)())address;

    jump_jump();

    // We never get here. Or we're doomed! :(
    while(1)
        ;
}

void launch(Window* window, uint32_t * start, uint32_t * end)
{
    uint32_t* dest        = (uint32_t*) *(start++);
    uint32_t  length      = *(start++);
    uint32_t  run_address = *(start++);
    uint32_t* dest_end    = dest + length;

#ifndef FAST_LAUNCH
    if(user_interface->popup(CONFIRM_MSG " " APPL_VERSION_ASCII "?", BUTTON_YES | BUTTON_NO) == BUTTON_YES)
#endif
    {
        window->move_cursor(13, 9);
        window_print(window, "\033\027" //yellow
                              "LOADING...");

        while (dest < dest_end) {
            *(dest++) = *(start++);
        }

        jump_n_run(run_address);
    }
}
#else // KICKBURN

Flash *flash2 = NULL;

static void _write_protect(Window* window, Flash *flash, int kilobytes)
{
    window_print(window, "Enabling flash write protection...\n");
    flash->protect_configure(kilobytes);
    flash->protect_enable();
}

// The address differs per FPGA. Writing the 50T address on a 100T board would
// overwrite the bitstream.
static bool app_flash_address(uint8_t fpga_type, int *address)
{
    uint32_t start, size;
    if (!application_flash_area(fpga_type, &start, &size)) {
        return false;
    }
    *address = (int)start;
    return true;
}

extern const char _index_html_start[];
extern const char _index_html_end[1];

static FRESULT write_web_file(const char *name, const char *start, const char *end)
{
    File *f;
    uint32_t written = 0;
    uint32_t length = (uint32_t)(end - start);
    FileManager *fm = FileManager :: getFileManager();

    FRESULT fres = fm->fopen(HTML_DIRECTORY, name, FA_CREATE_ALWAYS | FA_WRITE, &f);
    if (fres == FR_OK) {
        fres = f->write(start, length, &written);
        fm->fclose(f);
        if ((fres == FR_OK) && (written != length)) {
            fres = FR_DISK_FULL;
        }
    }
    return fres;
}

// The page the Web Remote Control Service serves, with the two scripts its
// BASIC editor loads. The scripts go first, so a page is only replaced once
// what it loads is there. Written after the application, so a failure here is
// reported and nothing more.
static void write_web_page(Window* window)
{
    static const struct {
        const char *name;
        const char *start;
        const char *end;
    } files[] = {
        { "special.js",        _special_js_start,        _special_js_end },
        { "cbm_prg_studio.js", _cbm_prg_studio_js_start, _cbm_prg_studio_js_end },
        { "index.html",        _index_html_start,        _index_html_end },
    };

    FileManager :: getFileManager()->create_dir(HTML_DIRECTORY);
    for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        FRESULT fres = write_web_file(files[i].name, files[i].start, files[i].end);
        if (fres != FR_OK) {
            window_print(window, "\033\022Web page not written: %s: %s\033\021\n", files[i].name, FileSystem :: get_error_string(fres));
            return;
        }
    }
    window_print(window, "Web Remote Control page written.\n");
}

bool burn(Window* window)
{
    int app_address = 0;
    if (!flash2 || !app_flash_address(getFpgaType(), &app_address)) {
        return false;
    }
    if (user_interface->popup(CONFIRM_MSG " " APPL_VERSION_ASCII "?", BUTTON_YES | BUTTON_NO) != BUTTON_YES) {
        return false;
    }
    // Asked before anything is written, so the rest runs without a stop
    bool web_page = (user_interface->popup("Update Web Remote Control page too?", BUTTON_YES | BUTTON_NO) == BUTTON_YES);

    window->move_cursor(0, 7);
    window_print(window, "\033\021"); // WHITE

    flash2->protect_disable();
    bool Ok = flash_buffer_at(flash2, window, app_address, false, &_ultimate_app_start,  &_ultimate_app_end,  "V1.0", "\033\021" APPL_NAME);
    if (Ok)
        window_print(window, "Programming OK!  \n");
    else
        window_print(window, "\n");

    _write_protect(window, flash2, 4096);
    if (Ok && web_page)
        write_web_page(window);
    else if (Ok)
        window_print(window, "Web Remote Control page kept.\n");
    else
        window_print(window, "\n");
    if (Ok)
        window_print(window, "\033\021Success! :)\n\n");
    else {
        window_print(window, "\033\022Flash programming has failed! :(\n\n");
        while (1);
    }
    return true;
}
#endif // KICKBURN

static void power_cycle(Window* window)
{
#if U64 == 1
    window_print(window, "\033\022Turning OFF machine in 5 seconds....\n");

    wait_ms(5000);
    U64_POWER_REG = 0x2B;
    U64_POWER_REG = 0xB2;
    U64_POWER_REG = 0x2B;
    U64_POWER_REG = 0xB2;
    window_print(window, "You shouldn't see this!\n");
#elif U64 == 2
    window_print(window, "\033\022Restarting in ");

    for (int i=5;i>=1;i--) {
       char msg[5] = "0 ";
       msg[0] = '0'+i;
       window_print(window, msg);
       wait_ms(1000);
    }
    window_print(window, "...");

    wifi_machine_reboot();
    wait_ms(1000);
    window_print(window, "You shouldn't see this!\n");
#else
    window_print(window, "\nPLEASE TURN OFF YOUR MACHINE.\n");
#endif

    while(1)
        ;
}

void init_esp32(void)
{
    static bool done=false;
    if (done)
        return;
    done = true;
    esp32.EnableRunMode();
    vTaskDelay(200);
    wifi_command_init();
}

bool check_esp32(Window* window)
{
    uint16_t major = 0, minor = 0;
    char moduleName[32];
    BaseType_t module_detected;

    init_esp32();
    module_detected = wifi_detect(&major, &minor, moduleName, 32);
    module_detected = wifi_detect(&major, &minor, moduleName, 32); // second time should pass
    if (module_detected == pdTRUE) {
        window_print(window, "ESP32:     %d.%d\n", major, minor);

        if ((major != REQUIRED_ESP32_MAJOR) || (minor != REQUIRED_ESP32_MINOR)) {
            window_print(window, "Incorrect ESP32 version: %d.%d required!\n", REQUIRED_ESP32_MAJOR,REQUIRED_ESP32_MINOR);
            return false;
        }
        return true;
    }

    window_print(window, "ESP32 not detected!\n");
    return false;
}

void do_kickstart(void)
{
    bool Ok=true;

    setup("\033\025** Ultimate Kickstart **\n\033\037");

    Window* window = new Window(screen, 0, 2, screen->get_size_x(), screen->get_size_y() - 3);
    window->draw_border();

    usb2.initHardware();

    uint8_t fpga_type = getFpgaType();
    bool multicore = multicore_installed(fpga_type);

    window->move_cursor(9, 17);
    window_print(window, "\033\037" //gray
                         "Unofficial firmware!");
    // A patch that refuses does neither, so it does not announce it.
    if (!multicore) {
#ifdef KICKBURN
        window->move_cursor(11, 18);
        window_print(window, "\033\022" //red
                             "Programming FLASH!");
        window->move_cursor(2, 19);
        window_print(window, "(To revert, run original updater)");
#else
        window->move_cursor(9, 18);
        window_print(window, "Loading to RAM only.");
        window->move_cursor(2, 19);
        window_print(window, "(Power-cycling restores original)");
#endif
    }

    window->move_cursor(0, 0);
    window_print(window,   "\033\021" // WHITE
                           "Hardware:  %s\n", /*(!U64II_BLACKBOARD) ? "Commodore 64 Ultimate" : */getProductString());
    //window->move_cursor(0, 1);
    window_print(window,   "Revision:  %s\n", getBoardRevision());
    //window->move_cursor(0, 2);

    unsigned int fpgav = getFpgaVersion();
    const char *fpga_types[] = { "5CEBA2", "5CEBA4", "XC7A50T", "XC7A100T" };
    window_print(window,     "FPGA:      1%02X %s\n", fpgav, (fpga_type < 4) ? fpga_types[fpga_type] : "?");
    //window->move_cursor(0, 3);

    if (multicore) {
        user_interface->popup("MultiCore is installed. Start the\npatch from its Config menu (.txp).", BUTTON_OK);
        Ok = false;
    }
    else if (fpgav != REQUIRED_FPGA_VERSION) {
        window_print(window,     "\033\022Mismatching FPGA: 1%02X.\n", fpgav);
        window_print(window,     "FPGA 1%02X required.\n", REQUIRED_FPGA_VERSION);

        user_interface->popup("Reboot required", BUTTON_OK);
        //window->move_cursor(0, 6);
        Ok = false;
    }
    else
    {
#ifdef KICKBURN
        if (Ok) {
          flash2 = get_flash();
          window_print(window, "Flash:     %s\n", flash2->get_type_string());
        }
        int app_address;
        if (Ok && !app_flash_address(fpga_type, &app_address)) {
            window_print(window, "\033\022Unknown FPGA type %d.\nNot flashing.\n", fpga_type);
            user_interface->popup("FPGA type not supported", BUTTON_OK);
            Ok = false;
        }
#endif
    }

    if (Ok) {
       Ok = check_esp32(window);
    }

    if (Ok) {
        /* Extra check on the loaded images */
        const char *check_error = "\033\022Bad checksum!\033\037\n";
        const char *check_ok = "OK\n";

        window_print(window, "\033\021" // WHITE
                             "Checksum:  ");
    
        Ok = (calc_checksum((uint8_t *)&_ultimate_app_start, (uint8_t *)&_ultimate_app_end) == CHK_ultimate_app);
        window_print(window, Ok ? check_ok : check_error);

        if (Ok) {
#ifdef KICKBURN
            if (!burn(window))
            {
                window->move_cursor(0, 7);
                window_print(window, "\033\022" //red
                                     "Aborted!\n\n");
            }
#else
            launch(window, (uint32_t *)&_ultimate_app_start, (uint32_t *)&_ultimate_app_end);
            window->move_cursor(0, 7);
            window_print(window, "\033\022" //red
                                 "Aborted!\n\n");
#endif
        }
    }

    init_esp32();
    power_cycle(window);
}

extern "C" int ultimate_main(int argc, char *argv[])
{
    i2c->enable_scan(true, false);
    do_kickstart();
    return 0;
}

extern "C" {
int _close(int file)
{
    return -1;
}

ssize_t _write(int file, const void *ptr, size_t len)
{
    return (size_t)0; // nothing sent
}

ssize_t _read(int file, void *ptr, size_t len)
{
    return 0;
}

off_t _lseek(int file, off_t ptr, int dir)
{
    return 0;
}

}
