#include "userinterface.h"
#include <stdlib.h>
#include <string.h>
#include "mystring.h" // my string class
#include "assembly_search.h"
#include "assembly_entry.h"
#include "assembly.h"
#include "filemanager.h"
#include "config.h"
#include "json.h"
#include "branding.h"

/****************************/
/* AssemblySearch UI Object */
/****************************/
/*
 * The first screen consists of a series of query fields.
 * Each of these fields are single line, thus a short description on the left
 * with a string on the right. There are two types of entries; the string
 * edit fields, and the drop down fields. For the drop down fields, the
 * context menus are used, just like in the config browser.
 * Some unselectable lines can be used for spacing.
 * A special third type of entry exits the screen to perform the search.
 * - BrowsableQueryField, with subtype: string entry, and select (drop down)
 * 
 * The second screen shows the results of the search. This screen will be 
 * populated with the 'entries'. These entries show the name and group,
 * maybe year of the release. These entries are a special type of
 * Browsable; which holds the reference to the ID and Category number
 * as listed on the Assembly server. When entering on such entry, the
 * downloadable items are fetched and shown on the third screen.
 * 
 * - BrowsableAssemblyEntry (second screen)
 * - BrowsableAssemblyItem (third screen), which may be a derivative of
 *      BrowsableDirEntry, such that the filetypes would work. However,
 *      the file must still be downloaded to the cache, and the path
 *      reference must be set to the cache for the commands to work. 
 */


AssemblySearch :: AssemblySearch(UserInterface *ui, Browsable *root) : TreeBrowser(ui, root)
{
    setCleanup();
    replace_root_state(new AssemblySearchForm(root, this, 0));
    state->reload();
}

AssemblySearch :: ~AssemblySearch()
{
    printf("And there goes our Assembly browser!"); 
}

void AssemblySearch :: init(Screen *screen, Keyboard *k) // call on root!
{
	this->screen = screen;
	if (interfaceStyle()->search_footer) {
		draw_help_footer();
	}
	window = new Window(screen, (screen->get_size_x() - 40) >> 1, 2, 40, screen->get_size_y()-3);
	window->draw_border();
	keyb = k;
	state->do_refresh();
}

// Using the base class function deinit, which destroys the window.

static const char *queryhelp = 
        "1. Query Screen:\n"
        "\n"
		"CRSR UP/DN: Select field\n"
		"CLEAR:      Clear all fields\n"
        "DEL:        Clear selected field\n"
        "RETURN:     Field: Edit\n"
        "            Search: Send Query\n"
        "+/-:        Change preset option.\n"
        "RUN/STOP:   Close Search\n"
        "CRSR LEFT:  Close Search\n"
        "\n"
		"Quick type: Use the keyboard to type\n"
		"            directly in current\n"
        "            field.\n"
        "\n"
        "2. Query Result Screen:\n"
		"CRSR UP/DN: Select title\n"
        "RETURN/->:  View Result entries\n"
        "CRSR LEFT:  Return to Query screen\n"
        "\n"
        "3. Result Entries:\n"
        "\nWorks like any directory. Please\n"
        "note that accessing disks or files\n"
        "introduces a delay as the data needs\n"
        "to be downloaded from the internet.";

int AssemblySearch :: handle_key(int c)
{
    int ret = 0;
    
    if ((c == KEY_BREAK) || (c == KEY_ESCAPE) || (c == '`')) {
        return MENU_CLOSE; // independent of level, it closes the search.
        // if we'd have this handled by the tree browser, it would cause a HIDE instead
    }
    // For level 1 it's just like tree browser, with the exception of the return key / space
    // This could also be handled by the tree browser, if we check for context menus and do 'into' when none exist.
    if (((c == KEY_RETURN) || (c == KEY_SPACE)) && (state->level == 1)) {
        state->into();
        return 0;
    }
    if (state->level >= 1) {
        return TreeBrowser :: handle_key(c);
    }
    switch(c) {
        case KEY_F8: // exit
            ret = MENU_EXIT;
            break;
        case KEY_DOWN: // down
            state->down(1);
            break;
        case KEY_UP: // up
            state->up(1);
            break;
        case KEY_PAGEUP:
            state->up(window->get_size_y()/2);
            break;
        case KEY_PAGEDOWN:
            state->down(window->get_size_y()/2);
            break;
        case KEY_TASKS:
            ret = MENU_CLOSE; // do nothing in the non-commercial mode
            break;
        case KEY_HELP: 
            state->refresh = true;
            user_interface->run_editor(queryhelp, strlen(queryhelp));
            break;
        case KEY_CLEAR: //
            if(state->level == 0) {
                state->reload();
                state->do_refresh();
            }
            break;
        case KEY_HOME: // clear entry
            ((AssemblySearchForm *)state)->clear_entry();
            break;
        case KEY_SPACE: // space = select
        	state->select_one();
            break;
        case KEY_RETURN: // CR = select
            switch (state->level) {
            case 0:
                state->change();
                break;
            case 1:
                state->into();
                break;
            case 2:
                context(0);
                break;
            default:
                break;
            }
            break;
        case KEY_RIGHT: // right
            if(state->level!=0)
                state->into();
            break;
        case '+':
            if(state->level==0)
                state->increase();
            break;
        case '-':
            if(state->level==0)
                state->decrease();
            break;
        case KEY_LEFT: // left
		case KEY_BACK: // del
            if(state->level==0) {
                ret = MENU_CLOSE; // leave
            } else {
                state->level_up();
            }
            break;

        default:
            if ((state->level == 0) && (
                (c >= 'a' && c <= 'z') ||
                (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9'))) {
                keyb->push_head(c);
                state->change();
            } else {
                printf("Unhandled key: %b\n", c);
            }
    }    
    return ret;
}


AssemblySearchForm :: AssemblySearchForm(Browsable *node, TreeBrowser *tb, int level) : TreeBrowserState(node, tb, level)
{
    //default_color = 7;
    results = NULL;
}

AssemblySearchForm :: ~AssemblySearchForm()
{
    // Runs after ~TreeBrowserState has torn the results view down, because the
    // view deletes its 'previous' (this form) last.
    if (results) {
        delete results;
    }
}


void AssemblySearchForm :: send_query(void)
{
    mstring query;
    for(int i=0;i<children->get_elements();i++) {
        Browsable *b = (*children)[i];
        if (b->isSelectable()) {
            BrowsableQueryField *field = (BrowsableQueryField *)b;
            const char *name = field->getName();
            const char *value = field->getAqlString();
            if (strlen(value) == 0) {
                continue;
            }
            if (name[0] == '$') {
                continue;
            }
            if (query.length() > 0) {
                query += " & ";
            }
            query += "(";
            query += field->getName();
            query += ":";
            if (!field->isDropDown()) {
                query += "\"";
            }
            if ((strcasecmp(name, "rating") == 0) && (value[0] != '>')) {
                query += ">=";
            }
            query += value;
            if (!field->isDropDown()) {
                query += "\"";
            }
            query += ")";
        }
    }
    if (!query.length()) {
        browser->user_interface->popup("Queries cannot be empty!", BUTTON_OK);
        return;
    }
    printf("Query:\n%s\n", query.c_str());

    // Let the user know we are busy
    browser->window->getScreen()->set_status("Sending query...", browser->user_interface->color_status);

    JSON *response = assembly.send_query(query.c_str());
    // if (response) {
    //     puts(response->render());
    // }
    if (response) {
        if (response->type() == eList) {
            printf("Creating results view...\n");
            // The previous query's results view is already gone by the time the
            // form can be used again, so its results object is ours to drop.
            if (results) {
                delete results;
            }
            BrowsableQueryResults *rb = new BrowsableQueryResults((JSON_List *)response);
            results = rb;
            deeper = new AssemblyResultsView(rb, browser, 1);
            deeper->previous = this;
            int error;
        	deeper->children = rb->getSubItems(error);
        	int child_count = deeper->children->get_elements();
            printf("Number of results: %d.\n", child_count);
            browser->state = deeper;
        }
        delete response;
    } else if (assembly.answer_too_large()) {
        browser->window->getScreen()->set_status("", browser->user_interface->color_status);
        browser->user_interface->popup("Answer too large. Narrow the search.", BUTTON_OK);
        refresh = true; // draw the form again where the message was
    } else {
        browser->window->getScreen()->set_status("** Connection FAILED **", 10);
    }
}

// The form mixes unselectable spacers in with the query fields, and the cast is
// only valid for a field. send_query() guards the identical cast this way.
static BrowsableQueryField *as_query_field(Browsable *under_cursor)
{
    if (!under_cursor || !under_cursor->isSelectable()) {
        return NULL;
    }
    return (BrowsableQueryField *)under_cursor;
}

void AssemblySearchForm :: change(void)
{
    BrowsableQueryField *field = as_query_field(under_cursor);
    if (!field)
        return;

    char buffer[32];
    if ((field->getName())[0] == '$') {  // The dirtiest trick ever!
        send_query();
    } else if (field->isDropDown()) {
        browser->context(0);
        // refresh will take place, because the context menu disappears and refresh flag is set
    } else {
        // The value comes from the server, so its length is not ours to assume.
        // max_chars must be explicit too: it otherwise defaults to the window
        // width, which is unrelated to this buffer.
        const int edit_len = 26;
        strncpy(buffer, field->getStringValue(), sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = 0;
        browser->window->set_color(1);
        int edited = browser->user_interface->string_edit(buffer, edit_len, browser->window,
                                                          10, this->cursor_pos, edit_len);
        if (edited > 0) { // an aborted edit must not overwrite the field
            field->setStringValue(buffer);
        }
        // explicit refresh
        refresh = true;
        down(1);
    }
}

void AssemblySearchForm :: increase(void)
{
    BrowsableQueryField *field = as_query_field(under_cursor);
    if (!field)
        return;
    field->updown(1);
    update_selected();
}

void AssemblySearchForm :: decrease(void)
{
    BrowsableQueryField *field = as_query_field(under_cursor);
    if (!field)
        return;
    field->updown(-1);
    update_selected();
}

void AssemblySearchForm :: clear_entry(void)
{
    BrowsableQueryField *field = as_query_field(under_cursor);
    if (!field)
        return;
    field->reset();
    update_selected();
}

AssemblyResultsView :: AssemblyResultsView(Browsable *node, TreeBrowser *tb, int level) : TreeBrowserState(node, tb, level)
{
    //default_color = 7;
}

AssemblyResultsView :: ~AssemblyResultsView()
{
}

void AssemblyResultsView :: into()
{
    BrowsableQueryResult *item = (BrowsableQueryResult *)under_cursor;
    if (!item)
        return;

    deeper = new TreeBrowserState(item, browser, 2);
    deeper->previous = this;
    int error;
    deeper->children = item->getSubItems(error);
    browser->state = deeper;
    char cat[16];
    browser->path->cd("/a64");
    browser->path->cd(item->getId());
    sprintf(cat, "%d", item->getCategory());
    browser->path->cd(cat);
    int child_count = deeper->children->get_elements();
    printf("Number of entries: %d. Path = %s\n", child_count, browser->getPath());
}

void AssemblyResultsView :: get_entries()
{

}

BrowsableAssemblyRoot :: BrowsableAssemblyRoot(SearchServer *s)
{
    presets = NULL;
    server = s;
    title = "\em  ";
    title += s->name;
    title += " Search";
}

void BrowsableAssemblyRoot :: fetchPresets(void)
{
    assembly.select_server(server);
    presets = assembly.get_presets();
}

#include "browsable_root.h"
IndexedList<Browsable *> *BrowsableQueryResult :: getSubItems(int &error)
{
    // name, group, handle, event, date*, category*, subcat*, rating*, type*, repo*, latest, sort, order
    error = 0;
    if (children.get_elements() == 0) {
        JSON *j = assembly.request_entries(id.c_str(), category);
        if (j && j->type() == eObject) {
            JSON *content = ((JSON_Object *)j)->get("contentEntry");
            if (content && content->type() == eList) {
                JSON_List *list = (JSON_List *)content;
                for(int i=0; i < list->get_num_elements(); i++) {
                    JSON *el = (*list)[i];
                    if (el->type() == eObject) {
                        children.append(new BrowsableDirEntryAssembly(this, (JSON_Object *)el, id.c_str(), category));
                    }
                }
            }
        } else {
            error = 1;
        }
        // Each entry copied what it needs out of the tree, so nothing below
        // points into it once the loop is done.
        if (j) {
            delete j;
        }
    }
    return &children;
}

/*
 * The list of search services.
 *
 * Without a file there are two: Assembly 64 and the service of the official
 * firmware. /Flash/config/server.json replaces the list:
 *
 * { "assembly64": [ { "name": "My Home Server", "host": "192.168.1.64",
 *                     "port": 8000, "client-id": "Spiffy" }, ... ] }
 *
 * "name" and "host" are needed; "port", "client-id", "url-search",
 * "url-patterns", "url-entries" and "url-download" have defaults.
 */
SearchServer *AssemblyInGui :: servers[AssemblyInGui :: MAX_SERVERS];
const char *AssemblyInGui :: server_names[AssemblyInGui :: MAX_SERVERS];
BrowsableAssemblyRoot *AssemblyInGui :: roots[AssemblyInGui :: MAX_SERVERS];
int AssemblyInGui :: server_count = 0;

#define SERVER_FILE_DIR   "/Flash/config"
#define SERVER_FILE_NAME  "server.json"
#define SERVER_FILE_MAX   4096
#define SERVER_TEXT_MAX   96

static SearchServer assembly64_server = {
    "Assembly 64", "hackerswithstyle.se", ASSEMBLY_DEFAULT_PORT, "Spiffy",
    ASSEMBLY_URL_SEARCH, ASSEMBLY_URL_PATTERNS, ASSEMBLY_URL_ENTRIES, ASSEMBLY_URL_DOWNLOAD,
    NULL
};

static SearchServer commercial_server = {
    BRAND_SEARCH_SERVER, "commoserve.files.commodore.net", ASSEMBLY_DEFAULT_PORT, "Commodore",
    ASSEMBLY_URL_SEARCH, ASSEMBLY_URL_PATTERNS, ASSEMBLY_URL_ENTRIES, ASSEMBLY_URL_DOWNLOAD,
    NULL
};

// A text field of one entry: the default when absent, NULL when unusable.
// The result is a copy, or the default itself.
static const char *server_text(JSON_Object *entry, const char *key, const char *fallback, bool is_path)
{
    JSON *j = entry->get(key);
    if (!j) {
        return fallback;
    }
    if (j->type() != eString) {
        return NULL;
    }
    const char *text = ((JSON_String *)j)->get_string();
    int len = text ? strlen(text) : 0;
    if ((len == 0) || (len > SERVER_TEXT_MAX)) {
        return NULL;
    }
    if (is_path && (text[0] != '/')) {
        return NULL;
    }
    for (int i = 0; i < len; i++) {
        // these end up in the request line and the headers
        if (((unsigned char)text[i] < 0x20) || ((unsigned char)text[i] > 0x7E)) {
            return NULL;
        }
        if (is_path && (text[i] == ' ')) {
            return NULL;
        }
    }
    return strdup(text);
}

int AssemblyInGui :: load_custom_servers(void)
{
    int count = 0;
#ifndef RECOVERYAPP
    if (ConfigManager :: getConfigManager()->get_safe_mode()) {
        return 0;
    }

    char *text = (char *)malloc(SERVER_FILE_MAX);
    if (!text) {
        return 0;
    }
    uint32_t size = 0;
    FRESULT fres = FileManager :: getFileManager()->load_file(SERVER_FILE_DIR, SERVER_FILE_NAME,
            (uint8_t *)text, SERVER_FILE_MAX, &size);
    if ((fres != FR_OK) || (size == 0)) {
        free(text);
        return 0;
    }

    JSON *obj = NULL;
    convert_text_to_json_objects(text, (size_t)size, 512, &obj);
    JSON *list = (obj && (obj->type() == eObject)) ? ((JSON_Object *)obj)->get("assembly64") : NULL;
    if (list && (list->type() == eList)) {
        JSON_List *l = (JSON_List *)list;
        for (int i = 0; (i < l->get_num_elements()) && (count < MAX_SERVERS); i++) {
            JSON *e = (*l)[i];
            if (!e || (e->type() != eObject)) {
                continue;
            }
            JSON_Object *entry = (JSON_Object *)e;
            int port = ASSEMBLY_DEFAULT_PORT;
            JSON *p = entry->get("port");
            if (p) {
                // a port that is not a number makes the entry unusable
                port = (p->type() == eInteger) ? ((JSON_Integer *)p)->get_value() : 0;
            }

            SearchServer *s = new SearchServer;
            s->name         = server_text(entry, "name",         NULL, false);
            s->host         = server_text(entry, "host",         NULL, false);
            s->client_id    = server_text(entry, "client-id",    assembly64_server.client_id, false);
            s->url_search   = server_text(entry, "url-search",   ASSEMBLY_URL_SEARCH,   true);
            s->url_patterns = server_text(entry, "url-patterns", ASSEMBLY_URL_PATTERNS, true);
            s->url_entries  = server_text(entry, "url-entries",  ASSEMBLY_URL_ENTRIES,  true);
            s->url_download = server_text(entry, "url-download", ASSEMBLY_URL_DOWNLOAD, true);
            s->port         = (uint16_t)port;
            s->presets      = NULL;

            if (!s->name || !s->host || !s->client_id || !s->url_search || !s->url_patterns ||
                !s->url_entries || !s->url_download || (port < 1) || (port > 65535) ||
                (strchr(s->host, ' ') != NULL)) {
                printf("server.json: entry %d skipped.\n", i);
                delete s; // the few copied strings of a bad entry are not worth tracking
                continue;
            }
            servers[count++] = s;
        }
    }
    if (obj) {
        delete obj;
    }
    free(text);
#endif
    return count;
}

int AssemblyInGui :: get_servers(void)
{
    if (server_count == 0) {
        server_count = load_custom_servers();
        if (server_count == 0) {
            servers[server_count++] = &assembly64_server;
            servers[server_count++] = &commercial_server;
        }
        for (int i = 0; i < server_count; i++) {
            server_names[i] = servers[i]->name;
            roots[i] = NULL;
            printf("Search service %d: %s (%s:%d)\n", i, servers[i]->name, servers[i]->host, servers[i]->port);
        }
    }
    return server_count;
}

BrowsableAssemblyRoot *AssemblyInGui :: getRoot(int selection)
{
    if ((selection < 0) || (selection >= get_servers())) {
        selection = 0;
    }
    assembly.select_server(servers[selection]);
    if (!roots[selection]) {
        roots[selection] = new BrowsableAssemblyRoot(servers[selection]);
    }
    if (!roots[selection]->isInitialized()) {
        roots[selection]->fetchPresets();
    }
    return roots[selection];
}

AssemblyInGui assembly_gui;
