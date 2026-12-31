#ifndef CONFIG_MENU_H
#define CONFIG_MENU_H

#include "tree_browser.h"
#include "tree_browser_state.h"
#include "context_menu.h"
#include "config.h"
#include "subsys.h"
#include "product.h"

#define BR_EVENT_OUT   1
#define BR_EVENT_CLOSE 2
#define BR_EVENT_OPEN  3
#define BR_EVENT_CHANGED 4 // a setting on the page changed, and with it perhaps what the page lists

class ConfigBrowserState: public TreeBrowserState
{
public:
    ConfigBrowserState(Browsable *node, TreeBrowser *tb, int level);
    ~ConfigBrowserState();

    void into(void);
    void level_up(void);
    void change(void);
    void increase(void);
    void decrease(void);
    void on_close(void);
};

class ConfigBrowser: public TreeBrowser
{
    void on_exit(void);
    int start_level;
public:
    ConfigBrowser(UserInterface *ui, Browsable *, int level = 0);
    virtual ~ConfigBrowser();

    virtual void init();
    virtual int handle_key(int);
    virtual void checkFileManagerEvent(void);

    static void start(UserInterface *ui);
};

class BrowsableConfigItem: public Browsable
{
    ConfigItem *item;

    static SubsysResultCode_e updateItem(SubsysCommand *cmd)
    {
        ConfigItem *item = (ConfigItem *)(cmd->functionID);
        item->execute(cmd->mode);
        return SSRET_OK;
    }

    static SubsysResultCode_e updateString(SubsysCommand *cmd)
    {
        ConfigItem *item = (ConfigItem *)(cmd->functionID);
        printf("Update String: %s\n", cmd->actionName.c_str());
        const char *actionString = cmd->actionName.c_str();
        item->setString(actionString);
        return SSRET_OK;
    }

    static SubsysResultCode_e requestString(SubsysCommand *cmd)
    {
        ConfigItem *item = (ConfigItem *)(cmd->functionID);
        char buffer[36];
        strncpy(buffer, item->getString(), 32);
        buffer[32] = 0;
        if (cmd->user_interface) {
            int ret = cmd->user_interface->string_box(item->definition->item_text, buffer, 32);
            if (ret > 0) { // allow empty string
                item->setString(buffer);
            }
        }
        return SSRET_OK;
    }
public:
    BrowsableConfigItem(ConfigItem *i)
    {
        item = i;
        selectable = (i->definition->type != CFG_TYPE_SEP) && (i->definition->type != CFG_TYPE_INFO);
    }
    ~BrowsableConfigItem()
    {
    }

    ConfigItem *getItem()
    {
        return item;
    }
    const char *getName()
    {
        return item->get_item_altname();
    }

    void getDisplayString(char *buffer, int width, UserInterface *ui);

    void fetch_context_items(IndexedList<Action *>&actions)
    {
        static char buf[32];
        int i, ret = 0;
        t_cfg_strfunc func;
        IndexedList<char *> strings(8, NULL);

        switch (item->definition->type) {
            case CFG_TYPE_VALUE:
                for (i = item->definition->min; i <= item->definition->max; i++) {
                    sprintf(buf, item->definition->item_format, i);
                    actions.append(new Action(buf, updateItem, (int)item, i));
                }
                break;
            case CFG_TYPE_ENUM:
                for (i = 0; i <= item->menuMax() - item->definition->min; i++) {
                    int v = item->listedValue(i);
                    sprintf(buf, item->definition->item_format, item->definition->items[v]);
                    actions.append(new Action(buf, updateItem, (int)item, v));
                }
                break;
            case CFG_TYPE_STRFUNC: // drop down type
                func = (t_cfg_strfunc)(item->definition->items);
                func(item, strings);
                for (int i = 0; i < strings.get_elements(); i++) {
                    actions.append(new Action(strings[i], updateString, (int)item, 0));
                    delete strings[i];
                }
                actions.append(new Action("Enter Manually", requestString, (int)item, 0));
                break;
            default:
                printf("Item not contextable\n");
        }
    }

};

// The settings menu of the C64U interface style, from top to bottom: headers
// and pages. A page is named as Gideon's firmware names it; 'shown' is the
// short name it has in this menu. The Ultimate style does not use the table:
// there the SORT_ORDER numbers of config.h give Gideon's menu. A page that is
// not listed here comes after the listed ones, under its own name and in
// Gideon's order.
struct t_c64u_menu_row {
    const char *page;   // NULL: a header
    const char *shown;  // text of the header, or short name of the page (NULL: its own name)
};

static const t_c64u_menu_row c64u_settings_menu[] = {
    { NULL,                         "Video Settings" },
    { "Video Configuration",        "Video" },
    { "Clock Settings",             NULL },
    { NULL,                         "Audio Settings" },
    { "Audio Mixer",                NULL },
    { "Speaker Mixer",              NULL },
    { "LED Lighting",               "LEDs" },
    { "SID Sockets Configuration",  "SID Sockets" },
    { "SID Addressing",             NULL },
    { "UltiSID Configuration",      "UltiSID" },
    { "SID Player Behavior",        "SID Player" },
    { NULL,                         "System Settings" },
    { "Cartridge and ROM Settings", "Cartridge and ROM" },
    { "Memory Configuration",       "Memory" },
    { "Turbo Settings",             "Turbo" },
    { "Machine Tweaks",             NULL },
    { "User Interface Settings",    "User Interface" },
    { "Power Settings",             "Power" },
    { NULL,                         "Peripheral Settings" },
    { "Drive A Settings",           "Drive A" },
    { "Drive B Settings",           "Drive B" },
    { "SoftIEC Drive Settings",     "SoftIEC" },
    { "Tape Settings",              "Tape" },
    { "Printer Settings",           "Printer" },
    { "Modem Settings",             "Modem" },
    { "Joystick Settings",          "Joystick" },
    { NULL,                         "Network Settings" },
    { "Ethernet Settings",          "Ethernet" },
    { "WiFi settings",              "Wi-Fi" },
    { "Network Settings",           "Network" },
    { "Data Streams",               NULL },
};

#define C64U_MENU_ROWS ((int)(sizeof(c64u_settings_menu) / sizeof(c64u_settings_menu[0])))
#define C64U_MENU_STEP 10     // sort order of a row is its number times this
#define C64U_MENU_END  10000  // pages that are not listed start here

// Row of a page in the table, -1 when it is not listed
inline int c64u_menu_row(const char *page)
{
    for (int i = 0; i < C64U_MENU_ROWS; i++) {
        if (c64u_settings_menu[i].page && strcmp(page, c64u_settings_menu[i].page) == 0) {
            return i;
        }
    }
    return -1;
}

inline const char *config_page_alias(const char *page)
{
    int row = c64u_menu_row(page);
    return (row >= 0) ? c64u_settings_menu[row].shown : NULL;
}

// Place of a settings page in the menu of the interface style in use
inline int config_page_order(const char *page, int gideon_order)
{
    if (!interfaceStyle()->grouped_settings) {
        return gideon_order;
    }
    int row = c64u_menu_row(page);
    return (row >= 0) ? row * C64U_MENU_STEP : C64U_MENU_END + gideon_order;
}

class BrowsableConfigStore: public Browsable
{
    ConfigStore *store;
    const char *alias;
    IndexedList<Browsable *> children;
    public:
    BrowsableConfigStore(ConfigStore *s) :
            children(4, NULL)
    {
        store = s;
        alias = NULL;
    }
    void setAlias(const char *a)
    {
        alias = a;
    }
    ~BrowsableConfigStore()
    {
        for (int i = 0; i < children.get_elements(); i++) {
            delete children[i];
        }
    }

    IndexedList<Browsable *> *getSubItems(int &error)
    {
        store->at_open_config();
        if (children.get_elements() == 0) {
            IndexedList<ConfigItem *> *itemList = store->getItems();
            for (int i = 0; i < itemList->get_elements(); i++) {
                if ((*itemList)[i]->isShown()) {
                    children.append(new BrowsableConfigItem((*itemList)[i]));
                }
            }
        }
        return &children;
    }

    ConfigStore *getStore()
    {
        return store;
    }

    const char *getName()
    {
        if (alias) {
            return alias;
        }
        return store->get_alt_store_name();
    }

    int getSortOrder()
    {
        return config_page_order(store->get_alt_store_name(), store->get_sort_order());
    }

    void event(int code)
    {
        switch(code) {
        case BR_EVENT_OUT:
            store->at_close_config();
            break;
        case BR_EVENT_CLOSE:
            store->at_close_config();
            break;
        case BR_EVENT_OPEN:
            store->at_open_config();
            break;
        };
    }
};

class BrowsableConfigGroup: public Browsable
{
    ConfigGroup *group;
    const char *alias;
    IndexedList<Browsable *> all;      // one for every item, for as long as the page exists
    IndexedList<Browsable *> children; // those that are shown now

    // Two menus can have the page open, on the C64 and over Telnet. So nothing is deleted here,
    // and the list is left alone when it is right.
    void list_shown(void)
    {
        for (int pass = 0; pass < 2; pass++) { // compare, then build
            int n = 0;
            bool same = true;
            for (int i = 0; i < all.get_elements(); i++) {
                if (!((BrowsableConfigItem *)all[i])->getItem()->isShown()) {
                    continue;
                }
                if (pass) {
                    children.append(all[i]);
                } else {
                    same = same && (children[n] == all[i]);
                }
                n++;
            }
            if (!pass) {
                if (same && (n == children.get_elements())) {
                    return;
                }
                children.clear_list();
            }
        }
    }
    public:
    BrowsableConfigGroup(ConfigGroup *g) :
            all(4, NULL), children(4, NULL)
    {
        group = g;
        alias = NULL;
    }
    void setAlias(const char *a)
    {
        alias = a;
    }
    ~BrowsableConfigGroup()
    {
        for (int i = 0; i < all.get_elements(); i++) {
            delete all[i];
        }
    }

    IndexedList<Browsable *> *getSubItems(int &error)
    {
        if (all.get_elements() == 0) {
            IndexedList<ConfigItem *> *itemList = group->getConfigItems();
            // store->at_open_config(); FIXME
            for (int i = 0; i < itemList->get_elements(); i++) {
                all.append(new BrowsableConfigItem((*itemList)[i]));
            }
        }
        list_shown();
        return &children;
    }

    const char *getName()
    {
        if (alias) {
            return alias;
        }
        return group->getName();
    }

    int getSortOrder()
    {
        return config_page_order(group->getName(), group->getOrder());
    }

    void event(int code)
    {
        IndexedList<ConfigStore *> *stores;
        switch(code) {
        case BR_EVENT_OUT:
            printf("Leaving the config group '%s'\n", group->getName());
            stores = group->getStores();
            for(int i=0; i < stores->get_elements(); i++) {
                ConfigStore *s = (*stores)[i];
                s->effectuate();
            }
            printf("You left!!\n");
            break;
        case BR_EVENT_CLOSE:
            printf("Closing the config group '%s'\n", group->getName());
            stores = group->getStores();
            for(int i=0; i < stores->get_elements(); i++) {
                ConfigStore *s = (*stores)[i];
                s->at_close_config();
            }
            break;
        case BR_EVENT_OPEN:
            stores = group->getStores();
            for(int i=0; i < stores->get_elements(); i++) {
                ConfigStore *s = (*stores)[i];
                s->at_open_config();
            }
            break;
        case BR_EVENT_CHANGED:
            list_shown();
            break;
        };
    }
};


class BrowsableConfigRoot: public Browsable
{
    IndexedList<Browsable *> children;
public:
    BrowsableConfigRoot() :
            children(4, NULL)
    {

    }
    ~BrowsableConfigRoot()
    {
    }

    IndexedList<Browsable *> *getSubItems(int &error)
    {
        if (children.get_elements() == 0 && interfaceStyle()->grouped_settings) {
            for (int i = 0; i < C64U_MENU_ROWS; i++) {
                if (c64u_settings_menu[i].page) {
                    continue;
                }
                if (i > 0) { // an empty line above every header but the first
                    children.append(new BrowsableHeader("", i * C64U_MENU_STEP - 1));
                }
                children.append(new BrowsableHeader(c64u_settings_menu[i].shown, i * C64U_MENU_STEP));
            }

            IndexedList<ConfigStore *> *storeList = ConfigManager::getConfigManager()->getStores();
            for (int i = 0; i < storeList->get_elements(); i++) {
                if (!(*storeList)[i]->isHidden()) {
                    BrowsableConfigStore *bs = new BrowsableConfigStore((*storeList)[i]);
                    bs->setAlias(config_page_alias((*storeList)[i]->get_alt_store_name()));
                    children.append(bs);
                }
            }

            IndexedList<ConfigGroup *> *groupList = ConfigGroupCollection::getGroups();
            for (int i = 0; i < groupList->get_elements(); i++) {
                BrowsableConfigGroup *bg = new BrowsableConfigGroup((*groupList)[i]);
                bg->setAlias(config_page_alias((*groupList)[i]->getName()));
                children.append(bg);
            }
            children.sort(Browsable::compare_sortorder);
        } else if (children.get_elements() == 0) {
            children.append(new BrowsableHeader("-- Audio / Video --", SORT_ORDER_HDR_AUVID));
            children.append(new BrowsableHeader("-- System Setup --", SORT_ORDER_HDR_C64));
            children.append(new BrowsableHeader("-- User Interface --", SORT_ORDER_HDR_USERIF));
            children.append(new BrowsableHeader("-- SID Related --", SORT_ORDER_HDR_SID));
            children.append(new BrowsableHeader("-- Peripherals --", SORT_ORDER_HDR_PERIPH));
            children.append(new BrowsableHeader("-- Network --", SORT_ORDER_HDR_NETWORK));
            // children.append(new BrowsableHeader("-- Miscellaneous --", SORT_ORDER_HDR_MISC));

            children.append(new BrowsableHeader("", SORT_ORDER_HDR_C64-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_USERIF-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_SID-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_PERIPH-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_NETWORK-1));
            // children.append(new BrowsableHeader("", SORT_ORDER_HDR_MISC-1));

            IndexedList<ConfigStore *> *storeList = ConfigManager::getConfigManager()->getStores();
            for (int i = 0; i < storeList->get_elements(); i++) {
                if (!(*storeList)[i]->isHidden())
                    children.append(new BrowsableConfigStore((*storeList)[i]));
            }

            // ConfigGroupCollection::getConfigGroupCollection()->sort();
            IndexedList<ConfigGroup *> *groupList = ConfigGroupCollection::getGroups();
            for (int i = 0; i < groupList->get_elements(); i++) {
                children.append(new BrowsableConfigGroup((*groupList)[i]));
            }
            children.sort(Browsable::compare_sortorder);
        }
        return &children;
    }
    const char *getName()
    {
        return "Browsable Config Root";
    }
};

class BrowsableConfigRootPredefined : public Browsable
{
    const char **names;
    int count;
    IndexedList<Browsable *> children;
public:
    BrowsableConfigRootPredefined(int count, const char *names[]) :
            children(count, NULL), names(names), count(count)
    {

    }

    ~BrowsableConfigRootPredefined()
    {
    }

    IndexedList<Browsable *> *getSubItems(int &error)
    {
        if (children.get_elements() == 0) {
            for (int i=0; i<count; i++) {
                ConfigGroup *grp = ConfigGroupCollection::getGroup(names[i], -1); // do not create
                if (grp) {
                    children.append(new BrowsableConfigGroup(grp));
                    continue;
                }
                ConfigStore *store = ConfigManager::getConfigManager()->find_store(names[i]);
                if (store) {
                    children.append(new BrowsableConfigStore(store));
                }
            }
        }
        return &children;
    }
    const char *getName()
    {
        return "Browsable Config Predefined";
    }
};

#endif
