#include "assembly.h"
#include <sys/socket.h>
#include "netdb.h"
#include "pattern.h"
#include "u64.h"
#include "product.h"
#include "search_text.h"

#include "lwip/ip_addr.h"

// The service used when nothing else is selected: the one the firmware of
// the board has always talked to.
static SearchServer commodore_server = {
    "CommoServe", "commoserve.files.commodore.net", ASSEMBLY_DEFAULT_PORT, "Commodore",
    ASSEMBLY_URL_SEARCH, ASSEMBLY_URL_PATTERNS, ASSEMBLY_URL_ENTRIES, ASSEMBLY_URL_DOWNLOAD,
    NULL
};

static SearchServer assembly64_server = {
    "Assembly 64", "hackerswithstyle.se", ASSEMBLY_DEFAULT_PORT, "Spiffy",
    ASSEMBLY_URL_SEARCH, ASSEMBLY_URL_PATTERNS, ASSEMBLY_URL_ENTRIES, ASSEMBLY_URL_DOWNLOAD,
    NULL
};

Assembly assembly;

Assembly :: Assembly() : wait(NULL, HTTP_REQUEST_TIMEOUT_MS)
{
    server = get_default_server();
    socket_fd = -1;
    too_large = false;
}

SearchServer *Assembly :: get_default_server(void)
{
    return isCommodoreBoard() ? &commodore_server : &assembly64_server;
}

void Assembly :: select_server(SearchServer *s)
{
    server = s ? s : get_default_server();
}

// Everything of a request after the request target
void Assembly :: finish_request(mstring &request)
{
    request += " HTTP/1.1\r\n"
        "Accept-encoding: identity\r\n"
        "Host: ";
    request += server->host;
    if (server->port != 80) {
        char port[8];
        sprintf(port, ":%d", server->port);
        request += port;
    }
    request += "\r\n"
        "User-Agent: Assembly Query\r\n"
        "Client-Id: ";
    request += server->client_id;
    request += "\r\n"
        "Connection: close\r\n"
        "\r\n";
}

#include "attachment_writer.h"
void write_to_temp_a64(HTTPReqMessage *req, HTTPRespMessage *resp)
{
    TempfileWriter *writer = new TempfileWriter(req, resp, NULL, NULL, NULL);
    setup_multipart(req, &TempfileWriter::collect_wrapper, writer);
    req->userContext = writer;
}

int Assembly :: connect_to_server(void)
{
    int error;
    struct hostent my_host, *ret_host;
    struct sockaddr_in serv_addr;
    char buffer[1024];

    this->socket_fd = -1;
    InitReqMessage(&this->response);
    this->response.usedAsResponseFromServer = 1;

    // setup the connection
    memset((char *) &serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(server->port);

    // A home server is often given by address. gethostbyname_r in this lwIP
    // build does not accept a dotted address, so try that form first.
    ip_addr_t literal_ip;
    if (ipaddr_aton(server->host, &literal_ip)) {
        serv_addr.sin_addr.s_addr = literal_ip.addr;
    } else {
        ret_host = NULL;
        int result = gethostbyname_r(server->host, &my_host, buffer, 1024, &ret_host, &error);
        if (result) {
            printf("Result Get HostName: %d\n", result);
        }

        if (!ret_host) {
            printf("Could not resolve host '%s'.\n", server->host);
            return -1;
        }
        memcpy(&serv_addr.sin_addr.s_addr, ret_host->h_addr, ret_host->h_length);
    }

    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        printf("NO socket\n");
        return sock_fd;
    }

    wait.progress(); // the name lookup is not part of the wait
    if (connect_sliced(sock_fd, &serv_addr, wait) < 0) {
        printf("Connection failed.\n");
        close(sock_fd);
        return -1;
    }
    // printf("Connection succeeded.\n");
    set_socket_slices(sock_fd);
    this->socket_fd = sock_fd;
    return sock_fd;
}

void Assembly :: close_connection(void)
{
    if(socket_fd >= 0) {
        close(socket_fd);
    }
    socket_fd = -1;
}

JSON *Assembly :: get_presets(void)
{
    if (server->presets) {
        return server->presets;
    }

    mstring request("GET ");
    request += server->url_patterns;
    finish_request(request);

    if (connect_to_server() >= 0) {
        send(this->socket_fd, request.c_str(), request.length(), MSG_DONTWAIT);
        server->presets = receive_json();
        return server->presets;
    }
    return NULL;
}

// The JSON tree copies every key and value out of the response buffer, so the
// 16 KB body has no owner once the tree is built. Freeing it here keeps that
// out of every caller; only request_binary() hands its user context onwards.
JSON *Assembly :: receive_json(HTTPREQ_CALLBACK collect)
{
    wait.progress(); // the server waits for the response from here
    bool complete = get_response(socket_fd, collect, response, &wait);
    close_connection();
    t_BufferedBody *body = (t_BufferedBody *) response.userContext;
    response.userContext = NULL;
    if (!body) {
        return NULL;
    }
    // The reader leaves the escapes alone: search_text.h decodes them, and makes no control characters
    JSON *json = complete ? convert_buffer_to_json(body, JSON_RAW_STRINGS) : NULL;
    search_decode_strings(json); // titles and names as text, not as they are escaped in JSON
    too_large = body->overflow; // over the size limit, or over the token limit
    delete body;
    return json;
}

// The answer to a search is the one that can be large
static void collect_search_answer(HTTPReqMessage *req, HTTPRespMessage *resp)
{
    collect_in_buffer_up_to(req, ASSEMBLY_SEARCH_BODY);
}

JSON *Assembly :: send_query(const char *query)
{
    too_large = false;
    mstring encoded;
    url_encode(query, encoded);

    mstring request("GET ");
    request += server->url_search;
    request += encoded.c_str();
    finish_request(request);

    if (connect_to_server() >= 0) {
        send(this->socket_fd, request.c_str(), request.length(), MSG_DONTWAIT);
        return receive_json(collect_search_answer);
    }
    return NULL;
}

/* Example result from query:
[ 
{   "name" : "Jumpman Junior",  "id" : "237033",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Wattenscheider Cracking Service",  "year" : 0,  "rating" : 0,  "updated" : "2023-11-21"}, 
{   "name" : "Jumpman Junior",  "id" : "232391",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "N.O.W.S.E",  "year" : 1989,  "rating" : 0,  "updated" : "2023-05-11",  "released" : "1989-01-01"}, 
{   "name" : "Jumpman +",  "id" : "209120",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Cracker Force Nijmegen",  "year" : 0,  "rating" : 0,  "updated" : "2021-09-22"}, 
{   "name" : "Jumpman Junior +",  "id" : "208821",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Cracker Force Nijmegen",  "year" : 0,  "rating" : 0,  "updated" : "2021-09-20"}, 
{   "name" : "Jumpman Junior +",  "id" : "204685",  "category" : 7,  "siteCategory" : 17,  "siteRating" : 0,  "group" : "The Sir",  "year" : 0,  "rating" : 0,  "updated" : "2021-05-25"}, 
{   "name" : "Jumpman Junior +",  "id" : "200855",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Lion Heart",  "year" : 1985,  "rating" : 0,  "updated" : "2021-03-06",  "released" : "1985-01-01"}, 
{   "name" : "Jumpman Junior +",  "id" : "200276",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "RCS International",  "year" : 1987,  "handle" : "Tasco",  "rating" : 0,  "updated" : "2021-02-20",  "released" : "1987-06-16"}, 
{   "name" : "Jumpman Junior +",  "id" : "199939",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "The Ultimate Mayas",  "year" : 0,  "handle" : "Chico",  "rating" : 0,  "updated" : "2021-02-14"}, 
{   "name" : "Jumpman Junior",  "id" : "194399",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Feuerteufel",  "year" : 0,  "rating" : 0,  "updated" : "2020-08-10"}, 
{   "name" : "Jumpman Junior",  "id" : "193761",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Mr. 99",  "year" : 1984,  "rating" : 0,  "updated" : "2020-07-25",  "released" : "1984-01-01"}, 
{   "name" : "Jumpman Junior",  "id" : "193188",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "year" : 1984,  "rating" : 0,  "updated" : "2020-07-06",  "released" : "1984-01-01"}, 
{   "name" : "Jumpman +",  "id" : "185672",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Hulkamania",  "year" : 0,  "handle" : "Hibisch",  "rating" : 0,  "updated" : "2020-01-01"}, 
{   "name" : "Jumpman Junior +",  "id" : "173866",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Greg",  "year" : 0,  "rating" : 0,  "updated" : "2019-01-12"}, 
{   "name" : "Jumpman Junior Extended",  "id" : "168857",  "category" : 0,  "siteCategory" : 20,  "siteRating" : 0,  "group" : "Oleander",  "year" : 1984,  "rating" : 0,  "updated" : "2018-09-25",  "released" : "1984-01-01"}, 
{   "name" : "Jump Man BASIC",  "id" : "27487",  "category" : 16,  "siteCategory" : 0,  "siteRating" : 0,  "year" : 0,  "rating" : 0,  "updated" : "2018-09-08"}, 
{   "name" : "Jumpman",  "id" : "4000",  "category" : 16,  "siteCategory" : 0,  "siteRating" : 0,  "year" : 0,  "rating" : 0,  "updated" : "2018-09-08"}, 
{   "name" : "Jumpman Junior",  "id" : "4002",  "category" : 16,  "siteCategory" : 0,  "siteRating" : 0,  "year" : 0,  "rating" : 0,  "updated" : "2018-09-08"}, 
{   "name" : "Jumpman II",  "id" : "17360",  "category" : 16,  "siteCategory" : 0,  "siteRating" : 0,  "year" : 0,  "rating" : 0,  "updated" : "2018-09-08"}, 
{   "name" : "jumpman",  "id" : "1293",  "category" : 15,  "siteCategory" : 0,  "siteRating" : 0,  "group" : "epyx",  "year" : 0,  "rating" : 0,  "updated" : "2017-09-13"}, 
{   "name" : "jumpman junior",  "id" : "1294",  "category" : 15,  "siteCategory" : 0,  "siteRating" : 0,  "group" : "epyx",  "year" : 0,  "rating" : 0,  "updated" : "2017-09-13"} ]
*/

JSON *Assembly :: request_entries(const char *id, int cat)
{
    mstring enc_id;
    url_encode(id, enc_id);

    char buffer[16];
    sprintf(buffer, "/%d", cat);
    mstring request("GET ");
    request += server->url_entries;
    request += "/";
    request += enc_id.c_str();
    request += buffer;
    finish_request(request);

    if (connect_to_server() >= 0) {
        send(this->socket_fd, request.c_str(), request.length(), MSG_DONTWAIT);
        return receive_json();
    }
    return NULL;
}

/* Example result: entries (object)

{ 
  "contentEntry" : [ { 
  "path" : "jumpmanjunior-wcs.d64",
  "id" : 0
} ],
  "isContentByItself" : false
}

*/
void Assembly :: request_binary(const char *id, int cat, int idx)
{
    mstring enc_id;
    url_encode(id, enc_id);

    char buffer[64];
    sprintf(buffer, "/%s/%d/%d", enc_id.c_str(), cat, idx);
    request_binary(buffer, NULL);
}

void Assembly :: request_binary(const char *path, const char *filename)
{
    mstring request("GET ");
    request += server->url_download;
    request += path;
    if(filename) {
        request += "/";
        url_encode(filename, request);
    }
    finish_request(request);

    if (connect_to_server() >= 0) { // resets userContext to NULL
        send(this->socket_fd, request.c_str(), request.length(), MSG_DONTWAIT);
        wait.progress(); // the server waits for the response from here
        bool complete = get_response(this->socket_fd, write_to_temp_a64, response, &wait);
        close_connection();
        if (!complete) {
            // get_response has already aborted collection and closed the file.
            // Do not hand a partial download to the caller's cache path.
            TempfileWriter *writer = (TempfileWriter *)response.userContext;
            response.userContext = NULL;
            if (writer) {
                writer->remove_files();
                delete writer;
            }
        }
    }
 }

#if TEST
extern "C" {
    void outbyte(int c) { putc(c, stdout); }
}

int main(int argc, char **argv)
{
    JSON *results = assembly.send_query("(name:\"jumpman\") & (type:prg)");
    if (results) {
        puts(results->render());
        delete results;
    }

    JSON *json = assembly.request_entries("237033", 0);
    if (json) {
        puts(json->render());
        delete json;
    }

    JSON *json3 = assembly.request_entries("145050", 3);
    if (json3) {
        puts(json3->render());
        delete json3;
    }

    assembly.request_binary("237033", 0, 0);

    TempfileWriter *writer = (TempfileWriter *) assembly.get_user_context();
    if (writer) {
        printf("Writer file: %s\n", writer->get_filename(0));
        delete writer;
    }

    assembly.request_binary("145050", 3, 0);

    TempfileWriter *writer2 = (TempfileWriter *) assembly.get_user_context();
    if (writer2) {
        printf("Writer file: %s\n", writer2->get_filename(0));
        delete writer2;
    }
}
#endif
