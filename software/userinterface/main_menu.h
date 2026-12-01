#ifndef MAIN_MENU_H
#define MAIN_MENU_H

#include "context_menu.h"
#include "tree_browser.h"
#include "menu.h"
#include "subsys.h"

class MainMenu: public ContextMenu, ObjectWithMenu
{
    static SubsysResultCode_e S_file_browser(Action *act, void *context);
    static SubsysResultCode_e S_cfg_page(Action *act, void *context);
    static SubsysResultCode_e S_cfg_group(Action *act, void *context);
    static SubsysResultCode_e S_cfg_audio(Action *act, void *context);
    static SubsysResultCode_e S_advanced(Action *act, void *context);
    static SubsysResultCode_e S_assembly64(Action *act, void *context);
    static SubsysResultCode_e S_sysinfo(Action *act, void *context);
    static SubsysResultCode_e S_licenses(Action *act, void *context);
    static SubsysResultCode_e S_prkl_about(Action *act, void *context);

    static SubsysResultCode_e S_SendMenuKey(SubsysCommand *cmd) {
        cmd->user_interface->send_keystroke(KEY_MENU);
        return SSRET_OK;
    }

    TreeBrowser *root_tree_browser;
    int handle_key(int c);
public:
    MainMenu(UserInterface *ui);
    virtual ~MainMenu();

    virtual void init();
    TreeBrowser *getFileBrowser(void) { return root_tree_browser; }
    void redraw();
    int poll(int);
    int select_item(void);
    
    void create_task_items(void) {
        static bool done = false; // do it only once
        // nasty
        if (!done) {
            TaskCategory *cat = TasksCollection :: getCategory("Return to Main Menu", 9999);
            cat->append(new Action("Return", S_SendMenuKey, 0, 0));
            done = true;
        }
    };

};

#endif
