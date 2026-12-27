#ifndef ASSEMBLY_H
#define ASSEMBLY_H

#include "json.h"
#include "http_request.h"
#include "mystring.h"
#include <stdint.h>

#define ASSEMBLY_DEFAULT_PORT  80
// Asks for the first 100 results. A plain "/leet/search/aql?query=" gets 20.
#define ASSEMBLY_URL_SEARCH    "/leet/search/aql/0/100?query="
// Room for the answer to a search: 100 results are 16 to 21 KB with the usual
// names, and a service of the user's own may send more.
#define ASSEMBLY_SEARCH_BODY   65536
#define ASSEMBLY_URL_PATTERNS  "/leet/search/aql/presets"
#define ASSEMBLY_URL_ENTRIES   "/leet/search/entries"
#define ASSEMBLY_URL_DOWNLOAD  "/leet/search/bin"

// One search service: where it is and how to ask it. The preset list is
// fetched once per service and stays with it, so that switching between
// services never frees anything a search form may still point at.
struct SearchServer
{
    const char *name;
    const char *host;
    uint16_t    port;
    const char *client_id;
    const char *url_search;
    const char *url_patterns;
    const char *url_entries;
    const char *url_download;
    JSON       *presets;
};

class Assembly
{
    SearchServer *server;
    int socket_fd;
    HTTPReqMessage response;
    SliceWait wait; // the same limit on a silent server as HttpRequest

    int   connect_to_server(void);
    void  close_connection(void);
    void  finish_request(mstring &request);
    JSON *receive_json(HTTPREQ_CALLBACK collect = collect_in_buffer);
    bool  too_large;
public:
    Assembly();
    ~Assembly() {
    }
    // All requests go to the selected service. NULL selects the built-in one.
    void  select_server(SearchServer *s);
    SearchServer *get_server(void) { return server; }
    static SearchServer *get_default_server(void);

    void *get_user_context() { return response.userContext; }
    JSON *get_presets(void);
    JSON *send_query(const char *query);
    // True when the last request got no result because the answer was larger than its buffer
    bool  answer_too_large(void) { return too_large; }
    JSON *request_entries(const char *id, int cat);
    void  request_binary(const char *id, int cat, int idx);
    void  request_binary(const char *path, const char *filename);
};

extern Assembly assembly;

#endif // ASSEMBLY_H