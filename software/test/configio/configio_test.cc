/*
 * configio_test.cc
 *
 * Host unit tests for the .cfg save/load rules in ConfigIO.
 *
 * Two behaviours are covered here because neither can be reached from the
 * device test harness:
 *
 *   1. Which stores are written to a .cfg file. Stores backed by a device
 *      rather than by an Ultimate flash page (the SID replacements) have to be
 *      written; the RTC store has to stay out. On real hardware a SID
 *      replacement store only exists when such a cartridge is plugged in, so
 *      the rule itself can only be proven here, where a page-less store can
 *      simply be constructed.
 *
 *   2. What an unknown item or store in a .cfg does. Loading a file written by
 *      a machine with different hardware is the normal case for this, and it
 *      must warn rather than fail: the warning goes to stdout, which the
 *      firmware routes to syslog.
 *
 *   3. An enum listed in its own order (ConfigItem::setListOrder). The menu,
 *      the +/- keys and REST follow the list order, while the value that is
 *      stored, and the label a .cfg names, stay those of the enum.
 *
 *   4. The colour schemes have other names in a build with the other
 *      BRANDING. Both sets are read; the item's own names come first.
 *
 *   5. A value of any length is saved whole. The line buffer once held 64
 *      bytes, which a long home directory overran.
 */

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "configio.h"
#include "file.h"
#include "stream_textlog.h"
#include "branding.h"

static int checks = 0;
static int failures = 0;

static void check(bool ok, const char *what)
{
    checks++;
    if (ok) {
        printf("ok   %s\n", what);
    } else {
        failures++;
        printf("FAIL %s\n", what);
    }
}

/* A File that lives in memory, so the tests never touch a filesystem. */
class MemFile : public File
{
    char buffer[4096];
    uint32_t length;
    uint32_t pos;
public:
    MemFile() : File(NULL), length(0), pos(0) { buffer[0] = 0; }

    void load(const char *text)
    {
        length = (uint32_t)strlen(text);
        if (length > sizeof(buffer) - 1) {
            length = sizeof(buffer) - 1;
        }
        memcpy(buffer, text, length);
        buffer[length] = 0;
        pos = 0;
    }

    const char *text()
    {
        buffer[length] = 0;
        return buffer;
    }

    FRESULT read(void *dest, uint32_t len, uint32_t *transferred) override
    {
        uint32_t avail = length - pos;
        if (len > avail) {
            len = avail;
        }
        memcpy(dest, buffer + pos, len);
        pos += len;
        *transferred = len;
        return FR_OK;
    }

    FRESULT write(const void *src, uint32_t len, uint32_t *transferred) override
    {
        if (length + len > sizeof(buffer) - 1) {
            len = sizeof(buffer) - 1 - length;
        }
        memcpy(buffer + length, src, len);
        length += len;
        *transferred = len;
        return FR_OK;
    }
};

/* Stands in for the RTC store: page-less, but deliberately not saved. */
class ExcludedStore : public ConfigStore
{
public:
    ExcludedStore(const char *name, t_cfg_definition *defs)
        : ConfigStore(NULL, name, defs, NULL) { }
    bool save_to_cfg_file(void) override { return false; }
};

static const char *chips[] = { "6581", "8580" };

static const char *listed[] = { "Zero", "One", "Two", "Three" };
static const uint8_t listed_order[] = { 2, 0, 3, 1 };

static t_cfg_definition order_defs[] = {
    { 0x01, CFG_TYPE_ENUM,  "Listed", "%s", listed, 0, 3, 0 },
    { 0x02, CFG_TYPE_ENUM,  "From One", "%s", listed, 1, 3, 1 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };

/* Real ARMSID enum labels. They carry leading spaces so the menu can right
   align them, and one contains a space in the middle. Both shapes end up in a
   .cfg verbatim, so both have to survive a round trip. */
static const char *filtlow8[] = { "  30", " ~45", " ~70", "  100" };
static const char *filthi8[] = { "12 kHz", "10 kHz", "8 kHz" };

static t_cfg_definition sid_defs[] = {
    { 0x01, CFG_TYPE_ENUM,  "Emulation Mode", "%s", chips, 0, 1, 0 },
    { 0x02, CFG_TYPE_ENUM,  "8580 Lowest Filt Freq", "%s", filtlow8, 0, 3, 0 },
    { 0x03, CFG_TYPE_ENUM,  "8580 Highest Filt Freq", "%s", filthi8, 0, 2, 0 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };

static t_cfg_definition clock_defs[] = {
    { 0x01, CFG_TYPE_VALUE, "Time Zone", "%d", NULL, -12, 12, 0 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };

/* As in userinterface.cc: the six schemes of the C64 Ultimate, then one more. Not const, because
   branding.json changes the names. */
static const char *own_schemes[] = { BRAND_SCHEME_NAMES };
static const char *other_schemes[] = { OTHER_SCHEME_NAMES };
static const char *schemes[] = { BRAND_SCHEME_NAMES, "Standard Blue" };
static const char *short_schemes[] = { "Standard Blue", "Ultimate Black", "C128 Style" };

static t_cfg_definition scheme_defs[] = {
    { 0x01, CFG_TYPE_ENUM,  "Color Scheme", "%s", schemes, 0, 6, 1 },
    { 0x02, CFG_TYPE_ENUM,  "Other Item", "%s", schemes, 0, 6, 1 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };

static t_cfg_definition short_defs[] = {
    { 0x01, CFG_TYPE_ENUM,  "Color Scheme", "%s", short_schemes, 0, 2, 1 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };

/* Loads one line into a store whose item 1 holds 'before'; returns what it holds after that. */
static int load_choice(ConfigStore *st, const char *item, const char *value, int before, bool *ok, StreamTextLog *log)
{
    char text[120];
    sprintf(text, "[%s]\n%s=%s\n", st->get_store_name(), item, value);
    MemFile in;
    in.load(text);
    st->set_value(0x01, before);
    *ok = ConfigIO::S_read_from_file(&in, log);
    return st->get_value(0x01);
}

static bool contains(const char *haystack, const char *needle)
{
    return strstr(haystack, needle) != NULL;
}

int main(int argc, char **argv)
{
    ConfigManager *cm = ConfigManager::getConfigManager();

    /* A SID replacement store: no flash page, but it must be saved. */
    ConfigStore *sid = new ConfigStore(NULL, "SID Socket 1: PDsid", sid_defs, NULL);
    cm->add_custom_store(sid);

    /* The RTC store: no flash page, and it must not be saved. */
    ExcludedStore *clock = new ExcludedStore("Clock Settings", clock_defs);
    cm->add_custom_store(clock);

    printf("-- which stores reach a .cfg file\n");
    MemFile out;
    ConfigIO::S_write_to_file(&out);
    const char *written = out.text();

    check(contains(written, "[SID Socket 1: PDsid]"),
          "a page-less SID store is written to the .cfg");
    check(contains(written, "Emulation Mode=6581"),
          "the SID store's item is written with its value");
    check(!contains(written, "[Clock Settings]"),
          "a store that opts out is kept out of the .cfg");

    printf("-- reading a .cfg back\n");
    sid->set_value(0x01, 1); // 8580, so the read below has something to change
    check(sid->get_value(0x01) == 1, "precondition: the SID store reads 8580");

    MemFile in;
    StreamTextLog log(4096);
    in.load("[SID Socket 1: PDsid]\nEmulation Mode=6581\n\n");
    bool ok = ConfigIO::S_read_from_file(&in, &log);
    check(ok, "a well-formed .cfg loads without error");
    check(sid->get_value(0x01) == 0, "the value from the file is applied to the store");

    printf("-- enum labels with spaces survive a round trip\n");
    /* An ARMSID writes "8580 Lowest Filt Freq= ~45" into a .cfg, padding and
       all. The padding is written verbatim and read back as the same choice,
       including a label whose own name contains spaces. */
    sid->set_value(0x02, 1);   // " ~45"
    sid->set_value(0x03, 0);   // "12 kHz"
    MemFile pad;
    ConfigIO::S_write_to_file(&pad);
    check(contains(pad.text(), "8580 Lowest Filt Freq= ~45"),
          "a padded enum label is written with its spaces intact");
    check(contains(pad.text(), "8580 Highest Filt Freq=12 kHz"),
          "an enum label containing a space is written whole");

    sid->set_value(0x02, 0);
    sid->set_value(0x03, 2);
    MemFile padback;
    StreamTextLog logpad(4096);
    padback.load("[SID Socket 1: PDsid]\n8580 Lowest Filt Freq= ~45\n"
                 "8580 Highest Filt Freq=12 kHz\n\n");
    check(ConfigIO::S_read_from_file(&padback, &logpad),
          "reading those values back is not an error");
    check(sid->get_value(0x02) == 1, "the padded label is matched exactly");
    check(sid->get_value(0x03) == 0, "the label with an inner space is matched");

    printf("-- a hand-edited file may space things how it likes\n");
    /* Nobody types the menu's alignment padding. "8580 Lowest Filt Freq=30" is
       what a person writes for the choice the firmware spells "  30", and it
       used to be rejected as an invalid choice. */
    sid->set_value(0x02, 3);
    sid->set_value(0x03, 2);
    sid->set_value(0x01, 0);
    MemFile hand;
    StreamTextLog log_hand(4096);
    hand.load("[SID Socket 1: PDsid]\n"
              "8580 Lowest Filt Freq=30\n"          /* label is "  30" */
              "8580 Highest Filt Freq=  12 kHz  \n" /* inner space kept */
              "  Emulation Mode  =  8580  \n"       /* spaces around both */
              "\n");
    check(ConfigIO::S_read_from_file(&hand, &log_hand),
          "a hand-spaced file loads without error");
    check(sid->get_value(0x02) == 0, "an unpadded value matches a padded label");
    check(sid->get_value(0x03) == 0, "outer spaces are ignored, the inner one is not");
    check(sid->get_value(0x01) == 1, "a padded item name finds its item");

    printf("-- tolerance is not laxity\n");
    sid->set_value(0x02, 1);
    MemFile bogus;
    StreamTextLog log_bogus(4096);
    bogus.load("[SID Socket 1: PDsid]\n8580 Lowest Filt Freq=31\n\n");
    check(!ConfigIO::S_read_from_file(&bogus, &log_bogus),
          "a value that is not a choice is still an error");
    check(sid->get_value(0x02) == 1, "and the store keeps its previous value");

    printf("-- an unknown item is a warning, not a failure\n");
    MemFile unknown_item;
    StreamTextLog log2(4096);
    unknown_item.load("[SID Socket 1: PDsid]\nFilter Strength=7\nEmulation Mode=8580\n\n");
    ok = ConfigIO::S_read_from_file(&unknown_item, &log2);
    check(ok, "an unknown item does not fail the load");
    check(sid->get_value(0x01) == 1,
          "items after the unknown one are still applied");

    printf("-- an unknown store is a warning, not a failure\n");
    MemFile unknown_store;
    StreamTextLog log3(4096);
    unknown_store.load("[SID Socket 2: PDsid]\nEmulation Mode=6581\n\n");
    ok = ConfigIO::S_read_from_file(&unknown_store, &log3);
    check(ok, "a store this machine does not have does not fail the load");
    check(sid->get_value(0x01) == 1, "an unknown store does not touch another store");

    printf("-- a malformed file is still an error\n");
    MemFile broken;
    StreamTextLog log4(4096);
    broken.load("[SID Socket 1: PDsid]\nEmulation Mode\n\n");
    ok = ConfigIO::S_read_from_file(&broken, &log4);
    check(!ok, "a line with no '=' is reported as an error");

    MemFile orphan;
    StreamTextLog log5(4096);
    orphan.load("Emulation Mode=6581\n\n");
    ok = ConfigIO::S_read_from_file(&orphan, &log5);
    check(!ok, "an item outside any store is reported as an error");

    printf("-- an enum listed in its own order\n");
    ConfigStore *ordered = new ConfigStore(NULL, "Ordered", order_defs, NULL);
    cm->add_custom_store(ordered);
    ConfigItem *item = ordered->find_item(0x01);
    item->setListOrder(listed_order);

    IndexedList<ConfigSetting *> choices(4, NULL);
    item->fetch_possible_settings(choices);
    check(choices.get_elements() == 4 && !strcmp(choices[0]->setting_name.c_str(), "Two") &&
          !strcmp(choices[3]->setting_name.c_str(), "One"),
          "the choices are listed in the list order");
    check(choices[0]->setting_index == 2 && choices[3]->setting_index == 1,
          "each listed choice still selects its own enum value");
    check(item->listPosition(2) == 0 && item->listPosition(1) == 3,
          "a value's position is its place in the list order");

    item->setValue(2);
    item->next(1);
    check(item->getValue() == 0, "+ steps to the next value in the list order");
    item->next(1);
    item->previous(1);
    check(item->getValue() == 0, "- steps back in the list order");
    item->setValue(1);
    item->next(1);
    check(item->getValue() == 2, "+ on the last listed value wraps to the first");
    item->previous(1);
    check(item->getValue() == 1, "- on the first listed value wraps to the last");
    item->setValue(2);
    item->next(5);
    check(item->getValue() == 0, "a step larger than the list wraps around it");
    item->setValue(2);
    item->previous(5);
    check(item->getValue() == 1, "a large step back wraps around it too");
    item->setValue(2);
    item->next(-1);
    check(item->getValue() == 1, "a negative step moves back in the list order");

    item->setValue(3);
    MemFile listed_out;
    ConfigIO::S_write_to_file(&listed_out);
    check(contains(listed_out.text(), "Listed=Three"),
          "a .cfg names the selected label, whatever the list order");
    MemFile listed_in;
    StreamTextLog log6(4096);
    listed_in.load("[Ordered]\nListed=One\n\n");
    check(ConfigIO::S_read_from_file(&listed_in, &log6) && item->getValue() == 1,
          "reading a .cfg selects the label's enum value, not a list position");

    item->setListOrder(NULL);
    item->setValue(1);
    item->next(1);
    check(item->getValue() == 2, "without a list order, + still steps in value order");

    /* An enum whose values start at 1 and that has no list order: listed,
       stepped and positioned exactly as by value. */
    ConfigItem *from_one = ordered->find_item(0x02);
    IndexedList<ConfigSetting *> plain(4, NULL);
    from_one->fetch_possible_settings(plain);
    check(plain.get_elements() == 3 && plain[0]->setting_index == 1 && plain[2]->setting_index == 3 &&
          !strcmp(plain[0]->setting_name.c_str(), "One"),
          "an enum from 1 without a list order lists its values in value order");
    check(from_one->listPosition(1) == 0 && from_one->listPosition(3) == 2,
          "its positions count from its minimum");
    from_one->setValue(3);
    from_one->next(1);
    check(from_one->getValue() == 1, "+ wraps from its maximum to its minimum");
    from_one->previous(1);
    check(from_one->getValue() == 3, "- wraps from its minimum to its maximum");

    printf("-- values of an enum that are held back\n");
    from_one->setValue(3); // Three, the last one; the default is not the last
    from_one->holdBack(1);
    int def = (int)from_one->definition->def;
    check(from_one->getValue() == 3 && from_one->valueInUse() == def,
          "a stored value that is held back stays stored, and the default counts");
    char shown_as[48];
    check(strstr(from_one->get_display_string(shown_as, 38, 0, 0), from_one->definition->items[def]) != NULL,
          "the menu shows the default for it");
    IndexedList<ConfigSetting *> fewer(4, NULL);
    from_one->fetch_possible_settings(fewer);
    check(fewer.get_elements() == 2 && fewer[1]->setting_index == 2, "the menu does not offer it");
    MemFile held_out;
    ConfigIO::S_write_to_file(&held_out);
    check(contains(held_out.text(), "=Three"), "a .cfg gets the stored value");
    from_one->holdBack(0);
    check(from_one->valueInUse() == 3, "it counts again when it is no longer held back");
    from_one->holdBack(1);
    from_one->setValue(2);
    from_one->next(1);
    check(from_one->getValue() == 1, "+ steps over a value that is held back");
    from_one->previous(1);
    check(from_one->getValue() == 2, "and so does -");
    from_one->holdBack(0);

    printf("-- an item that holds what was detected is not set from a file\n");
    ConfigItem *chip = sid->find_item(0x01);
    chip->setValue(1); // 8580 found
    chip->setDetected(true);
    MemFile other_machine;
    StreamTextLog log_det(4096);
    other_machine.load("[SID Socket 1: PDsid]\nEmulation Mode=6581\n8580 Lowest Filt Freq= ~70\n\n");
    ok = ConfigIO::S_read_from_file(&other_machine, &log_det);
    check(ok, "a file that names another value for it still loads");
    check(sid->get_value(0x01) == 1, "the detected value stands");
    check(sid->get_value(0x02) == 2, "the items after it are applied");
    check(contains(log_det.getText(), "Emulation Mode"), "the log names the ignored line");
    MemFile same_machine;
    StreamTextLog log_same(4096);
    same_machine.load("[SID Socket 1: PDsid]\nEmulation Mode=8580\n\n");
    ok = ConfigIO::S_read_from_file(&same_machine, &log_same);
    check(ok && (log_same.getLength() == 0), "the value it already has is passed over without a word");
    check(chip->holds("8580") && chip->holds(" 8580 ") && !chip->holds("6581") && !chip->holds(""),
          "holds() compares with the value the item has");
    chip->setDetected(false);

    {
        printf("-- a text value longer than its settings row\n");
        static t_cfg_definition home_defs[] = {
            { 0x01, CFG_TYPE_STRING, "Home Directory", "%s", NULL, 0, 79, (long int)"" },
            { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 }
        };
        ConfigStore *home = new ConfigStore(NULL, "Home", home_defs, NULL);
        cm->add_custom_store(home);
        char long_path[80];
        memset(long_path, 'x', sizeof(long_path) - 1);
        memcpy(long_path, "/USB0/", 6);
        long_path[79] = 0;
        home->set_string(0x01, long_path);
        // A 38-column row takes 41 bytes; guard the bytes around it.
        char row[41 + 2 * 64];
        memset(row, 'G', sizeof(row));
        home->find_item(0x01)->get_display_string(row + 64, 38, 1, 2);
        bool guarded = true;
        for (int i = 0; i < 64; i++) {
            guarded = guarded && (row[i] == 'G') && (row[64 + 41 + i] == 'G');
        }
        check(guarded, "a 79-character value is drawn inside the row buffer");
        check(!strncmp(row + 64, "Home Directory ", 15), "the item name stays readable beside a long value");
        check(contains(row + 64, "/USB0/xxxxxxxxxxxxxx...") && (strlen(row + 64) == 40),
              "a long value is cut to the row and ends in \"...\"");
        home->set_string(0x01, "/USB0/games");
        memset(row, 'G', sizeof(row));
        home->find_item(0x01)->get_display_string(row + 64, 38, 1, 2);
        check(contains(row + 64, "/USB0/games") && !contains(row + 64, "..."), "a value that fits is shown whole");

        printf("-- a .cfg line longer than the reader's buffer\n");
        StreamTextLog long_log(4096);
        char oversized[512];
        memset(oversized, 'x', 400);
        strcpy(oversized + 400, "\n[Home]\nHome Directory=/Temp/ok\n");
        MemFile oversized_in;
        oversized_in.load(oversized);
        check(!ConfigIO::S_read_from_file(&oversized_in, &long_log), "an oversized CFG line is rejected");
        check(contains(long_log.getText(), "Line 1: Line too long."), "the log names the line");
        check(!strcmp(home->get_string(0x01), "/Temp/ok"), "the line after an oversized CFG line is read intact");

        char oversized_last[512];
        strcpy(oversized_last, "[Home]\n");
        memset(oversized_last + 7, 'x', 400);
        oversized_last[407] = 0;
        MemFile oversized_last_in;
        oversized_last_in.load(oversized_last);
        check(!ConfigIO::S_read_from_file(&oversized_last_in, &long_log), "an oversized last line without a line end is rejected");

        char oversized_header[512];
        strcpy(oversized_header, "[Home]\nHome Directory=/Temp/kept\n[");
        int header_at = strlen(oversized_header);
        memset(oversized_header + header_at, 'x', 400);
        strcpy(oversized_header + header_at + 400, "]\nHome Directory=/Temp/other\n");
        MemFile oversized_header_in;
        oversized_header_in.load(oversized_header);
        check(!ConfigIO::S_read_from_file(&oversized_header_in, &long_log), "an oversized store header is rejected");
        check(!strcmp(home->get_string(0x01), "/Temp/kept"), "items after an oversized store header stay out of the previous store");

        // 319 characters is the longest line the buffer holds
        char longest[400];
        strcpy(longest, "[Home]\n");
        memset(longest + 7, ' ', 319);
        memcpy(longest + 7, "Home Directory=/Temp/fits", 25);
        strcpy(longest + 7 + 319, "\n");
        MemFile longest_in;
        StreamTextLog fits_log(4096);
        longest_in.load(longest);
        check(ConfigIO::S_read_from_file(&longest_in, &fits_log) && !strncmp(home->get_string(0x01), "/Temp/fits", 10),
              "a line of 319 characters is still read");

        char one_more[400];
        strcpy(one_more, "[Home]\n");
        memset(one_more + 7, ' ', 320);
        memcpy(one_more + 7, "Home Directory=/Temp/toolong", 28);
        strcpy(one_more + 7 + 320, "\n");
        MemFile one_more_in;
        StreamTextLog one_more_log(4096);
        one_more_in.load(one_more);
        check(!ConfigIO::S_read_from_file(&one_more_in, &one_more_log) && contains(one_more_log.getText(), "Line 2: Line too long.")
              && !strncmp(home->get_string(0x01), "/Temp/fits", 10), "a line of 320 characters is skipped");

        // What a later firmware saves: an item this one lacks, with a 255-character value.
        char newer[400];
        strcpy(newer, "[Home]\nPartition config file=");
        int newer_at = strlen(newer);
        memset(newer + newer_at, 'p', 255);
        strcpy(newer + newer_at + 255, "\nHome Directory=/Temp/after\n");
        MemFile newer_in;
        StreamTextLog newer_log(4096);
        newer_in.load(newer);
        check(ConfigIO::S_read_from_file(&newer_in, &newer_log), "a 255-character value of an item this firmware lacks is no error");
        check(contains(newer_log.getText(), "Line 2: Item 'Partition config file' not found in this store [Home]; ignored.")
              && !contains(newer_log.getText(), "too long"), "the log names it as an unknown item, not as a long line");
        check(!strcmp(home->get_string(0x01), "/Temp/after"), "and the line after it is applied");

        char full[120];
        strcpy(full, "[Home]\nHome Directory=");
        memset(full + 22, 'z', 90);
        strcpy(full + 112, "\n");
        MemFile full_in;
        full_in.load(full);
        ConfigIO::S_read_from_file(&full_in, &fits_log);
        check(strlen(home->get_string(0x01)) == 79, "a value longer than the item is cut to the item's length and terminated");
    }

    printf("-- upstream's checks of long paths and long lines\n");
    static t_cfg_definition path_defs[] = {
        { 0x01, CFG_TYPE_STRING, "Partition config file", "%s", NULL, 0, 255, (long int)"" },
        { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 }
    };
    ConfigStore *paths = new ConfigStore(NULL, "Paths", path_defs, NULL);
    cm->add_custom_store(paths);
    char path[256];
    memset(path, 'x', sizeof(path) - 1);
    memcpy(path, "/USB0/", 6);
    memcpy(path + 251, ".ipr", 5);
    paths->set_string(0x01, path);
    MemFile path_out;
    ConfigIO::S_write_to_file(&path_out);
    check(contains(path_out.text(), path), "a 255-character path is saved intact");
    paths->set_string(0x01, "");
    MemFile path_in;
    path_in.load(path_out.text());
    StreamTextLog path_log(4096);
    check(ConfigIO::S_read_from_file(&path_in, &path_log), "a long path .cfg loads");
    check(!strcmp(paths->get_string(0x01), path), "a 255-character path survives a .cfg round trip");

    // The menu draws a 38-column row into a 96-byte buffer; guard the bytes around it.
    char row[96 + 2 * 64];
    memset(row, 'G', sizeof(row));
    paths->find_item(0x01)->get_display_string(row + 64, 38, 1, 2);
    bool guarded = true;
    for (int i = 0; i < 64; i++) {
        guarded = guarded && (row[i] == 'G') && (row[64 + 96 + i] == 'G');
    }
    check(guarded, "a 255-character value is drawn inside the row buffer");
    check(!strncmp(row + 64, "Partition config file ", 22), "the item name stays readable beside a long value");
    check(contains(row + 64, "/USB0/xxxxxxx...") && (strlen(row + 64) == 40),
          "a long value is cut to the row and ends in \"...\"");
    paths->set_string(0x01, "");
    memset(row, 'G', sizeof(row));
    check(!contains(paths->find_item(0x01)->get_display_string(row + 64, 21, 1, 2), "..."),
          "an empty value is not shown as cut when the name fills the row");

    // The allocator hands this block back as the fresh item's string, so its last byte is not 0.
    char *used = new char[256];
    memset(used, 'x', 256);
    delete[] used;
    ConfigStore *fresh_paths = new ConfigStore(NULL, "FreshPaths", path_defs, NULL);
    cm->add_custom_store(fresh_paths);
    char fresh_text[320];
    sprintf(fresh_text, "[FreshPaths]\nPartition config file=%s\n", path);
    MemFile fresh_in;
    fresh_in.load(fresh_text);
    check(ConfigIO::S_read_from_file(&fresh_in, &path_log), "a maximum-length path loads into a fresh store");
    check(!strcmp(fresh_paths->get_string(0x01), path), "a maximum-length path is null-terminated");

    char oversized[512];
    memset(oversized, 'x', 400);
    strcpy(oversized + 400, "\n[Paths]\nPartition config file=/Temp/ok.ipr\n");
    MemFile oversized_in;
    oversized_in.load(oversized);
    check(!ConfigIO::S_read_from_file(&oversized_in, &path_log), "an oversized CFG line is rejected");
    check(!strcmp(paths->get_string(0x01), "/Temp/ok.ipr"), "the line after an oversized CFG line is read intact");

    char oversized_last[512];
    strcpy(oversized_last, "[Paths]\n");
    memset(oversized_last + 8, 'x', 400);
    oversized_last[408] = 0;
    MemFile oversized_last_in;
    oversized_last_in.load(oversized_last);
    check(!ConfigIO::S_read_from_file(&oversized_last_in, &path_log), "an oversized last line without a line end is rejected");

    char oversized_header[512];
    strcpy(oversized_header, "[Paths]\nPartition config file=/Temp/kept.ipr\n[");
    memset(oversized_header + strlen(oversized_header), 'x', 400);
    strcpy(oversized_header + 446, "]\nPartition config file=/Temp/other.ipr\n");
    MemFile oversized_header_in;
    oversized_header_in.load(oversized_header);
    check(!ConfigIO::S_read_from_file(&oversized_header_in, &path_log), "an oversized store header is rejected");
    check(!strcmp(paths->get_string(0x01), "/Temp/kept.ipr"), "items after an oversized store header stay out of the previous store");

    StreamTextLog name_log(4096);
    MemFile long_name_in;
    long_name_in.load("[Paths]\nyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy\n");
    check(!ConfigIO::S_read_from_file(&long_name_in, &name_log), "a long line without '=' is rejected");
    check(contains(name_log.getText(), "item 'yyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyyy'."),
          "and the item name in the log stops at 40 characters");

    printf("-- the colour schemes under the names of both builds\n");
    ConfigStore *ui = new ConfigStore(NULL, "Schemes", scheme_defs, NULL);
    cm->add_custom_store(ui);
    ConfigStore *small = new ConfigStore(NULL, "Short Schemes", short_defs, NULL);
    cm->add_custom_store(small);
    for (int i = 0; i < 6; i++) {
        char what[100];
        StreamTextLog scheme_log(1024);
        bool read_ok;
        int got = load_choice(ui, "Color Scheme", other_schemes[i], 6, &read_ok, &scheme_log);
        sprintf(what, "'%s' in a .cfg gives scheme %d, without an error line", other_schemes[i], i);
        check(read_ok && (got == i) && (scheme_log.getLength() == 0), what);
        sprintf(what, "'%s' over REST gives scheme %d", other_schemes[i], i);
        check(ConfigIO::S_find_choice(&scheme_defs[0], other_schemes[i], false) == i, what);
        got = load_choice(ui, "Color Scheme", own_schemes[i], 6, &read_ok, &scheme_log);
        sprintf(what, "'%s', the build's own name, still gives scheme %d", own_schemes[i], i);
        check(read_ok && (got == i) && (ConfigIO::S_find_choice(&scheme_defs[0], own_schemes[i], false) == i), what);
    }
#if !BRANDING
    check((ConfigIO::S_find_choice(&scheme_defs[0], "Commodore Blue", false) == 0) &&
          (ConfigIO::S_find_choice(&scheme_defs[0], "Commodore 1", false) == 2) &&
          (ConfigIO::S_find_choice(&scheme_defs[0], "Commodore 2", false) == 3) &&
          (ConfigIO::S_find_choice(&scheme_defs[0], "Commodore 3", false) == 4) &&
          (ConfigIO::S_find_choice(&scheme_defs[0], "C128 Style", false) == 5), "the five names of official 1.2.1, spelled out");
#endif
    {
        bool read_ok;
        StreamTextLog scheme_log(1024);
        char padded[40];
        sprintf(padded, "  %s ", other_schemes[3]);
        check(load_choice(ui, "Color Scheme", padded, 6, &read_ok, &scheme_log) == 3 && read_ok, "spaces around the other name are ignored in a .cfg");
        check(ConfigIO::S_find_choice(&scheme_defs[0], padded, false) == -1, "but not over REST, as for every other name");
        check(load_choice(ui, "Color Scheme", "No Such Scheme", 6, &read_ok, &scheme_log) == 6 && !read_ok &&
              !strcmp(scheme_log.getText(), "Line 2: Value 'No Such Scheme' is not a valid choice for item Color Scheme\n"),
              "an unknown name gives the same error line as before and changes nothing");
        MemFile saved;
        load_choice(ui, "Color Scheme", other_schemes[0], 6, &read_ok, &scheme_log);
        ConfigIO::S_write_to_file(&saved);
        char line[60];
        sprintf(line, "Color Scheme=%s\n", own_schemes[0]);
        check(contains(saved.text(), line) && !contains(saved.text(), other_schemes[0]), "a .cfg is saved with the build's own name");
        check(ConfigIO::S_find_choice(&scheme_defs[1], other_schemes[0], true) == -1, "no other item takes the other names");
        check(load_choice(small, "Color Scheme", other_schemes[0], 2, &read_ok, &scheme_log) == 2 && !read_ok,
              "a board with a shorter list of schemes does not take them either");

        // branding.json gave scheme 4 the name that scheme 0 has in the other build
        schemes[4] = other_schemes[0];
        check(load_choice(ui, "Color Scheme", other_schemes[0], 6, &read_ok, &scheme_log) == 4 && read_ok &&
              (ConfigIO::S_find_choice(&scheme_defs[0], other_schemes[0], false) == 4), "a renamed scheme wins over the other build's name");
        check(ConfigIO::S_find_choice(&scheme_defs[0], other_schemes[4], false) == 4, "and is still found under the other build's name of its place");
        check(ConfigIO::S_find_choice(&scheme_defs[0], own_schemes[4], false) == -1, "its old own name is unknown, as before");
        schemes[4] = own_schemes[4];
    }

    printf("-- long values are saved whole and load back the same\n");
    {
        // "Page top margin (default is 5)" is the longest item name there is, 79 the longest text.
        static t_cfg_definition long_defs[] = {
            { 0x01, CFG_TYPE_STRING,  "Home Directory", "%s", NULL, 0, 79, (long int)"" },
            { 0x02, CFG_TYPE_STRING,  "Page top margin (default is 5)", "%s", NULL, 0, 79, (long int)"" },
            { 0x03, CFG_TYPE_STRPASS, "Page top margin (default is 6)", "%s", NULL, 0, 79, (long int)"" },
            { 0x04, CFG_TYPE_VALUE,   "Page top margin (default is 7)", "%d", NULL, -2147483647 - 1, 2147483647, 0 },
            { 0x05, CFG_TYPE_ENUM,    "Color Scheme", "%s", schemes, 0, 6, 1 },
            { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 } };
        ConfigStore *longs = new ConfigStore(NULL, "A Store With A Longer Name Than Any", long_defs, NULL);
        cm->add_custom_store(longs);
        char long_path[80];
        memset(long_path, 'x', sizeof(long_path) - 1);
        memcpy(long_path, "/USB0/", 6);
        long_path[79] = 0;
        char scheme_name[201]; // from a branding.json
        memset(scheme_name, 'n', 200);
        scheme_name[200] = 0;
        schemes[2] = scheme_name;
        longs->set_string(0x01, long_path);
        longs->set_string(0x02, long_path);
        longs->set_string(0x03, long_path);
        longs->set_value(0x04, -2147483647 - 1);
        longs->set_value(0x05, 2);
        MemFile long_out;
        ConfigIO::S_write_to_file(&long_out);
        char expected[700];
        sprintf(expected, "[A Store With A Longer Name Than Any]\nHome Directory=%s\nPage top margin (default is 5)=%s\n"
                "Page top margin (default is 6)=%s\nPage top margin (default is 7)=-2147483648\nColor Scheme=%s\n\n",
                long_path, long_path, long_path, scheme_name);
        check(contains(long_out.text(), expected), "every line of the store is written whole");

        unsigned int longest_line = 0;
        for (const char *p = expected; *p; p = strchr(p, '\n') + 1) {
            unsigned int l = (unsigned int)(strchr(p, '\n') - p);
            if ((l > longest_line) && strncmp(p, "Color Scheme", 12)) {
                longest_line = l;
            }
        }
        check(longest_line == 110, "the longest line without a scheme name has 110 characters, the reader takes 319");

        longs->set_string(0x01, "");
        longs->set_string(0x02, "");
        longs->set_string(0x03, "");
        longs->set_value(0x04, 0);
        longs->set_value(0x05, 0);
        MemFile long_in;
        StreamTextLog long_in_log(1024);
        long_in.load(expected);
        check(ConfigIO::S_read_from_file(&long_in, &long_in_log) && (long_in_log.getLength() == 0), "the saved file loads without a word");
        check(!strcmp(longs->get_string(0x01), long_path) && !strcmp(longs->get_string(0x02), long_path) && !strcmp(longs->get_string(0x03), long_path)
              && (longs->get_value(0x04) == -2147483647 - 1) && (longs->get_value(0x05) == 2), "and gives every item the value it had");
        schemes[2] = own_schemes[2];
    }

    printf("\n%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
