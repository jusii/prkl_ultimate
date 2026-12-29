// Deleting a folder also deletes the hidden files in it, which a listing leaves out (issue #261).

#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>

#include "filemanager.h"
#include "macros.h"
#include "filesystem_fat.h"

void execute_suite14(FileManager *fm)
{
    const char *testname = "Suite14-DeleteHiddenFiles";
    static const char *dirs[] = {
        "/Fat/mac", "/Fat/mac/.Trashes", "/Fat/mac/.Trashes/501", "/Fat/mac/Games", "/Fat/keep"
    };
    static const char *files[] = {
        "/Fat/mac/.DS_Store", "/Fat/mac/._Game.prg", "/Fat/mac/Game.prg", "/Fat/mac/..odd",
        "/Fat/mac/.Trashes/501/.deep", "/Fat/mac/Games/desktop.ini", "/Fat/keep/.hidden"
    };
    for (unsigned i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        REQUIRE(fm->create_dir(dirs[i]) == FR_OK);
    }
    for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        File *f = NULL;
        REQUIRE(fm->fopen(files[i], FA_WRITE | FA_CREATE_NEW, &f) == FR_OK);
        fm->fclose(f);
    }
    REQUIRE(fm->set_attributes("/Fat/mac/Games/desktop.ini", AM_HID | AM_SYS, AM_HID | AM_SYS) == FR_OK);

    // A move to another drive is a copy and a delete, so its copy takes the hidden files along.
    // A plain copy leaves them out.
    REQUIRE(fm->create_dir("/Temp/plain") == FR_OK);
    REQUIRE(fm->create_dir("/Temp/moved") == FR_OK);
    REQUIRE(fm->fcopy("/Fat", "mac", "/Temp/plain", "mac", false) == FR_OK);
    REQUIRE(fm->fcopy("/Fat", "mac", "/Temp/moved", "mac", false, true) == FR_OK);
    for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        if (strncmp(files[i], "/Fat/mac/", 9)) {
            continue;
        }
        FileInfo copied(INFO_SIZE);
        char path[80];
        sprintf(path, "/Temp/moved/%s", files[i] + 5);
        REQUIRE(fm->fstat(path, copied) == FR_OK);
        sprintf(path, "/Temp/plain/%s", files[i] + 5);
        REQUIRE((fm->fstat(path, copied) == FR_OK) == !strcmp(files[i], "/Fat/mac/Game.prg"));
    }

    Path *p = fm->get_new_path("deletehidden");
    p->cd("/Fat");
    FRESULT res = fm->delete_recursive(p, "mac");
    printf("%s: delete: %s\n", testname, FileSystem::get_error_string(res));
    REQUIRE(res == FR_OK);
    REQUIRE(!strcmp(p->get_path(), "/Fat/"));
    FileInfo info(INFO_SIZE);
    REQUIRE(fm->fstat("/Fat/mac", info) != FR_OK);
    REQUIRE(fm->fstat("/Fat/keep/.hidden", info) == FR_OK); // nothing beside it has gone

    // A listing still leaves them out.
    IndexedList<FileInfo *> list(4, NULL);
    p->cd("keep");
    REQUIRE(fm->get_directory(p, list, NULL) == FR_OK);
    REQUIRE(list.get_elements() == 0);
    p->cd("..");
    REQUIRE(fm->delete_recursive(p, "keep") == FR_OK);
    p->cd("/Temp");
    REQUIRE(fm->delete_recursive(p, "plain") == FR_OK);
    REQUIRE(fm->delete_recursive(p, "moved") == FR_OK);
    fm->release_path(p);
    printf("[%s] passed\n", testname);
}
