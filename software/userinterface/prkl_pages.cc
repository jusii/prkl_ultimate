#include <string.h>
#include "prkl_pages.h"
#include "userinterface.h"
#include "product.h"
#include "subsys.h"
#include "mystring.h"

extern const char _license_text[];

static const char additions_mouse[] =
    "USB Mouse:     Joystick & Controllers\n";

// Only where the logo banner is drawn
static const char additions_banner[] =
    "Banner toggle: User Interface\n";

static const char additions_rest[] =
    "Web UI extras: open the device's IP\n"
    "               in a browser\n"
    "\n"
    "Spiffy Hotkeys (C= +):\n"
    "  X  Reset        J  Joystick swap\n"
    "  Z  Reboot       L  Show log\n"
    "  B  Power Cycle\n"
    "  K  Power Off\n";

void PrklPages :: show_additions(UserInterface *ui)
{
    mstring text(additions_mouse);
    if (interfaceStyle()->logo_title) {
        text += additions_banner;
    }
    text += additions_rest;
    ui->run_editor(text.c_str(), text.length());
}

void PrklPages :: show_licenses(UserInterface *ui)
{
    ui->run_editor(_license_text, strlen(_license_text));
}

static SubsysResultCode_e S_additions(SubsysCommand *cmd)
{
    PrklPages :: show_additions(cmd->user_interface);
    return SSRET_OK;
}

static SubsysResultCode_e S_licenses(SubsysCommand *cmd)
{
    PrklPages :: show_licenses(cmd->user_interface);
    return SSRET_OK;
}

void PrklPages :: create_task_items(void)
{
    if (interfaceStyle()->launcher) {
        return;
    }
    TaskCategory *cat = TasksCollection :: getCategory("Prkl", SORT_ORDER_PRKL);
    cat->append(new Action("Prkl Additions", S_additions, 0, 0));
    cat->append(new Action("License Information", S_licenses, 0, 0));
}

static PrklPages prkl_pages;
