#ifndef SEARCH_TEXT_H
#define SEARCH_TEXT_H

// The strings of a search service's answer, as text to show and to name files with.
//
// The answer must be read with JSON_RAW_STRINGS, which hands strings on as they stand in
// it, escapes and all. The JSON reader can decode them itself, but it makes a line break
// of \n, and decoding twice would spoil a title with a backslash in it.

#include "json.h"
#include <string.h>

static inline bool search_hex4(const char *s, unsigned int *value)
{
    unsigned int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = s[i];
        if ((c >= '0') && (c <= '9')) {
            v = (v << 4) | (unsigned int)(c - '0');
        } else if ((c >= 'a') && (c <= 'f')) {
            v = (v << 4) | (unsigned int)(c - 'a' + 10);
        } else if ((c >= 'A') && (c <= 'F')) {
            v = (v << 4) | (unsigned int)(c - 'A' + 10);
        } else {
            return false; // also the end of the string
        }
    }
    *value = v;
    return true;
}

// Decodes the escapes of a JSON string where it stands; the result is never longer.
// \" \\ and \/ become the character. Of \uXXXX a printable ASCII character becomes that
// character, anything from U+0080 up its UTF-8 bytes, and a surrogate pair one character.
// Nothing here makes a control character: \n \r \t \b \f, a \u below U+0020, U+007F and
// half a pair stay as the escape text. A title is shown in a list and names a file; a
// line break or a tab in it would shift the screen or make a name no file can have.
static inline void search_decode_escapes(char *s)
{
    char *out = s;
    while (*s) {
        if (s[0] != '\\') {
            *(out++) = *(s++);
            continue;
        }
        if ((s[1] == '"') || (s[1] == '\\') || (s[1] == '/')) {
            *(out++) = s[1];
            s += 2;
            continue;
        }
        if (s[1] != 'u') { // a control escape, or none at all: kept as it is written
            *(out++) = *(s++);
            if (*s) {
                *(out++) = *(s++);
            }
            continue;
        }
        unsigned int cp = 0, low = 0;
        int used = 0; // characters of the source this escape takes; 0 when it is left as text
        if (search_hex4(s + 2, &cp)) {
            used = 6;
            if ((cp >= 0xD800) && (cp <= 0xDBFF)) {
                if ((s[6] == '\\') && (s[7] == 'u') && search_hex4(s + 8, &low) && (low >= 0xDC00) && (low <= 0xDFFF)) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    used = 12;
                } else {
                    used = 0;
                }
            } else if (((cp >= 0xDC00) && (cp <= 0xDFFF)) || (cp < 0x20) || (cp == 0x7F)) {
                used = 0;
            }
        }
        if (!used) {
            *(out++) = *(s++);
            *(out++) = *(s++);
            continue;
        }
        if (cp < 0x80) {
            *(out++) = (char)cp;
        } else if (cp < 0x800) {
            *(out++) = (char)(0xC0 | (cp >> 6));
            *(out++) = (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            *(out++) = (char)(0xE0 | (cp >> 12));
            *(out++) = (char)(0x80 | ((cp >> 6) & 0x3F));
            *(out++) = (char)(0x80 | (cp & 0x3F));
        } else {
            *(out++) = (char)(0xF0 | (cp >> 18));
            *(out++) = (char)(0x80 | ((cp >> 12) & 0x3F));
            *(out++) = (char)(0x80 | ((cp >> 6) & 0x3F));
            *(out++) = (char)(0x80 | (cp & 0x3F));
        }
        s += used;
    }
    *out = 0;
}

// Decodes every string value of an answer. The names of the fields are left alone:
// they are looked up, not shown.
static inline void search_decode_strings(JSON *json)
{
    if (!json) {
        return;
    }
    if (json->type() == eString) {
        JSON_String *str = (JSON_String *)json;
        const char *text = str->get_string();
        if (strchr(text, '\\')) {
            char *work = new char[strlen(text) + 1];
            strcpy(work, text);
            search_decode_escapes(work);
            str->set_string(work);
            delete[] work;
        }
    } else if (json->type() == eList) {
        JSON_List *list = (JSON_List *)json;
        for (int i = 0; i < list->get_num_elements(); i++) {
            search_decode_strings((*list)[i]);
        }
    } else if (json->type() == eObject) {
        IndexedList<JSON *> *values = ((JSON_Object *)json)->get_values();
        for (int i = 0; i < values->get_elements(); i++) {
            search_decode_strings((*values)[i]);
        }
    }
}

#endif
