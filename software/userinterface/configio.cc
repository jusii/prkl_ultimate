/*
 * configio.cc
 *
 *  Created on: Aug 22, 2019
 *      Author: gideon
 */

#include "configio.h"
#include "userinterface.h"
#include "subsys.h"
#include "userinterface.h"
#include "c64.h"
#include "branding.h"

ConfigIO::ConfigIO()
{

}

ConfigIO::~ConfigIO()
{
    // TODO Auto-generated destructor stub
}

void ConfigIO :: create_task_items(void)
{
    myActions.savecfg   = new Action("Save to Flash", ConfigIO :: S_save, 0, 0);
    myActions.savefile  = new Action("Save to File", ConfigIO :: S_save_to_file, 0, 0);
    myActions.loadcfg   = new Action("Reset from Flash", ConfigIO :: S_restore, 0, 0);
    myActions.factory   = new Action("Reset to Defaults", ConfigIO :: S_reset, 0, 0);
    myActions.clr_flash = new Action("Clear Flash Config", ConfigIO :: S_clear, 0, 0);
    myActions.clear_dbg = new Action("Clear Debug Log", ConfigIO :: S_reset_log, 0, 0);
    myActions.save_dbg  = new Action("Save Debug Log", ConfigIO :: S_save_log, 0, 0);
    myActions.heap_info = new Action("Toggle Heap Info", ConfigIO :: S_heap_info, 0, 0);

    TaskCategory *cfg = TasksCollection :: getCategory("Configuration", SORT_ORDER_CONFIG);
    cfg->append(myActions.savecfg);
    cfg->append(myActions.savefile);
    cfg->append(myActions.loadcfg);
    cfg->append(myActions.factory);
    cfg->append(myActions.clr_flash);

    TaskCategory *dev = TasksCollection :: getCategory("Developer", SORT_ORDER_DEVELOPER);
    dev->append(myActions.clear_dbg);
    dev->append(myActions.save_dbg);
    dev->append(myActions.heap_info);
}

void ConfigIO :: update_task_items(bool writablePath)
{
    if (writablePath) {
        myActions.savefile ->enable();
        myActions.save_dbg ->enable();
    } else {
        myActions.savefile ->disable();
        myActions.save_dbg ->disable();
    }
}

SubsysResultCode_e ConfigIO :: S_heap_info(SubsysCommand *cmd)
{
    cmd->user_interface->toggle_heap_info();
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_reset_log(SubsysCommand *cmd)
{
    extern StreamTextLog textLog; // the global log
    textLog.Reset();
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_save_log(SubsysCommand *cmd)
{
    extern StreamTextLog textLog; // the global log
    int len = textLog.getLength();

    FileManager *fm = FileManager::getFileManager();
    File *f;

    char buffer[64];
    buffer[0] = 0;
    int res = cmd->user_interface->string_box("Give filename..", buffer, 22);
    if ((res > 0) && (*buffer)) {
        set_extension(buffer, ".log", 32);
        FRESULT fres = fm->fopen(cmd->path.c_str(), buffer, FA_WRITE | FA_CREATE_ALWAYS, &f);
        if (fres == FR_OK) {
            uint32_t transferred = 0;
            fres = f->write(textLog.getText(), len, &transferred);
            fm->fclose(f);
            return (fres == FR_OK) ? SSRET_OK : SSRET_DISK_ERROR;
        } else {
            sprintf(buffer, "Error: %s", FileSystem::get_error_string(fres));
            cmd->user_interface->popup(buffer, BUTTON_OK);
            return SSRET_CANNOT_OPEN_FILE;
        }
    } else {
        return SSRET_ABORTED_BY_USER;
    }
}

SubsysResultCode_e ConfigIO :: S_save_to_file(SubsysCommand *cmd)
{
    char buffer[64];
    buffer[0] = 0;

    FileManager *fm = FileManager::getFileManager();
    File *f;

    int res = cmd->user_interface->string_box("Give filename..", buffer, 22);
    if ((res > 0) && (*buffer)) {
        set_extension(buffer, ".cfg", 32);
        FRESULT fres = fm->fopen(cmd->path.c_str(), buffer, FA_WRITE | FA_CREATE_ALWAYS, &f);
        if (fres == FR_OK) {
            S_write_to_file(f); // FIXME? Cannot fail?
            fm->fclose(f);
        } else {
            sprintf(buffer, "Error: %s", FileSystem::get_error_string(fres));
            cmd->user_interface->popup(buffer, BUTTON_OK);
            return SSRET_CANNOT_OPEN_FILE;
        }
    } else {
        return SSRET_ABORTED_BY_USER;
    }
    return SSRET_OK;
}

void ConfigIO :: S_write_to_file(File *f)
{
    ConfigManager *cm = ConfigManager :: getConfigManager();
    ConfigStore *s;
    for(int n = 0; n < cm->stores.get_elements();n++) {
        s = cm->stores[n];
        if (s->save_to_cfg_file()) {
            S_write_store_to_file(s, f);
        }
    }
}

SubsysResultCode_e ConfigIO :: S_save(SubsysCommand *cmd)
{
    ConfigManager *cm = ConfigManager :: getConfigManager();
    ConfigStore *s;
    for(int n = 0; n < cm->stores.get_elements();n++) {
        s = cm->stores[n];
        if (s->is_flash_stale()) {
            s->write();
        }
    }
    cmd->user_interface->popup("Configuration saved.", BUTTON_OK);
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_reset(SubsysCommand *cmd)
{
    int res = cmd->user_interface->popup("Are you sure to clear settings?", BUTTON_YES | BUTTON_NO);
    if (res != BUTTON_YES) {
        return SSRET_ABORTED_BY_USER;
    }
    ConfigManager *cm = ConfigManager :: getConfigManager();
    ConfigStore *s;
    for(int n = 0; n < cm->stores.get_elements();n++) {
        s = cm->stores[n];
        s->reset();
        s->write();
        s->effectuate();
    }
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_clear(SubsysCommand *cmd)
{
    Flash *fl = get_flash();
    if (!fl) {
        return SSRET_INTERNAL_ERROR;
    }
    int res = cmd->user_interface->popup("Sure to clear config flash?", BUTTON_YES | BUTTON_NO);
    if (res != BUTTON_YES) {
        return SSRET_ABORTED_BY_USER;
    }
    int num = fl->get_number_of_config_pages();
    for (int i=0; i < num; i++) {
        fl->clear_config_page(i);
    }
    res = cmd->user_interface->popup("Cold Boot Required!", BUTTON_OK | BUTTON_CANCEL);
    if (res == BUTTON_OK) {
        SubsysCommand *off = new SubsysCommand(cmd->user_interface, SUBSYSID_C64, MENU_C64_POWEROFF, 0, NULL, 0);
        off->execute();
    }
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_restore(SubsysCommand *cmd)
{
    ConfigManager *cm = ConfigManager :: getConfigManager();
    ConfigStore *s;
    for(int n = 0; n < cm->stores.get_elements();n++) {
        s = cm->stores[n];
        s->read(false);
        if (!cm->safeMode) {
            s->effectuate();
        }
    }
    return SSRET_OK;
}

void ConfigIO :: S_write_store_to_file(ConfigStore *st, File *f)
{
    // No fixed line buffer: a home directory has up to 79 characters, and a colour scheme named in
    // branding.json any number. The line is written whole, so that it loads back to the same value.
    mstring line("[");
    char number[12];
    uint32_t tr;

    line += st->store_name;
    line += "]\n";
    f->write(line.c_str(), line.length(), &tr);
    for(int n = 0; n < st->items.get_elements(); n++) {
        ConfigItem *i = st->items[n];
        const char *value;
        if ((i->definition->type == CFG_TYPE_STRING) || (i->definition->type == CFG_TYPE_STRFUNC) || (i->definition->type == CFG_TYPE_STRPASS)) {
            value = i->string;
        } else if(i->definition->type == CFG_TYPE_ENUM) {
            value = i->definition->items[i->getValue()];
        } else if(i->definition->type == CFG_TYPE_VALUE) {
            sprintf(number, "%d", i->getValue());
            value = number;
        } else {
            continue;
        }
        line = i->definition->item_text;
        line += "=";
        line += value;
        line += "\n";
        f->write(line.c_str(), line.length(), &tr);
    }
    f->write("\n", 1, &tr);
}

bool ConfigIO :: S_read_from_file(File *f, StreamTextLog *log)
{
    char c;
    char line[320]; // an item name, '=', and a configuration string of up to 255 bytes
    uint32_t tr;
    bool allOK = true;
    ConfigStore *store = NULL;
    bool in_unknown_store = false;
    ConfigManager *cm = ConfigManager :: getConfigManager();
    int linenr = 0;

    while(1) {
        int length = 0;
        bool overflow = false;
        while (1) {
            FRESULT fres = f->read(&c, 1, &tr);
            if ((fres == FR_OK) && tr) {
                if (c == 0x0D) {
                    continue;
                }
                if (c == 0x0A) {
                    line[length] = 0;
                    linenr++;
                    break;
                }
                if (length < (int)sizeof(line) - 1) {
                    line[length++] = c;
                } else {
                    overflow = true;
                }
            } else {
                if (overflow) { // a last line without a line end
                    log->format("Line %d: Line too long.\n", linenr + 1);
                }
                return allOK && !overflow;
            }
        }
        if (overflow) {
            log->format("Line %d: Line too long.\n", linenr);
            allOK = false;
            if (line[0] == '[') { // the items that follow belong to a store that was not read
                store = NULL;
                in_unknown_store = true;
            }
            continue;
        }
        if ((line[0] == '#') || (line[0] == ';')) {
            continue;
        }
        if (line[0] == '[') {
            store = NULL;
            in_unknown_store = false;
            for(int i=1;i<length;i++) {
                if (line[i] == ']') {
                    line[i] = 0;
                    store = cm->find_store(line + 1);
                    if (!store) {
                        // A .cfg saved on a machine with hardware this one does
                        // not have names stores that are missing here. Warn and
                        // skip the section rather than failing the whole file.
                        in_unknown_store = true;
                        printf("Config: no store named '%s' on this machine; its settings are ignored.\n", line + 1);
                        log->format("Line %d: Store name '%s' not found; section ignored.\n", linenr, line + 1);
                    }
                    break;
                }
            }
            continue;
        }
        // trim line? well for now let's assume correct spacing
        if (strlen(line) > 0) {
            if (store) {
                t_cfg_line_result result = S_read_store_element(store, line, linenr, log);
                if (result == CFG_LINE_MALFORMED) {
                    allOK = false;
                }
            } else if (in_unknown_store) {
                // Already warned about the section; name the item too, so the
                // log says exactly what was dropped.
                printf("Config: '%s' ignored, its store is not on this machine.\n", line);
            } else {
                log->format("Line %d: Not inside valid store.\n", linenr);
                allOK = false;
            }
        }
    }
    return allOK;
}

// A .cfg written by this firmware never puts spaces around '=', so a file that
// has been round-tripped is unaffected by any of this. A hand-edited one is
// another matter, and enum labels make it worse: several are padded so the menu
// can right align them ("  30", " ~45"), which means writing the obvious thing
// by hand produces a value that used to be rejected outright.
static const char *skip_leading_space(const char *s)
{
    while ((*s == ' ') || (*s == '\t')) {
        s++;
    }
    return s;
}

static int length_without_trailing_space(const char *s)
{
    int n = (int)strlen(s);
    while ((n > 0) && ((s[n - 1] == ' ') || (s[n - 1] == '\t'))) {
        n--;
    }
    return n;
}

// Compares what is between the spaces, so " ~45" and "~45" are the same choice
// while "12 kHz" keeps the space that belongs to it.
static bool equal_ignoring_outer_space(const char *a, const char *b)
{
    a = skip_leading_space(a);
    b = skip_leading_space(b);
    int la = length_without_trailing_space(a);
    int lb = length_without_trailing_space(b);
    return (la == lb) && (strncasecmp(a, b, la) == 0);
}

int ConfigIO :: S_find_choice(const t_cfg_definition *def, const char *valuestr, bool outer_space_ignored)
{
    static const char *const other_schemes[] = { OTHER_SCHEME_NAMES };
    const int schemes = sizeof(other_schemes) / sizeof(other_schemes[0]);

    for (int n = def->min; n <= def->max; n++) {
        if (outer_space_ignored ? equal_ignoring_outer_space(valuestr, def->items[n]) : !strcasecmp(valuestr, def->items[n])) {
            return n;
        }
    }
    // Only after the names the item has now, which a branding.json may have changed. A board with a
    // shorter list has other schemes in these places.
    if ((def->max >= schemes - 1) && !strcmp(def->item_text, "Color Scheme")) {
        for (int n = 0; n < schemes; n++) {
            if (outer_space_ignored ? equal_ignoring_outer_space(valuestr, other_schemes[n]) : !strcasecmp(valuestr, other_schemes[n])) {
                return n;
            }
        }
    }
    return -1;
}

t_cfg_line_result ConfigIO :: S_read_store_element(ConfigStore *st, const char *line, int linenr, StreamTextLog *log)
{
    char itemname[41] = { 0 }; // terminated when no '=' falls within the first 40 characters
    const char *valuestr = 0;
    // first look for the first occurrence of '='
    int len = strlen(line);

    for(int i=0; (i < len) && (i < 40); i++) {
        if (line[i] == '=') {
            itemname[i] = 0;
            valuestr = line + i + 1;
            break;
        }
        itemname[i] = line[i];
    }
    // No config item is defined with padding around its name, so trimming the
    // name can only help: it makes "Item = value" find the same item as
    // "Item=value".
    itemname[length_without_trailing_space(itemname)] = 0;
    const char *name = skip_leading_space(itemname);
    if (strlen(name) == 0) {
        log->format("Line %d: No item name.\n", linenr);
        return CFG_LINE_MALFORMED;
    }
    if (!valuestr) {
        log->format("Line %d: No value given for item '%s'.\n", linenr, name);
        return CFG_LINE_MALFORMED;
    }
    // now look for the store element with the itemname
    ConfigItem *item = st->find_item(name);
    if (!item) {
        // Not an error: a .cfg from a machine with other hardware, or from
        // another firmware version, legitimately names items this one lacks.
        // printf goes to the syslog when one is configured.
        printf("Config: [%s] has no item '%s' (value '%s'); ignored.\n",
               st->store_name.c_str(), name, valuestr);
        log->format("Line %d: Item '%s' not found in this store [%s]; ignored.\n", linenr, name, st->store_name.c_str());
        return CFG_LINE_UNKNOWN;
    }

    if (item->isDetected()) {
        // What the firmware found on this machine stands, whatever the file says: the file
        // may come from another machine, and the supply of a SID socket follows this item.
        if (!item->holds(valuestr)) {
            printf("Config: [%s] '%s' is detected, not set; '%s' ignored.\n",
                   st->store_name.c_str(), name, valuestr);
            log->format("Line %d: Item '%s' shows what was detected; '%s' ignored.\n", linenr, name, valuestr);
        }
        return CFG_LINE_UNKNOWN;
    }

    // now we know what item should be configured, and how to 'read' the string
    int value = 0;
    if (item->definition->type == CFG_TYPE_VALUE) {
        if (sscanf(valuestr, "%d", &value) != 1) {
            return CFG_LINE_MALFORMED;
        }
        if (value != item->value) {
            item->value = value;
            st->staleEffect = true;
            st->staleFlash = true;
        }
    } else if ((item->definition->type == CFG_TYPE_STRING) || (item->definition->type == CFG_TYPE_STRFUNC) || (item->definition->type == CFG_TYPE_STRPASS)) {
        // Taken exactly as written, unlike an enum choice: a space in a string
        // value can be deliberate, and a password is a string. Trimming here
        // would silently change data rather than accept a different spelling of
        // the same choice.
        if (strncmp(item->string, valuestr, item->definition->max) != 0) {
            strncpy(item->string, valuestr, item->definition->max);
            item->string[item->definition->max] = 0;
            st->staleEffect = true;
            st->staleFlash = true;
        }
    } else if (item->definition->type == CFG_TYPE_ENUM) {
        // this is the most nasty one. Let's just iterate over the possibilities and compare the resulting strings
        value = S_find_choice(item->definition, valuestr, true);
        if (value < 0) {
            log->format("Line %d: Value '%s' is not a valid choice for item %s\n", linenr, valuestr, item->definition->item_text);
            return CFG_LINE_MALFORMED;
        }
        if (value != item->value) {
            item->value = value;
            st->staleEffect = true;
            st->staleFlash = true;
        }
    }
    return CFG_LINE_APPLIED;
}

SubsysResultCode_e ConfigIO :: S_load_and_effectuate(SubsysCommand *cmd)
{
	File *file = 0;

    FileManager *fm = FileManager :: getFileManager();
    FRESULT fres = fm->fopen(cmd->path.c_str(), cmd->filename.c_str(), FA_READ, &file);
    StreamTextLog log(8192);

    if(file) {
        bool ok = ConfigIO :: S_read_from_file(file, &log);
        fm->fclose(file);
        if (cmd->user_interface && !cmd->mode) {  // set mode to 1 when popups should not be shown
            if (ok) {
                cmd->user_interface->popup("Loading configuration successful!", BUTTON_OK);
            } else {
                cmd->user_interface->popup("There were errors.", BUTTON_OK);
                cmd->user_interface->run_editor(log.getText(), log.getLength());
            }
        }
        ConfigStore *s;
        ConfigManager *cm = ConfigManager :: getConfigManager();
        IndexedList<ConfigStore*> *stores = cm->getStores();
        for(int n = 0; n < stores->get_elements();n++) {
            s = (*stores)[n];
            if (s->need_effectuate()) {
                printf("Effectuating settings of store '%s' after loading.\n", s->get_store_name());
                s->effectuate();
                s->set_effectuated();
            } else {
                printf("Store '%s' is clean after loading.\n", s->get_store_name());
            }
        }
    } else {
        if (!cmd->mode) { // set mode to 1 when popups should not be shown
            printf("Error opening file.\n");
            if (cmd->user_interface) {
                cmd->user_interface->popup(FileSystem :: get_error_string(fres), BUTTON_OK);
            }
        }
        return SSRET_CANNOT_OPEN_FILE;
    }
    return SSRET_OK;
}

SubsysResultCode_e ConfigIO :: S_load_associated_config(SubsysCommand *cmd)
{
    int size = 5 + cmd->filename.length(); // ".", 3 letters, 0: also when there is no extension
    char *cfg_name = new char[size];
    strncpy(cfg_name, cmd->filename.c_str(), size);
    set_extension(cfg_name, ".cfg", size);

    SubsysCommand *temp = new SubsysCommand(cmd->user_interface, 0, 0, 1, cmd->path.c_str(), cfg_name);
    SubsysResultCode_e res = S_load_and_effectuate(temp);
    delete temp;
    delete[] cfg_name;
    return res;
}

SubsysResultCode_e ConfigIO :: S_load_associated_config_usr(SubsysCommand *cmd)
{
    int size = 5 + cmd->filename.length(); // ".", 3 letters, 0: also when there is no extension
    char *cfg_name = new char[size];
    strncpy(cfg_name, cmd->filename.c_str(), size);
    set_extension(cfg_name, ".usr", size);

    SubsysCommand *temp = new SubsysCommand(cmd->user_interface, 0, 0, 1, cmd->path.c_str(), cfg_name);
    SubsysResultCode_e res = S_load_and_effectuate(temp);
    delete temp;
    delete[] cfg_name;
    return res;
}

ConfigIO config_io;
