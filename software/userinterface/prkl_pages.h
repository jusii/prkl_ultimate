#ifndef PRKL_PAGES_H
#define PRKL_PAGES_H

#include "menu.h"

class UserInterface;

// The two text pages prkl adds: its own additions and the licence texts.
// The launcher lists them. A style without the launcher has them in the
// action menu, in a category of their own after the last of Gideon's.
class PrklPages : public ObjectWithMenu
{
public:
    static void show_additions(UserInterface *ui);
    static void show_licenses(UserInterface *ui);

    void create_task_items(void);
};

#endif
