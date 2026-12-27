/*
 * lost_off_task_test.cpp
 *
 * The control module of the Elite II / C64 Ultimate before 1.22 forgets that it is Disabled
 * when the radio off comes during its search for networks, and refuses the next radio on
 * (WIFI_SWITCH_START_MS in wifi_switch.h). The application looks again after a radio on, and
 * asks for the radio off and on once more when WiFi is still Disabled.
 */

#include "wifi_task_test.h"

#if U64 == 2
static void menu_enable(void) { NetworkLWIP_WiFi :: enable(NULL); }
static void menu_disable(void) { NetworkLWIP_WiFi :: disable(NULL); }
static void show_aps(void) { UserInterface ui; NetworkLWIP_WiFi :: cfg_show_aps(&ui, NULL); }

// The user acts long after the boot's radio off is confirmed
static Step user(void (*act)(void)) { return late(Step(act), pdMS_TO_TICKS(7000)); }

// "WiFi Enabled" as stored, and how many radio offs the module forgets
static void module_1_14(bool enabled, int forgotten)
{
    reset_world();
    world.enabled = enabled;
    world.module_minor = 14;
    world.module_acts = true;
    world.offs_in_a_search = forgotten;
}

// The requests and what followed them, from the first radio on
static const char *from_the_enable(void)
{
    const char *n = strchr(rlog, 'N');
    return n ? n : "";
}

TEST(WifiLostOff, enable_after_a_boot_with_disabled_stored)
{
    module_1_14(false, 1);
    boot({ user(menu_enable) });
    CHECK(wifi.getState() == eWifi_NotConnected, "the radio is on");
    CHECK(strcmp(from_the_enable(), "NONuu") == 0, "after one more radio off and on");
    CHECK(waited == pdMS_TO_TICKS(7000 + 2 * WIFI_SWITCH_START_MS), "one look finds it off, the next one finds it on");
    CHECK(messages[0] == 0, "nothing to tell");
    CHECK(strcmp(ended, "waiting for an event") == 0, "and nothing is waited for after that");
}

// The radio off that is to bring it back comes during a search too
TEST(WifiLostOff, a_second_radio_off_is_forgotten_too)
{
    module_1_14(false, 2);
    boot({ user(menu_enable) });
    CHECK(wifi.getState() == eWifi_NotConnected, "the radio is on, after the second try");
    CHECK(messages[0] == 0, "nothing to tell");
}

TEST(WifiLostOff, enable_right_after_a_disable)
{
    module_1_14(true, 1);
    boot({ EVENT_DISCONNECTED, Step(menu_disable), Step(menu_enable) });
    CHECK(wifi.getState() == eWifi_NotConnected, "the radio is on");
}

// The module confirms the radio off long after both requests went out
TEST(WifiLostOff, a_radio_off_confirmed_after_the_enable)
{
    reset_world();
    world.enabled = true;
    world.module_minor = 14;
    boot({ EVENT_DISCONNECTED, Step(menu_disable), Step(menu_enable), late(EVENT_DISABLED, pdMS_TO_TICKS(5000)),
           late(EVENT_DISCONNECTED, pdMS_TO_TICKS(WIFI_SWITCH_START_MS + 500)) });
    CHECK(strstr(rlog, "ONuON") != NULL, "the radio is asked off and on again");
    CHECK(wifi.getState() == eWifi_NotConnected, "the radio is on");
}

// "Select AP from list" while Disabled, and Yes: the scan waits for the radio, also when it
// takes the second radio off and on
TEST(WifiLostOff, the_scan_waits_for_the_second_try)
{
    module_1_14(false, 1);
    boot({ user(show_aps) });
    CHECK(strchr(after('?'), 'C') != NULL, "the scan follows");
}

TEST(WifiLostOff, a_radio_that_never_comes_on_is_told_once)
{
    module_1_14(false, 100);
    boot({ user(menu_enable) });
    CHECK(strncmp(from_the_enable(), "NONuONuON", 9) == 0, "asked off and on at each look");
    CHECK(strcmp(messages, "WiFi module did not turn its radio on\n") == 0, "the user is told, once");
}

// What must not change: an Enable that works sends nothing more ...
TEST(WifiLostOff, an_enable_that_works_is_left_alone)
{
    module_1_14(false, 0);
    boot({ user(menu_enable) });
    CHECK(wifi.getState() == eWifi_NotConnected, "the radio is on");
    CHECK(strcmp(from_the_enable(), "Nu") == 0, "no radio off after it");
}

// ... a Disable before the second look wins ...
TEST(WifiLostOff, a_disable_after_the_enable_wins)
{
    module_1_14(false, 1);
    boot({ user(menu_enable), Step(menu_disable) });
    CHECK(wifi.getState() == eWifi_Disabled, "Disabled");
    CHECK(strcmp(from_the_enable(), "NOu") == 0, "the radio off is the last request");
}

// ... and a module that has the fix is not looked at again, even if its radio stays off
TEST(WifiLostOff, a_module_with_the_fix_is_not_asked_again)
{
    module_1_14(false, 1);
    world.module_minor = 22;
    boot({ user(menu_enable) });
    CHECK(strcmp(from_the_enable(), "N") == 0, "one radio on, as before");
    CHECK(strcmp(ended, "waiting for an event") == 0, "and nothing is waited for");
}
#endif
