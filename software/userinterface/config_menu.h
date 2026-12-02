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
                for (i = 0; i <= item->definition->max - item->definition->min; i++) {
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

// Short names for the pages of the settings menu, used in the C64U interface style
struct t_config_page_alias {
    const char *name;
    const char *alias;
};

static const t_config_page_alias config_page_aliases[] = {
    { "Video Configuration",        "Video" },
    { "SID Sockets Configuration",  "SID Sockets" },
    { "UltiSID Configuration",      "UltiSID" },
    { "SID Player Behavior",        "SID Player" },
    { "LED Lighting",               "LEDs" },
    { "Cartridge and ROM Settings", "Cartridge and ROM" },
    { "Memory Configuration",       "Memory" },
    { "Turbo Settings",             "Turbo" },
    { "User Interface Settings",    "User Interface" },
    { "Power Settings",             "Power" },
    { "Drive A Settings",           "Drive A" },
    { "Drive B Settings",           "Drive B" },
    { "SoftIEC Drive Settings",     "SoftIEC" },
    { "Tape Settings",              "Tape" },
    { "Printer Settings",           "Printer" },
    { "Modem Settings",             "Modem" },
    { "Joystick Settings",          "Joystick" },
    { "Ethernet Settings",          "Ethernet" },
    { "WiFi settings",              "Wi-Fi" },
    { "Network Settings",           "Network" },
};

inline const char *config_page_alias(const char *name)
{
    for (int i = 0; i < 20; i++) {
        if (strcmp(name, config_page_aliases[i].name) == 0) {
            return config_page_aliases[i].alias;
        }
    }
    return NULL;
}

// Place of a settings page in the menu of the current interface style
inline int config_sort_order(int order)
{
    static const struct { short c64u; short ultimate; } table[] = {
        { SORT_ORDER_CFG_VIDEO,    110 },
        { SORT_ORDER_CFG_MIXER,    120 },
        { SORT_ORDER_CFG_SPEAKER,  130 },
        { SORT_ORDER_CFG_LEDS,     140 },
        { SORT_ORDER_CFG_CLOCK,    150 },
        { SORT_ORDER_CFG_CARTROM,  210 },
        { SORT_ORDER_CFG_MEM,      210 },
        { SORT_ORDER_CFG_TURBO,    220 },
        { SORT_ORDER_CFG_TWEAKS,   230 },
        { SORT_ORDER_CFG_POWER,    240 },
        { SORT_ORDER_CFG_USERIF,   310 },
        { SORT_ORDER_CFG_SIDSKT,   501 },
        { SORT_ORDER_CFG_SIDADDR,  502 },
        { SORT_ORDER_CFG_ULTISID,  503 },
        { SORT_ORDER_CFG_SIDREP,   510 },
        { SORT_ORDER_CFG_SIDREP+1, 511 },
        { SORT_ORDER_CFG_SIDPLAY,  520 },
        { SORT_ORDER_CFG_DRIVE_A,  610 },
        { SORT_ORDER_CFG_DRIVE_B,  611 },
        { SORT_ORDER_CFG_SOFTIEC,  620 },
        { SORT_ORDER_CFG_TAPE,     630 },
        { SORT_ORDER_CFG_PRINTER,  640 },
        { SORT_ORDER_CFG_MODEM,    650 },
        { SORT_ORDER_CFG_JOYSTICK, 660 },
        { SORT_ORDER_CFG_ETH,      710 },
        { SORT_ORDER_CFG_WIFI,     720 },
        { SORT_ORDER_CFG_SERVICES, 730 },
        { SORT_ORDER_CFG_STREAMS,  740 },
    };
    if (interfaceStyle()->grouped_settings) {
        return order;
    }
    for (unsigned int i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (table[i].c64u == order) {
            return table[i].ultimate;
        }
    }
    return order;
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
        return config_sort_order(store->get_sort_order());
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
    IndexedList<Browsable *> children;
    public:
    BrowsableConfigGroup(ConfigGroup *g) :
            children(4, NULL)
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
        for (int i = 0; i < children.get_elements(); i++) {
            delete children[i];
        }
    }

    IndexedList<Browsable *> *getSubItems(int &error)
    {
        if (children.get_elements() == 0) {
            IndexedList<ConfigItem *> *itemList = group->getConfigItems();
            // store->at_open_config(); FIXME
            for (int i = 0; i < itemList->get_elements(); i++) {
                children.append(new BrowsableConfigItem((*itemList)[i]));
            }
        }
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
        return config_sort_order(group->getOrder());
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
            children.append(new BrowsableHeader("Video Settings", SORT_ORDER_HDR_VIDEO));
            children.append(new BrowsableHeader("Audio Settings", SORT_ORDER_HDR_AUDIO));
            children.append(new BrowsableHeader("System Settings", SORT_ORDER_HDR_SYSTEM));
            children.append(new BrowsableHeader("Peripheral Settings", SORT_ORDER_HDR_PERIPH));
            children.append(new BrowsableHeader("Network Settings", SORT_ORDER_HDR_NETWORK));

            children.append(new BrowsableHeader("", SORT_ORDER_HDR_AUDIO-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_SYSTEM-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_PERIPH-1));
            children.append(new BrowsableHeader("", SORT_ORDER_HDR_NETWORK-1));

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
            children.append(new BrowsableHeader("-- Audio / Video --", ULT_SORT_ORDER_HDR_AUVID));
            children.append(new BrowsableHeader("-- System Setup --", ULT_SORT_ORDER_HDR_C64));
            children.append(new BrowsableHeader("-- User Interface --", ULT_SORT_ORDER_HDR_USERIF));
            children.append(new BrowsableHeader("-- SID Related --", ULT_SORT_ORDER_HDR_SID));
            children.append(new BrowsableHeader("-- Peripherals --", ULT_SORT_ORDER_HDR_PERIPH));
            children.append(new BrowsableHeader("-- Network --", ULT_SORT_ORDER_HDR_NETWORK));
            // children.append(new BrowsableHeader("-- Miscellaneous --", SORT_ORDER_HDR_MISC));

            children.append(new BrowsableHeader("", ULT_SORT_ORDER_HDR_C64-1));
            children.append(new BrowsableHeader("", ULT_SORT_ORDER_HDR_USERIF-1));
            children.append(new BrowsableHeader("", ULT_SORT_ORDER_HDR_SID-1));
            children.append(new BrowsableHeader("", ULT_SORT_ORDER_HDR_PERIPH-1));
            children.append(new BrowsableHeader("", ULT_SORT_ORDER_HDR_NETWORK-1));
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
