#include "userinterface.h"
#include "product.h"
#include <stdio.h>
#include <malloc.h>

#ifndef RUNS_ON_PC
#include "FreeRTOS.h"
#endif

#if !defined(RUNS_ON_PC) && !defined(RECOVERYAPP)
#include "c64.h"
#endif

#ifndef NO_FILE_ACCESS
#include "FreeRTOS.h"
#include "task.h"
#include "tree_browser.h"
#include "tree_browser_state.h"
#include "path.h"
#include "keyboard_usb.h"
#include "filemanager.h"
#include "json.h"
#include "branding.h"
#ifndef UPDATER
#ifndef RECOVERYAPP
#include "c1541.h"
#endif // RECOVERYAPP
#endif // UPDATER
#endif // NO_FILE_ACCESS

#ifndef portENTER_CRITICAL
#define portENTER_CRITICAL()
#define portEXIT_CRITICAL()
#endif

namespace {

IndexedList<UserInterface *> *get_user_interfaces(void)
{
    static IndexedList<UserInterface *> interfaces(4, NULL);
    return &interfaces;
}

volatile int active_user_interface_count = 0;

}

int swap_interface_type(UserInterface *ui)
{
    if (!ui || !ui->cfg) {
        return MENU_NOP;
    }

    ConfigItem *item = ui->cfg->find_item(CFG_USERIF_ITYPE);
    if (!item) {
        return MENU_NOP;
    }

    item->setValue(1 - item->getValue());
    ui->cfg->write();
    return MENU_HIDE;
}

extern "C" void u64_dispatch_usb_hid_status_refresh(void) __attribute__((weak));

/* Help. The function keys and the name of the search come from the interface style. */
static const char *helptext_navigation =
        "WASD:       Up/Left/Down/Right\n"
        "Cursor Keys:Up/Left/Down/Right\n"
        "  (Up/Down) Selection up/down\n"
        "  (Left)    Go one level up\n"
        "            leave directory or disk\n"
        "  (Right)   Go one level down\n"
        "            enter directory or disk\n"
        "RETURN:     Selection context menu\n"
        "RUN/STOP:   Leave menu / Back\n"
        "\n"
        "USB Mouse:\n"
        "  Wheel:    Move selection\n"
        "  Left:     Activate\n"
        "  Right:    Leave menu / Back\n"
        "\n";

static const char *helptext_f2_f4 =
        "\n"
        "F2:         Enter Advanced Settings\n"
    #ifndef RECOVERYAPP
        "F4:         Show System Information\n"
    #endif
        ;

static const char *helptext_rest =
        "\n"
        "SPACE:      Select file / directory\n"
        "C= A:       Select all\n"
        "C= N:       Deselect all\n"
        "C= C:       Copy current selection\n"
        "C= V:       Paste selection here\n"
        "C= J:       Swap joystick ports\n"
        "\n"
        "C= X:       C64 Reset (Spiffy!)\n"
        "C= Z:       C64 Reboot (Spiffy!)\n"
        "C= B:       Power Cycle (Spiffy!)\n"
        "C= K:       Power OFF (Spiffy!)\n"
        "\n"
        "HOME:       Enter home directory\n"
        "C= HOME:    Set current dir as home\n"
        "INST:       Delete selected files\n"
        "C= P:       Toggle PETSCII names\n"
        "Stored names: filesystem spelling\n"
        "PETSCII names: readable PETSCII text\n"
        "Letters use lower/upper case\n"
        "Name markers in PETSCII view:\n"
        "D: Decoded from stored filename\n"
        "N: Disk directory or x00 header\n"
        "S: Stored filename shown as-is\n"
        "Markers are not part of filenames\n"
        "Rename keeps alternate bytes as {XX}\n"
        "\n"  
		"Quick seek: Use the keyboard to type\n"
		"            the name to search for:\n"
		"            You can use ? as a\n"
		"            wildcard. When WASD\n"
        "            cursors are enabled,\n"
        "            type with SHIFT pressed.\n"
        "\n"  
        "C= L:       Show Debug Log\n"
#if U64 == 2
        "\nOutside menus the machine can be\n"
        "reset by holding the switch up\n"
        "for 1 second.\n"
#endif
		"\nRUN/STOP to close this window.";

/* Configuration */
#if U64 == 2
// One list for both interface styles. The first six are the schemes of the
// C64 Ultimate and keep their numbers; Gideon's blue comes after them.
static       char *colors[] = { BRAND_SCHEME_NAMES, "Standard Blue" };
#define SCHEME_ULTIMATE_BLACK 1
#define SCHEME_C128           5
#define SCHEME_STANDARD_BLUE  6
#else
static       char *colors[] = { "Standard Blue", "Ultimate Black", "C128 Style"  };
#endif
                          
static const char *filename_overflow_squeeze[] = { "None", "Beginning", "Middle", "End" };
static const char *itype[]      = { "Freeze", "Overlay on HDMI" };
static const char *cfg_save[]   = { "No", "Ask", "Yes" };
static const char *navstyles[] = { "Quick Search", "WASD Cursors" };
static const char *off_on[]    = { "Off", "On" };
static const char *styles[]    = { "Auto", "Ultimate", "C64U" };
static const char *disk_defaults[] = { "Smart", "Run Disk", "Mount Disk" };
static const char *filename_views[] = { "Stored names", "PETSCII names" };
// The order is LINE_DRAWING_VT100, _UTF8, _ASCII, _CP437 in screen.h.
static const char *line_drawings[] = { "VT100", "UTF-8", "ASCII", "CP437 (Win telnet)" };

struct t_cfg_definition user_if_config[] = {
#if U64
    { CFG_USERIF_ITYPE,      CFG_TYPE_ENUM,   "Interface Type",       "%s", itype,   0,  1, 0 },
#endif
#if U64 == 2
    // The defaults of these two are Gideon's; set_board_defaults() changes them on a Commodore board
    { CFG_USERIF_NAVIGATION, CFG_TYPE_ENUM,   "Navigation Style",     "%s", navstyles, 0,  1, 0 },
    { CFG_USERIF_COLORSCHEME,CFG_TYPE_ENUM,   "Color Scheme",         "%s", (const char**)colors,  0,  6, SCHEME_ULTIMATE_BLACK },
#else
    { CFG_USERIF_NAVIGATION, CFG_TYPE_ENUM,   "Navigation Style",     "%s", navstyles, 0,  1, 0 },
    { CFG_USERIF_COLORSCHEME,CFG_TYPE_ENUM,   "Color Scheme",         "%s", (const char**)colors,  0,  2, 1 },
#endif
//    { CFG_USERIF_WORDWRAP,   CFG_TYPE_ENUM,   "Wordwrap text viewer", "%s", en_dis,  0,  1, 1 },

    { CFG_USERIF_START_HOME, CFG_TYPE_ENUM,   "Enter Home on Startup", "%s", en_dis, 0,  1, 0 },
    { CFG_USERIF_HOME_DIR,   CFG_TYPE_STRING, "Home Directory",        "%s", NULL, 0, 79, (int)"" },

    { CFG_USERIF_CFG_SAVE,   CFG_TYPE_ENUM,   "Auto Save Config",      "%s", cfg_save, 0, 2, 1 },
    { CFG_USERIF_ULTICOPY_NAME, CFG_TYPE_ENUM, "Ulticopy Uses disk name", "%s", en_dis, 0, 1, 1 },
    // Gideon's order is the default; set_board_defaults() changes it on a Commodore board
    { CFG_USERIF_DISK_DEFAULT, CFG_TYPE_ENUM, "Disk Image Default",    "%s", disk_defaults, 0, 2, DISK_DEFAULT_MOUNT },
    { CFG_USERIF_FILENAME_OVERFLOW_SQUEEZE, CFG_TYPE_ENUM, "Filename overflow squeeze", "%s", filename_overflow_squeeze, 0, 3, 0 },
    { CFG_USERIF_CBM_NAMES, CFG_TYPE_ENUM, "Filename view", "%s", filename_views, 0, 1, 0 },
    { CFG_USERIF_LINE_DRAWING, CFG_TYPE_ENUM, "Telnet Line Drawing", "%s", line_drawings, 0, 3, 0 },
    { 0xFE, CFG_TYPE_SEP, "", "", NULL, 0, 0, 0 },
    { 0xFE, CFG_TYPE_SEP, "Temp Folder", "", NULL, 0, 0, 0 },
    { CFG_USERIF_TEMP_AUTO_CLEANUP, CFG_TYPE_ENUM, "Temp Auto Cleanup", "%s", en_dis, 0, 1, 1 },
    { CFG_USERIF_TEMP_USE_CACHE_SUBFOLDER, CFG_TYPE_ENUM, "Temp Subfolders", "%s", en_dis, 0, 1, 1 },
#if U64 == 2
    { CFG_USERIF_PRKL_BANNER, CFG_TYPE_ENUM,   "Prkl Banner Hotkeys",   "%s", off_on, 0, 1, 1 },
#endif
#if U64 == 2
    { 0xFE, CFG_TYPE_SEP, "", "", NULL, 0, 0, 0 },
    { 0xFE, CFG_TYPE_SEP, "Look and Keys (after a reboot)", "", NULL, 0, 0, 0 },
    { CFG_USERIF_STYLE,      CFG_TYPE_ENUM,   "Interface Style",       "%s", styles, 0, 2, INTERFACE_STYLE_AUTO },
#endif
    { CFG_TYPE_END,           CFG_TYPE_END,    "", "", NULL, 0, 0, 0 }         
};

// The defaults follow the board, whatever the interface style
static void set_board_defaults(void)
{
#ifndef RECOVERYAPP
    if (!isCommodoreBoard()) {
        return;
    }
    cfg_set_default(user_if_config, CFG_USERIF_NAVIGATION, 1);
    cfg_set_default(user_if_config, CFG_USERIF_COLORSCHEME, 0);
    cfg_set_default(user_if_config, CFG_USERIF_DISK_DEFAULT, DISK_DEFAULT_SMART);
#endif
}

UserInterface :: UserInterface(const char *title, bool use_logo) : title(title)
{
    get_user_interfaces()->append(this);
    initialized = false;
    focus = -1;
    host = NULL;
    keyboard = NULL;
    screen = NULL;
    status_box = NULL;
    doBreak = false;
    ownerTask = NULL;
    releaseState = 0;
    available = false;
    remote = false;
    color_sel_bg = 0;
    filename_overflow_squeeze = 0;
    cbm_names = false;
    menu_response_to_action = MENU_NOP;
    logo = use_logo;
    heap_info = false;
    prkl_banner_hotkeys = true;

    logo_title[0] = BRAND_LOGO_TITLE_0;
    logo_title[1] = BRAND_LOGO_TITLE_1;
    logo_color[0] = 6;
    logo_color[1] = 2;
    customize();

    set_board_defaults();
    register_store(CFG_USERIF_STORE_ID, "User Interface Settings", user_if_config);
    cfg->set_sort_order(SORT_ORDER_CFG_USERIF);
#if U64 == 2
    // Read once: the first user interface is made at start-up, and a changed
    // setting is not looked at again until the next start.
    setInterfaceStyle(cfg->get_value(CFG_USERIF_STYLE));
    // The setting only switches the key hints in the logo banner
    cfg->find_item(CFG_USERIF_PRKL_BANNER)->setShown(interfaceStyle()->logo_title);
#endif
    effectuate_registered_settings();
}

UserInterface :: ~UserInterface()
{
	printf("Destructing user interface..\n");
    set_available(false);
    // Not a C64 client, and not inside run_once(), when it is deleted: only menus on
    // a stream (Telnet, socket_gui.cc) are, and they use run_remote(), which never
    // takes ownerTask. Nothing to clear.
    get_user_interfaces()->remove(this);
    do {
        if (ui_objects[focus]) {
            ui_objects[focus]->deinit();
            delete ui_objects[focus];
        }
        focus--;
    } while(focus>=0);
    printf(" bye UI!\n");
}

void UserInterface :: set_available(bool enable)
{
    if (available == enable) {
        return;
    }
    available = enable;
    if (remote) {
        return;
    }
    portENTER_CRITICAL();
    if (enable) {
        active_user_interface_count++;
    } else if (active_user_interface_count > 0) {
        active_user_interface_count--;
    }
    portEXIT_CRITICAL();
}

typedef struct {
    int border;
    int background;
    int foreground;
    int selected;
    int selected_bg;
    int selected_rev;
    int status;
    int inactive;
    int config;
} t_scheme_colors;

#if U64 == 2
t_scheme_colors schemes[] = {
    { 6, 14,  1, 1, 14, 1,  6,  6, 7 },
    { 0,  0, 12, 1, 6,  0, 12,  6, 7 }, // the status colour follows the interface style
    { 6, 14,  1, 0, 14, 0,  6,  6, 7 },
    { 6, 14, 15, 1, 14, 0,  6,  6, 7 },
    { 6, 14,  0, 1, 14, 0,  6,  6, 7 },
    { 13,11, 15,13, 0,  1, 15, 12, 7 }, // selected_rev follows the interface style
    { 14, 6, 14, 1, 6,  0, 12, 12, 7 }, // Standard Blue
};
static const t_scheme_colors scheme_telnet = { 0,  0, 15,13, 0,  0, 15, 12, 7 }; // Ultimate style
static bool c128_rev_from_file = false; // branding.json set selected_rev of the 128 scheme

// The scheme as the current interface style shows it
static t_scheme_colors styled_scheme(int index, bool telnet)
{
    const InterfaceStyle *style = interfaceStyle();
    if (telnet && style->own_telnet_scheme) {
        return scheme_telnet;
    }
    if (telnet) {
        index = SCHEME_ULTIMATE_BLACK; // for telnet always use black
    }
    if (index < 0 || index >= (int)(sizeof(schemes) / sizeof(schemes[0]))) {
        index = 0;
    }
    t_scheme_colors s = schemes[index];
    if (index == SCHEME_ULTIMATE_BLACK) {
        s.status = style->black_status_color;
    } else if (index == SCHEME_C128 && !c128_rev_from_file) {
        s.selected_rev = style->c128_selected_rev;
    }
    return s;
}
#else
t_scheme_colors schemes[] = {
    { 14, 6, 14, 1, 6,  0, 12, 12, 7 },
    { 0,  0, 12, 1, 6,  0,  6,  6, 7 },
    { 13,11, 15,13, 0,  0, 15, 12, 7 },
    { 0,  0, 15,13, 0,  0, 15, 12, 7 }, // telnet
};
#define SCHEME_TELNET 3
#endif

void UserInterface :: effectuate_settings(void)
{
#if U64 == 2
#ifdef KICKSTART
    const t_scheme_colors styled = styled_scheme(interfaceStyle()->loader_scheme, false);
#else
    const t_scheme_colors styled = styled_scheme(cfg->get_value(CFG_USERIF_COLORSCHEME), !logo); // for telnet always use something useful
#endif
    const t_scheme_colors *scheme = &styled;
#elif defined(KICKSTART)
    const t_scheme_colors *scheme = &schemes[0];
#else
    const t_scheme_colors *scheme = logo ? &schemes[cfg->get_value(CFG_USERIF_COLORSCHEME)] : &schemes[SCHEME_TELNET]; // for telnet always use something useful
#endif
    color_border = scheme->border;
    color_fg     = scheme->foreground;
    color_bg     = scheme->background;
    color_sel    = scheme->selected;
    color_status = scheme->status;
    color_inactive = scheme->inactive;
    color_configitem = scheme->config;

    reverse_sel  = scheme->selected_rev;

#if U64
    color_sel_bg = scheme->selected_bg;
#endif
    config_save  = cfg->get_value(CFG_USERIF_CFG_SAVE);
    filename_overflow_squeeze = cfg->get_value(CFG_USERIF_FILENAME_OVERFLOW_SQUEEZE);
    cbm_names   = cfg->get_value(CFG_USERIF_CBM_NAMES) == 1;
    navmode      = cfg->get_value(CFG_USERIF_NAVIGATION);
#if U64 == 2
    prkl_banner_hotkeys = cfg->get_value(CFG_USERIF_PRKL_BANNER) != 0;
#else
    prkl_banner_hotkeys = false;
#endif
    if (screen) {
        // This can be another task than the one drawing: run_remote() applies it.
        screen->set_line_drawing(cfg->get_value(CFG_USERIF_LINE_DRAWING));
    }

#ifndef NO_FILE_ACCESS
    FileManager *fm = FileManager::getFileManager();
    if (fm) {
        fm->set_temp_auto_cleanup_enabled(cfg->get_value(CFG_USERIF_TEMP_AUTO_CLEANUP) != 0);
        fm->set_temp_use_cache_subfolder_enabled(cfg->get_value(CFG_USERIF_TEMP_USE_CACHE_SUBFOLDER) != 0);
    }
#endif

    if(host && host->is_accessible()) {
        host->set_colors(color_bg, color_border);
        if (screen) {
            set_screen_title();
        }
    }

    // push_event(e_refresh_browser); TODO
}
    
void UserInterface :: init(GenericHost *h)
{
    host = h;
    keyboard = h->getKeyboard();
	screen = h->getScreen();
    // Only a Telnet screen draws lines with a character set; the C64's ignores it.
    screen->set_line_drawing(cfg->get_value(CFG_USERIF_LINE_DRAWING));
    screen->apply_line_drawing();
    initialized = true;
    if (host->is_permanent()) {
    	appear();
    }
}

int UserInterface :: getPreferredType(void)
{
    return cfg->get_value(CFG_USERIF_ITYPE);
}

void UserInterface :: set_screen(Screen *s)
{
    screen = s;
}

void UserInterface :: run_remote(void)
{
    remote = true;
    host->take_ownership(this);
    appear();
    set_available(true);
    while(host->exists()) {
        screen->apply_line_drawing(); // a changed setting, before anything is redrawn
        if (pollFocussed() == MENU_EXIT) {
            set_available(false);
            break;
        }
        vTaskDelay(3);
    }
    set_available(false);
    host->release_ownership();
}

void UserInterface :: run(void)
{
    while(1) {
        if (host->exists()) {
            host->checkButton();
            if (host->buttonPush()) {
                run_once();
                continue;
            }
            switch(system_usb_keyboard.getch()) {
            case KEY_SCRLOCK:
            case KEY_F10:
                run_once();
                continue;
            case 0x04: // CTRL-D
                swapDisk();
                break;
            }
        }
        vTaskDelay(3);
    }
}

void UserInterface :: run_once(void)
{
#ifndef NO_FILE_ACCESS

    if (!host->exists())
        return;

    if(buttonDownFor(1000)) {
        swapDisk();
        return;
    }

    // Set before take_ownership(): from then on another task may see the client.
    releaseState = 0;
    ownerTask = (void *)xTaskGetCurrentTaskHandle();
    host->take_ownership(this);
    // Whatever is on the keyboard or joystick port as the menu opens was not
    // meant for the menu; a single stale sample there moved the cursor (#935).
    if (keyboard) {
        keyboard->ignore_held_input();
    }
    if (!host->is_permanent()) {
        appear();
    }

    set_available(true);
    while(!doBreak) {
        service_release_request();
        if (doBreak) {
            break;
        }
        host->checkButton();
        if (!host->exists()) {
            break;
        } else if (host->buttonPush()) {
            if (!host->is_permanent()) {
                set_available(false);
                release_host();
            }
            host->release_ownership();
            break;
        } else {
            int ret = pollFocussed();
            if (ret != 0)
                printf("Poll Focussed returned %d. DoBreak = %d.\n", ret, doBreak);
            service_release_request();
            if (doBreak) {
                break; // served in this pass: do not tear down a second time below
            }
            switch(ret) {
            case MENU_NOP:
                break;
            case MENU_HIDE:
            case MENU_EXIT:
                set_available(false);
                doBreak = true;
                if (!host->is_permanent()) {
                    release_host();
                }
                host->release_ownership();
                break;
            default:
                break;
            }
        }
        vTaskDelay(3);
    }
    set_available(false);
    doBreak = false;
    // Nobody will service a request from here on; let a waiting caller go.
    ownerTask = NULL;
    releaseState = 0;
#endif
}


#ifndef RECOVERYAPP
bool UserInterface :: buttonDownFor(uint32_t ms)
{
    bool down = false;
#ifndef UPDATER
    uint8_t delay = 10;
    TickType_t ticks = delay / portTICK_PERIOD_MS;
    uint32_t elapsed = 0;
    
    while((ioRead8(ITU_BUTTON_REG) & ITU_BUTTONS) & ITU_BUTTON1) {
        vTaskDelay(ticks);
        elapsed+=delay;
    
        if(elapsed > ms) {
            down = true;
            break;
        }
    }
#endif
    return down;
}
#else
bool UserInterface :: buttonDownFor(uint32_t ms)
{
	return false;
}
#endif

void UserInterface :: swapDisk(void)
{
#ifndef RECOVERYAPP
#ifndef UPDATER                  
	C1541* drive = C1541::get_last_mounted_drive();

    if(drive != NULL) {
      SubsysCommand* swap =
        new SubsysCommand(this, drive->getID(), MENU_1541_SWAP, 0,
                          (const char*)NULL, (const char*)NULL);

      swap->execute();
    }
#endif
#endif                                                                
}

void UserInterface :: send_keystroke(int key)
{
    UIObject *obj = ui_objects[focus];
    if (obj) {
        obj->send_keystroke(key);
    }
}

int UserInterface :: pollInactive(void)
{
    return ui_objects[focus]->poll_inactive();
}

void UserInterface :: peel_off(void)
{
    // Peel off will always keep the first object
    if (!focus) {
        return;
    }
    // The underlying object gets focus. If the top object has the cleanup
    // flag set, we destoy it here and it can not be referenced in the
    // calling object.
    ui_objects[focus]->deinit();
    // Note that the object itself still exists, and needs to be cleaned up by the one who created
    // it, unless the auto cleanup flag is set
    if (ui_objects[focus]->needCleanup()) {
        delete ui_objects[focus];
    }
    ui_objects[focus] = NULL;
    focus--;
}

int UserInterface :: pollFocussed(void)
{
	int ret = 0;
    do {
        if (u64_dispatch_usb_hid_status_refresh) {
            u64_dispatch_usb_hid_status_refresh();
        }
        ret = ui_objects[focus]->poll(ret); // param pass chain

        // Stay in the current window configuration
        if(ret == 0)
            break;

        printf("Object level %d returned %d.\n", focus, (int)ret);

        // Pass non-root positive results to underlying object
        if ((ret > 0) && (focus)) {
            peel_off();
            continue; // pass result
        }

        switch (ret) {
        case MENU_CLOSE:
            // close single layer window and pass to caller (might be cancel code)
            peel_off();
            continue; //  pass to upper layer

        case MENU_HIDE:
        case MENU_EXIT:
            printf("MENU HIDE / EXIT.\n");
            // deinitialize everything, and roll back. Caller solves this, as what happens depends on type of UI.
            return ret;
            
        default:
            printf("ERROR: Return code %d not expected here.\n", ret); // could happen for root
            ret = 0;
            break;
        }

    } while(1);
    return ret;
}

// Detect a menu-button push (hardware or REST) while a nested blocking screen
// (machine monitor / help) owns the loop. The push is re-armed so that the
// outer run_once() loop also tears the menu down, closing both layers at once
// instead of leaving the nested screen open over a dismissed menu.
void UserInterface :: discardPendingMenuButton(void)
{
    // A press is latched until read. One made before the modal opened is not
    // meant for it, and would close it the instant it appeared.
    host->checkButton();
    host->buttonPush();
}

bool UserInterface :: pollMenuButtonPush(void)
{
    host->checkButton();
    if (host->buttonPush()) {
        host->setButtonPushed();
        return true;
    }
    return false;
}

void UserInterface :: appear(void)
{
	host->set_colors(color_bg, color_border);
	set_screen_title();
	for(int i=0;i<=focus;i++) {  // build up
		//printf("Going to (re)init objects %d.\n", i);
		ui_objects[i]->init();
		ui_objects[i]->redraw();
	}
}

// Runs in the task that owns the menu, between its draws.
void UserInterface :: service_release_request(void)
{
    bool serve = false;
    portENTER_CRITICAL();
    if (releaseState == 1) {
        releaseState = 2;
        serve = true;
    }
    portEXIT_CRITICAL();
    if (!serve) {
        return;
    }
    for(int i=focus;i>=0;i--) {  // tear down
        ui_objects[i]->deinit();
    }
    doBreak = true;
    releaseState = 0;
}

bool UserInterface :: release_host(void)
{
    // A task other than the menu's own (REST, UCI) must not delete the windows
    // the menu task is drawing on. Ask it to do that, and wait a bounded time.
    // False if it did not: the menu is then still up, and the caller must not
    // go on as if the host were free. The menu task serves the request between
    // polls of its menu. Of the nested loops only the read-only text viewer
    // (help, logs) closes on it. Known limit: a REST reset is refused while a
    // question or input dialog (popup, choice, string box, form, hex editor,
    // monitor) is open on the menu, because ending those loops would hand their
    // callers a result they read as an answer. Work in the menu task that does
    // not poll (a command's file I/O) also delays the service. The caller then
    // fails after the wait and nothing is changed.
    if (ownerTask && ownerTask != (void *)xTaskGetCurrentTaskHandle()) {
        bool queued = false;
        portENTER_CRITICAL();
        if (ownerTask && releaseState == 0) {
            releaseState = 1;
            queued = true;
        }
        portEXIT_CRITICAL();
        if (!queued) {
            // Another request is pending, or the menu closed meanwhile.
            return ownerTask == NULL;
        }
        const TickType_t start = xTaskGetTickCount();
        const TickType_t limit = 2000 / portTICK_PERIOD_MS;
        while (releaseState != 0 && ownerTask) {
            if (releaseState == 1 && (xTaskGetTickCount() - start) >= limit) {
                bool withdrawn = false;
                portENTER_CRITICAL();
                if (releaseState == 1) { // not taken up in the meantime
                    releaseState = 0;
                    withdrawn = true;
                }
                portEXIT_CRITICAL();
                if (withdrawn) {
                    printf("UI: menu task did not release the host in time\n");
                    return false;
                }
            }
            vTaskDelay(1);
        }
        return true; // served, or the menu was closed in the meantime
    }
    for(int i=focus;i>=0;i--) {  // tear down
        ui_objects[i]->deinit();
    }
    doBreak = true;
    // The windows are gone, so a caller waiting for that is done. This also lets it
    // go when this task goes on to wait for a lock that caller holds.
    releaseState = 0;
    return true;
}

bool UserInterface :: is_available(void)
{
    return available;
}

bool UserInterface :: anyMenuActive(void)
{
    bool active;
    portENTER_CRITICAL();
    active = active_user_interface_count > 0;
    portEXIT_CRITICAL();
    return active;
}

static bool active_screen_read_safe(UserInterface *ui)
{
    if (!ui || !ui->screen) {
        return false;
    }
#if !defined(RUNS_ON_PC) && !defined(RECOVERYAPP)
    C64 *machine = C64::getMachine();
    if (machine && ui->host == (GenericHost *)machine && !machine->is_accessible()) {
        return false;
    }
#endif
    return true;
}

bool UserInterface :: is_live(UserInterface *ui)
{
    bool found = false;
    IndexedList<UserInterface *> *interfaces = get_user_interfaces();
    portENTER_CRITICAL();
    for (int i = 0; i < interfaces->get_elements(); i++) {
        if ((*interfaces)[i] == ui) {
            found = true;
            break;
        }
    }
    portEXIT_CRITICAL();
    return found;
}

bool UserInterface :: copy_active_screen_matrix(uint8_t *dest, int dest_len)
{
    bool copied = false;
    if (!dest || (dest_len < ACTIVE_SCREEN_MATRIX_BYTES)) {
        return false;
    }

    IndexedList<UserInterface *> *interfaces = get_user_interfaces();
    // Keep the UI pointer stable while walking the shared list and making the
    // bounded matrix copy; IndexedList mutations use the same critical section.
    portENTER_CRITICAL();
    for (int i = 0; i < interfaces->get_elements(); i++) {
        UserInterface *ui = (*interfaces)[i];
        if (!ui || !ui->is_available() || !active_screen_read_safe(ui)) {
            continue;
        }

        int screen_width = 0;
        int screen_height = 0;
        if (!ui->screen->copy_matrix(dest, dest + ACTIVE_SCREEN_MATRIX_CELLS,
                ACTIVE_SCREEN_MATRIX_CELLS, &screen_width, &screen_height)) {
            continue;
        }
        if ((screen_width != ACTIVE_SCREEN_MATRIX_WIDTH) ||
                (screen_height != ACTIVE_SCREEN_MATRIX_HEIGHT)) {
            continue;
        }
        copied = true;
        break;
    }
    portEXIT_CRITICAL();
    return copied;
}

extern "C" bool userinterface_any_menu_active(void)
{
    return UserInterface::anyMenuActive();
}

int UserInterface :: activate_uiobject(UIObject *obj)
{
    if(focus < (MAX_UI_OBJECTS-1)) {
        focus++;
        ui_objects[focus] = obj;
        return 0;
    }

    return -1;
}

int UserInterface :: uiobject_modal(UIObject *obj)
{
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = obj->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    if (obj->needCleanup()) {
        obj->deinit();
        delete obj;
    }
    if (!host->exists()) {
        ret = MENU_CLOSE;
    }
    return ret;
}

bool UserInterface :: has_focus(UIObject *obj)
{
    return (ui_objects[focus] == obj);
}

void UserInterface :: set_screen_title()
{
    int width = screen->get_size_x();
    int height = screen->get_size_y();

    if (logo && interfaceStyle()->logo_title) {
        screen->clear();
        char color_code[3] = "\e6";
        color_code[1] = logo_color[0];
        if (prkl_banner_hotkeys) {
            screen->output("\e1");
            screen->output("X=RST Z=REB");
        } else {
            screen->output(color_code);
            screen->output("\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x1c");
        }
        screen->output(color_code);
        screen->output(logo_title[0]);
        screen->move_cursor(28, 0);
        if (prkl_banner_hotkeys) {
            screen->output("\e1");
            screen->output(" B=CYC K=OFF");
        } else {
            screen->output(color_code);
            screen->output("\er\x1e\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12\x12");
        }
        screen->move_cursor(0, 1);

        color_code[1] = logo_color[1];
        screen->output(color_code);
        if (prkl_banner_hotkeys) {
            screen->output("\x0b\x0b\x0b\x0b" "C=" "\x0b\x0b\x0b\x0b\x1d");
        } else {
            screen->output("\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x1d");
        }
        screen->output(logo_title[1]);
        screen->move_cursor(28, 1);
        screen->output(color_code);
        if (prkl_banner_hotkeys) {
            screen->output("\er\x1f\x0b\x0b\x0b\x0b" "C=" "\x0b\x0b\x0b\x0b\x0b");
        } else {
            screen->output("\er\x1f\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b");
        }
        return;
    }
    int len = title.length();
    int hpos = (width - len) / 2;

    screen->clear();
    screen->move_cursor(hpos, 0);
    screen->output("\eA");
    screen->output(title.c_str());
    screen->output("\eO");
    screen->move_cursor(0, 1);
	screen->repeat('\002', width);
    screen->move_cursor(0, height-1);
	screen->scroll_mode(false);
	screen->repeat('\002', width);
}

/* Blocking variants of our simple objects follow: */
int  UserInterface :: popup(const char *msg, uint8_t flags)
{
    const char *c_button_names[] = { " Ok ", " Yes ", " No ", " All ", " Cancel " };
    const char c_button_keys[] = { 'o', 'y', 'n', 'a', 'c' };

    UIPopup *pop = new UIPopup(this, msg, flags, 5, c_button_names, c_button_keys);
    pop->init();
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = pop->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    pop->deinit();
    if ((ret > 0) && keyboard) {
        keyboard->wait_free();
    }
    delete pop;
    return ret;
}
    
int  UserInterface :: popup(const char *msg, int count, const char **names, const char *keys)
{
    UIPopup *pop = new UIPopup(this, msg, (1 << (count + 1))-1, count, names, keys);
    pop->init();
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = pop->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    pop->deinit();
    if ((ret > 0) && keyboard) {
        keyboard->wait_free();
    }
    delete pop;
    return ret;
}

int UserInterface :: string_box(const char *msg, char *buffer, int maxlen)
{
    return string_box(msg, buffer, maxlen, false);
}

int UserInterface :: string_box(const char *msg, char *buffer, int maxlen, bool template_mode)
{
    return string_box(msg, buffer, maxlen, template_mode, false);
}

int UserInterface :: string_box(const char *msg, char *buffer, int maxlen, bool template_mode, bool uppercase)
{
    return string_box(msg, buffer, maxlen, template_mode, uppercase, 0);
}

int UserInterface :: string_box(const char *msg, char *buffer, int maxlen, bool template_mode, bool uppercase,
                                const UIStringEditPolicy *policy)
{
    UIStringBox *box = new UIStringBox(this, msg, buffer, maxlen, template_mode);
    box->set_uppercase(uppercase);
    box->set_policy(policy);
    box->init();
    screen->cursor_visible(1);
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = box->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    screen->cursor_visible(0);
    box->deinit();
    delete box;
    return ret;
}

int UserInterface :: string_edit(char *buffer, int maxlen, Window *w, int x, int y, int max_chars)
{
    UIStringEdit *edit = new UIStringEdit(buffer, maxlen);
    if (max_chars <= 0) {
        max_chars = w->get_size_x()-x;
    }
    edit->init(w, keyboard, x, y, max_chars); 
    screen->cursor_visible(1);
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = edit->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    screen->cursor_visible(0);
    delete edit;
    return ret;
}

int UserInterface :: choice(const char *msg, const char **choices, int count)
{
    UIChoiceBox *box = new UIChoiceBox(this, msg, choices, count);
    box->init();
    screen->cursor_visible(0);
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = box->poll(0);
        if (!ret && pollMenuButtonPush()) {
            break;
        }
    }
    box->deinit();
    delete box;
    // Return values are 1 based, unless it's an error
    if (!ret && !host->exists()) {
        return MENU_CLOSE;
    }
    return (ret > 0) ? (ret - 1) : ret;
}

void UserInterface :: show_progress(const char *msg, int steps)
{
    status_box = new UIStatusBox(this, msg, steps);
    status_box->init();
}

void UserInterface :: update_progress(const char *msg, int steps)
{
    if (status_box)
        status_box->update(msg, steps);
}

void UserInterface :: hide_progress(void)
{
    if (!status_box)
        return;
    status_box->deinit();
    delete status_box;
    status_box = NULL;
}

void UserInterface :: run_editor(Editor *editor, bool abortable)
{
    editor->init(screen, keyboard);
    int ret = 0;
    discardPendingMenuButton();
    while(!ret && host->exists()) {
        ret = editor->poll(0);
        if (!ret) {
            // A read-only viewer decides nothing and takes no input that anyone
            // acts on, so it can simply close when another task asks for the
            // teardown. Dialogs that ask or take input are not ended this way.
            const int state = releaseState;
            if (abortable && state == 1) {
                break;
            }
            if (pollMenuButtonPush()) {
                break;
            }
        }
    }
    editor->deinit();
    delete editor;
}

void UserInterface :: run_editor(const char *text_buf, int max_len)
{
    run_editor(new Editor(this, text_buf, max_len), true); // read-only text
}

void UserInterface :: run_hex_editor(const char *text_buf, int max_len)
{
    run_editor(new HexEditor(this, text_buf, max_len));
}

QueueHandle_t userMessageQueue = 0;

void UserInterface :: postMessage(const char *msg)
{
    if (!userMessageQueue) {
        userMessageQueue = xQueueCreate(4, sizeof(void *));
    }
    if (!userMessageQueue) {
        return;
    }
    // Message handler becomes owner of object
    mstring *message = new mstring(msg);

    if (xQueueSend(userMessageQueue, &message, 0) != pdTRUE) {
        delete message; // the queue is full: nobody else owns it
    }
}

mstring *UserInterface :: getMessage(void)
{
    mstring *msg = NULL;

    if (!userMessageQueue) {
        userMessageQueue = xQueueCreate(4, sizeof(void *));
    }
    if (userMessageQueue) {
        xQueueReceive(userMessageQueue, &msg, 0);
    }
    return msg;
}

int UserInterface :: keymapper(int c, keymap_options_t map)
{
    if ((navmode == 1) && (map != e_keymap_monitor)) { // WASD cursors enabled
        if (c >= 'A' && c <= 'Z') {
            c |= 0x20; // make uppercase lowercase
        } else {
            switch(c) {
            case 'w': c = KEY_UP; break;
            case 'a': c = KEY_LEFT; break;
            case 's': c = KEY_DOWN; break;
            case 'd': c = KEY_RIGHT; break;
            }
        }
    }
    const char *layout = interfaceStyle()->function_keys; // F1, F3, F5, F7
    char action = 0;
    switch(c) {
    case KEY_F1: action = layout[0]; break;
    case KEY_F3: action = layout[1]; break;
    case KEY_F5: action = layout[2]; break;
    case KEY_F7: action = layout[3]; break;
    case KEY_F2: c = KEY_CONFIG; break;
    case KEY_F4: c = KEY_SYSINFO; break;
    case KEY_F6: c = KEY_SEARCH; break;
    }
    switch(action) {
    case 'T': c = KEY_TASKS; break;
    case 'U': c = KEY_PAGEUP; break;
    case 'D': c = KEY_PAGEDOWN; break;
    case 'H': c = KEY_HELP; break;
    }
    return c;
}

const char *UserInterface :: function_key_for(int action) const
{
    static const int keys[] = { KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8 };
    static const char *const names[] = { "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8" };

    for (unsigned int i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        if (const_cast<UserInterface *>(this)->keymapper(keys[i], e_keymap_default) == action) {
            return names[i];
        }
    }
    return "";
}

void UserInterface :: help()
{
    const InterfaceStyle *style = interfaceStyle();
    mstring helptext(helptext_navigation);
    helptext += style->help_function_keys;
    helptext += helptext_f2_f4;
#ifndef RECOVERYAPP
    helptext += "F6:         ";
    helptext += style->help_search;
    helptext += "\n";
#endif
    helptext += helptext_rest;
    run_editor(helptext.c_str(), helptext.length());
}

#define JSON_GET(j, name) \
    ((j && (j->type() == eObject)) ? ((JSON_Object*) j)->get(name) : NULL)

#define JSON_GET_STRING(obj, name, s) \
    j = JSON_GET(obj, name); \
    if (j && (j->type() == eString)) \
        s = strdup(((JSON_String*) j)->get_string());

#define JSON_GET_INTEGER(obj, name, v, mask) \
    j = JSON_GET(obj, name); \
    if (j && (j->type() == eInteger)) \
        v = ((JSON_Integer*) j)->get_value() & mask;

char* unescape_unicode(char *str) {
    char *src = str, *dst = str;

    while (*src) {
        if (*src == '\\' && *(src + 1) == 'u') {
            char *p = src + 2;
            unsigned int val = 0, digits = 0;

            // Read exactly 4 hex digits
            while (digits < 4) {
                char c = *p++;
                if (c >= '0' && c <= '9') val = (val << 4) + (c - '0');
                else if (c >= 'a' && c <= 'f') val = (val << 4) + (c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') val = (val << 4) + (c - 'A' + 10);
                else break;
                digits++;
            }

            if ((digits == 4)&&(val <= 0xFF)) {
                *dst++ = (char)(val & 0xFF);
                src = p;
                continue;
            }
        }

        // Normal character
        *dst++ = *src++;
    }

    *dst = '\0';
    return str;
}

// What branding.json set for the title. The file is read once: the first user
// interface loads it, the later ones (every telnet connection makes one) take
// their title from here. The colour schemes it sets are in shared tables anyway.
static bool  branding_loaded = false;
static char *branding_title[2] = { NULL, NULL };
static int   branding_color[2] = { -1, -1 };

void UserInterface :: customize()
{
#ifndef RECOVERYAPP
    const char* branding_directory = "/Flash/config";

    if (branding_loaded) {
        for (int i=0; i < 2; i++) {
            if (branding_title[i])
                logo_title[i] = branding_title[i];
            if (branding_color[i] >= 0)
                logo_color[i] = branding_color[i];
        }
        return;
    }

    ConfigManager *cm = ConfigManager :: getConfigManager();
    if (cm->get_safe_mode())
        return;

    branding_loaded = true;

    printf("Checking device branding config...\n");
    FileManager *fm = FileManager::getFileManager();
    size_t bufferSize = 4096;
    char* jsonText = (char*) malloc(bufferSize);
    if (!jsonText)
        return;

    uint32_t jsonTextSize=0;
    JSON *obj = NULL;
    FRESULT fres = fm->load_file(branding_directory, "branding.json", (uint8_t*) jsonText, bufferSize, &jsonTextSize);

    if ((fres != 0)||(jsonTextSize == 0)) {
        free(jsonText);
        return;
    }

    // A \u00XX in a title is one character of the screen, which unescape_unicode() makes
    convert_text_to_json_objects(jsonText, (size_t) jsonTextSize, 1024, &obj, JSON_RAW_STRINGS);
    if (!obj) {
        free(jsonText);
        return ;
    }

    JSON* j = JSON_GET(obj, "logo");
    JSON* t = JSON_GET(j, "title");
    JSON_List* l = (t && (t->type() == eList)) ? (JSON_List*) t : NULL;
    // The file is user supplied: never take more entries than the tables hold
    const int max_titles  = sizeof(logo_title) / sizeof(logo_title[0]);
    const int max_colors  = sizeof(logo_color) / sizeof(logo_color[0]);
#if U64 == 2
    const int max_schemes = SCHEME_STANDARD_BLUE; // the six schemes the file could always set
#else
    const int max_schemes = (sizeof(schemes) / sizeof(schemes[0]) < sizeof(colors) / sizeof(colors[0])) ?
                            (sizeof(schemes) / sizeof(schemes[0])) : (sizeof(colors) / sizeof(colors[0]));
#endif

    for (int i=0;(l && (i < l->get_num_elements()) && (i < max_titles));i++) {
        JSON* e = (*l)[i];
        if (e && (e->type() == eString)) {
            logo_title[i] = strdup(((JSON_String*) e)->get_string());
            unescape_unicode(logo_title[i]);
            branding_title[i] = logo_title[i];
        }
    }

    t = JSON_GET(j, "color");
    l = (t && (t->type() == eList)) ? (JSON_List*) t : NULL;
    for (int i=0;(l && (i < l->get_num_elements()) && (i < max_colors));i++) {
        JSON* e = (*l)[i];
        if (e && (e->type() == eInteger)) {
            logo_color[i] = ((JSON_Integer*) e)->get_value();
            branding_color[i] = logo_color[i];
        }
    }

    JSON* colorJson = JSON_GET(obj, "color-schemes");
    l = (colorJson && (colorJson->type() == eList)) ? (JSON_List*) colorJson : NULL;
    if (l) {
        for (int i=0;(i<l->get_num_elements()) && (i < max_schemes);i++) {
            JSON* e = (*l)[i];
            if (e && (e->type()==eObject)) {
                JSON_GET_STRING( e, "name",         colors[i]);
                JSON_GET_INTEGER(e, "border",       schemes[i].border,       0xf);
                JSON_GET_INTEGER(e, "background",   schemes[i].background,   0xf);
                JSON_GET_INTEGER(e, "foreground",   schemes[i].foreground,   0xf);
                JSON_GET_INTEGER(e, "selected",     schemes[i].selected,     0xf);
                JSON_GET_INTEGER(e, "selected_bg",  schemes[i].selected_bg,  0xf);
                JSON_GET_INTEGER(e, "selected_rev", schemes[i].selected_rev, 0xf);
#if U64 == 2
                if (i == SCHEME_C128 && JSON_GET(e, "selected_rev")) {
                    c128_rev_from_file = true;
                }
#endif

                // fg/bg must not be identical, otherwise use defaults
                if (schemes[i].background == schemes[i].foreground) {
                    schemes[i].background = 14;
                    schemes[i].foreground = 1;
                }
                if (schemes[i].selected == schemes[i].selected_bg) {
                    schemes[i].background = 1;
                    schemes[i].foreground = 14;
                }
                // selected must not match inverse of normal colors
                if ((schemes[i].selected == schemes[i].background)&&
                    (schemes[i].selected_bg == schemes[i].foreground)) {
                    schemes[i].selected    = schemes[i].foreground;
                    schemes[i].selected_bg = schemes[i].background;
                }
            }
        }
    }

    delete obj;
    free(jsonText);
#endif
}

// Heap figures. The firmware allocates from the FreeRTOS heap, which
// mallinfo() knows nothing about (it reports zero); ask FreeRTOS instead.
static void get_heap_figures(uint32_t &allocated, uint32_t &available)
{
#if !defined(RUNS_ON_PC) && defined(configTOTAL_HEAP_SIZE)
    available = (uint32_t)xPortGetFreeHeapSize();
    allocated = (uint32_t)configTOTAL_HEAP_SIZE - available;
#else
    struct mallinfo mi = mallinfo();
    allocated = (uint32_t)mi.uordblks;
    available = (uint32_t)mi.fordblks;
#endif
}

void UserInterface :: show_heap_info()
{
    if (!heap_info)
        return;
    // Show heap information, just overwrite the status line.
    // Simple solution to help with leak hunting...
    screen->move_cursor(0, screen->get_size_y()-1);
    uint32_t allocated, available;
    get_heap_figures(allocated, available);
    char buffer[80];
    sprintf(buffer, "\er\033\035heap: alloc=%-7u, avail=%-7u\e1 ",
            allocated, available);
    screen->output(buffer);
}
