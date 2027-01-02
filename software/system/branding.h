/*
 * branding.h
 *
 * Texts that carry a trademark, in one place. BRANDING=1 on the make command
 * line gives the Commodore names; the default build uses neutral ones.
 * Only texts shown to the user are switched here. The name in the header of
 * an update file is not: see getProductUpdateName().
 */
#ifndef BRANDING_H
#define BRANDING_H

// The colour schemes of the C64 Ultimate under both names, in the same order. A .cfg file holds the
// name, so each build also reads the names of the other one: ConfigIO::S_find_choice().
#define SCHEME_NAMES_COMMODORE   "Commodore Blue", "Ultimate Black", "Commodore 1", "Commodore 2", "Commodore 3", "C128 Style"
#define SCHEME_NAMES_NEUTRAL     "Retro 64 Blue", "Ultimate Black", "Retro 1", "Retro 2", "Retro 3", "Retro 128 Gray"

#if BRANDING

#define BRAND_PRODUCT_NAME       "C64 Ultimate"
#define BRAND_HOSTNAME           "C64-Ultimate"
#define BRAND_LOGO_TITLE_0       "\x14\x15\x17\e1 COMMODORE 64 "
#define BRAND_LOGO_TITLE_1       "\e6\x18\x16\e2\x19 \eR\e1\x1a ULTIMATE \x1a\er "
#define BRAND_SCHEME_NAMES       SCHEME_NAMES_COMMODORE
#define OTHER_SCHEME_NAMES       SCHEME_NAMES_NEUTRAL
#define BRAND_SEARCH_TITLE       "CommoServe File Search"
#define BRAND_SEARCH_MENU_ITEM   "COMMOSERVE FILE SEARCH"
#define BRAND_SEARCH_SERVER      "CommoServe"
#define BRAND_UPDATER_TITLE      "Commodore 64 Ultimate Updater"
#define BRAND_WRONG_BOARD_TEXT   "\n\eJYou seem to be running this firmware  \n" \
                                 "update on a board that is not from    \n" \
                                 "Commodore. Please download and apply  \n" \
                                 "the appropriate firmware for your     \n" \
                                 "hardware.\n"

#else

#define BRAND_PRODUCT_NAME       "64 Ultimate"
#define BRAND_HOSTNAME           "64-Ultimate"
#define BRAND_LOGO_TITLE_0       "\e2    SIXTY FOUR "
#define BRAND_LOGO_TITLE_1       "  \eR\e1\x1a  ULTIMATE  \x1a\er "
#define BRAND_SCHEME_NAMES       SCHEME_NAMES_NEUTRAL
#define OTHER_SCHEME_NAMES       SCHEME_NAMES_COMMODORE
#define BRAND_SEARCH_TITLE       "Internet File Search"
#define BRAND_SEARCH_MENU_ITEM   "INTERNET FILE SEARCH"
#define BRAND_SEARCH_SERVER      "Commercial Server"
#define BRAND_UPDATER_TITLE      "SIXTY FOUR Ultimate Updater"
#define BRAND_WRONG_BOARD_TEXT   "\n\eJYou seem to be running this firmware  \n" \
                                 "update on a board it was not made     \n" \
                                 "for. Please download and apply the    \n" \
                                 "appropriate firmware for your         \n" \
                                 "hardware.\n"

#endif

// Product name in the header of a .cfw update file. It stays the official
// one whatever the branding, so that official files and files made for the
// official firmware are still accepted.
#define UPDATE_FILE_PRODUCT_NAME     "C64 Ultimate"

#endif /* BRANDING_H */
