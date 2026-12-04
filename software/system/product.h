#ifndef PRODUCT_H
#define PRODUCT_H

#include <stdint.h>

#define PRODUCT_UNKNOWN                0x00
#define PRODUCT_ULTIMATE_II            0x01
#define PRODUCT_ULTIMATE_II_PLUS       0x02
#define PRODUCT_ULTIMATE_II_PLUS_L     0x03
#define PRODUCT_ULTIMATE_64            0x04
#define PRODUCT_ULTIMATE_64_ELITE      0x05
#define PRODUCT_ULTIMATE_64_ELITE_II   0x06

#if U64
const char *getBoardRevision(void);
bool isEliteBoard(void);
#endif

// Board and interface style. Everything that differs between the C64 Ultimate
// and Gideon's Ultimate 64 Elite II asks here.
//  - The board decides hardware matters: drivers, embedded ROMs, the defaults
//    of the settings, product names.
//  - The style decides what is drawn and how keys act. It follows the board
//    unless the "Interface Style" setting says otherwise.
// Only the U64-II build can meet a Commodore board. Every other product is
// Gideon's and has his look; for those the answers are fixed, below.

// One entry per look. The code that draws reads its texts and switches from
// the entry in use.
struct InterfaceStyle {
    bool launcher;                  // start screen: the launcher menu, else the file browser
    bool logo_title;                // two line logo title on the C64 screen
    bool bordered_windows;          // every browser window has a border
    bool rounded_corners;           // window corners
    bool grouped_settings;          // settings menu in the C64U groups, with short page names
    bool search_footer;             // help footer on the search page
    bool search_licence_notice;     // licence notice under the search form
    bool own_telnet_scheme;         // telnet has a colour scheme of its own, else "Ultimate Black"
    uint8_t black_status_color;     // status colour of the "Ultimate Black" scheme
    uint8_t c128_selected_rev;      // selection in reverse video in the 128 scheme
    uint8_t loader_scheme;          // colour scheme of the patch loaders
    const char *function_keys;      // what F1, F3, F5 and F7 do: T action menu, U page up, D page down, H help
    const char *help_function_keys; // the same four keys in the help text
    const char *help_search;        // name of the search in the help text
    const char *help_settings_nav;  // first lines of the settings help
    const char *help_settings_keys; // function keys in the settings help
    const char *help_footer;        // bottom right of a browser window
    const char *dir_entry_format;   // a directory in the file browser
    const char *ftp_name;           // name of the FTP entry in the root
    const char *flash_name;         // description of the flash disk
    const char *machine_tasks;      // heading of the reset and power actions
    const char *mouse_page;         // where the USB mouse settings are
    const char *player_title;       // title line of the SID and MUS players, '#' = left as built
};

// "Ultimate": the look of Gideon's firmware. The C64U entry is in product.cc.
inline const InterfaceStyle *ultimateInterfaceStyle(void)
{
    static const InterfaceStyle style = {
        false,  // launcher
        false,  // logo_title
        false,  // bordered_windows
        false,  // rounded_corners
        false,  // grouped_settings
        false,  // search_footer
        false,  // search_licence_notice
        true,   // own_telnet_scheme
        6,      // black_status_color
        0,      // c128_selected_rev
        6,      // loader_scheme: Standard Blue
        "UHTD",
        "F1:         Page up\n"
        "F3:         Help\n"
        "F5:         Action Menu\n"
        "F7:         Page down\n",
        "Search Assembly64",
        "",
        "F1          Page Up\n"
        "F7          Page Down\n"
        "F3          Show this help text\n",
        "F3=HELP",
        "%#s\eJ %sDIR%c",
        "Ftp",
        "Flash Disk",
        "C64 Machine",
        "Joystick Settings",
        "  *** THE ULTIMATE C-64 ### PLAYER ***  ",
    };
    return &style;
}

#define INTERFACE_STYLE_AUTO     0
#define INTERFACE_STYLE_ULTIMATE 1
#define INTERFACE_STYLE_C64U     2

#if U64 == 2
bool isCommodoreBoard(void);
bool hasBlingBoard(void);            // the light board of the C64 Ultimate
void setInterfaceStyle(int setting); // the stored setting; only the first call counts
const InterfaceStyle *interfaceStyle(void);
#else
inline bool isCommodoreBoard(void) { return false; }
inline bool hasBlingBoard(void) { return false; }
inline void setInterfaceStyle(int) { }
inline const InterfaceStyle *interfaceStyle(void) { return ultimateInterfaceStyle(); }
#endif

uint8_t getProductId();
const char *getProductString();
const char *getProductUpdateName();
const char *getProductApiName();
const char *getProductFamily();
char *getProductVersionString(char *buf, int sz, bool ascii);
char *getProductTitleString(char *buf, int sz, bool ascii);
char *getProductDefaultHostname(char *buf, int sz);
char *getProductUpdateFileExtension();
char *getProductUniqueId();

#endif  // PRODUCT_H
