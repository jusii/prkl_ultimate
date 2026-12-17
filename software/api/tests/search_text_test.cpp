#include "../../io/usb/tests/host_test/host_test.h"
#include "../json.h"
#include "search_text.h"

#include <string>
#include <string.h>

extern "C" void outbyte(int)
{
}

namespace {

std::string decoded(const char *text)
{
    char buffer[128];
    strcpy(buffer, text);
    search_decode_escapes(buffer);
    return std::string(buffer);
}

// The value of "name" in a one-object answer: as the reader gives it, and as the search shows it
std::string name_read_from(const char *json_text, bool as_search)
{
    char buffer[256];
    strcpy(buffer, json_text);
    JSON *json = NULL;
    std::string result = "(not read)";
    if ((convert_text_to_json_objects(buffer, strlen(buffer), 32, &json) > 0) && json) {
        if (as_search) {
            search_decode_strings(json);
        }
        JSON *value = ((JSON_Object *)json)->get("name");
        if (value && (value->type() == eString)) {
            result = ((JSON_String *)value)->get_string();
        }
    }
    delete json;
    return result;
}

}

TEST(SearchTextTest, PrintableAsciiBecomesTheCharacter)
{
    EXPECT_EQ(std::string("Castles & Dungeons"), decoded("Castles \\u0026 Dungeons"));
    EXPECT_EQ(std::string("<A>~ "), decoded("\\u003c\\u0041\\u003E\\u007e\\u0020"));
    EXPECT_EQ(std::string("no escapes"), decoded("no escapes"));
    EXPECT_EQ(std::string(""), decoded(""));
}

TEST(SearchTextTest, OtherCharactersBecomeUtf8)
{
    EXPECT_EQ(std::string("\xC3\xA4"), decoded("\\u00e4"));         // a with dots
    EXPECT_EQ(std::string("\xE2\x82\xAC"), decoded("\\u20AC"));     // euro sign
    EXPECT_EQ(std::string("\xF0\x9F\x98\x80"), decoded("\\ud83d\\ude00")); // a surrogate pair
}

TEST(SearchTextTest, WhatCannotStandInAStringStaysAsText)
{
    EXPECT_EQ(std::string("a\\u0000b"), decoded("a\\u0000b"));
    EXPECT_EQ(std::string("a\\u000ab"), decoded("a\\u000ab"));
    EXPECT_EQ(std::string("\\u007f"), decoded("\\u007f"));
    EXPECT_EQ(std::string("\\ud83dx"), decoded("\\ud83dx"));        // half a pair
    EXPECT_EQ(std::string("\\ude00"), decoded("\\ude00"));
    EXPECT_EQ(std::string("\\u12"), decoded("\\u12"));              // cut short
    EXPECT_EQ(std::string("\\u00zz"), decoded("\\u00zz"));
}

TEST(SearchTextTest, QuoteBackslashAndSlashBecomeTheCharacter)
{
    EXPECT_EQ(std::string("say \"hi\""), decoded("say \\\"hi\\\""));
    EXPECT_EQ(std::string("a/b"), decoded("a\\/b"));
    EXPECT_EQ(std::string("C:\\dir"), decoded("C:\\\\dir"));
    EXPECT_EQ(std::string("a\\u0041"), decoded("a\\\\u0041"));      // an escaped backslash, then plain text
    EXPECT_EQ(std::string("\\\\"), decoded("\\\\\\\\"));
}

TEST(SearchTextTest, NoEscapeMakesAControlCharacter)
{
    EXPECT_EQ(std::string("a\\nb"), decoded("a\\nb"));
    EXPECT_EQ(std::string("\\r\\t\\b\\f"), decoded("\\r\\t\\b\\f"));
    EXPECT_EQ(std::string("\\\\n"), decoded("\\\\\\n"));        // a backslash, then the escape for a line break
    EXPECT_EQ(std::string("tail\\"), decoded("tail\\"));
    const char *all[] = { "\\n", "\\r", "\\t", "\\b", "\\f", "\\u0000", "\\u0001", "\\u001f", "\\u007f", "\\u000A" };
    for (unsigned int i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        std::string result = decoded(all[i]);
        bool clean = true;
        for (size_t n = 0; n < result.size(); n++) {
            unsigned char c = (unsigned char)result[n];
            if ((c < 0x20) || (c == 0x7F)) {
                clean = false;
            }
        }
        EXPECT_TRUE(clean);
    }
}

TEST(SearchTextTest, TheSearchDecodesTheValuesOfAnAnswer)
{
    EXPECT_EQ(std::string("Castles & Dungeons"), name_read_from("{ \"name\" : \"Castles \\u0026 Dungeons\", \"id\" : \"1\" }", true));
    EXPECT_EQ(std::string("plain"), name_read_from("{ \"id\" : 7, \"name\" : \"plain\" }", true));
    EXPECT_EQ(std::string("a \"b\" c/d\\e"), name_read_from("{ \"name\" : \"a \\\"b\\\" c\\/d\\\\e\" }", true));
    EXPECT_EQ(std::string("one\\ntwo"), name_read_from("{ \"name\" : \"one\\ntwo\" }", true));
}

TEST(SearchTextTest, StringsInListsAndInnerObjectsAreDecoded)
{
    char text[] = "[ { \"name\" : \"A \\u0026 B\", \"files\" : [ { \"path\" : \"dir\\/x \\u0041.d64\" }, \"t\\u0041il\" ] } ]";
    JSON *json = NULL;
    EXPECT_TRUE(convert_text_to_json_objects(text, strlen(text), 32, &json) > 0);
    search_decode_strings(json);
    JSON_Object *entry = (JSON_Object *)(*(JSON_List *)json)[0];
    EXPECT_EQ(std::string("A & B"), std::string(((JSON_String *)entry->get("name"))->get_string()));
    JSON_List *files = (JSON_List *)entry->get("files");
    EXPECT_EQ(std::string("dir/x A.d64"), std::string(((JSON_String *)((JSON_Object *)(*files)[0])->get("path"))->get_string()));
    EXPECT_EQ(std::string("tAil"), std::string(((JSON_String *)(*files)[1])->get_string()));
    delete json;
    search_decode_strings(NULL); // an answer that could not be read
}

TEST(SearchTextTest, TheNamesOfFieldsAreLeftAlone)
{
    // looked up as written, so an escaped name is not found under its plain form
    EXPECT_EQ(std::string("(not read)"), name_read_from("{ \"n\\u0061me\" : \"x\" }", true));
}

TEST(SearchTextTest, TheSharedReaderDoesNotDecode)
{
    // REST and the device's own JSON files get strings as they stand in the text
    EXPECT_EQ(std::string("Castles \\u0026 Dungeons"), name_read_from("{ \"name\" : \"Castles \\u0026 Dungeons\" }", false));
    EXPECT_EQ(std::string("a \\\"b\\\" c\\/d\\\\e"), name_read_from("{ \"name\" : \"a \\\"b\\\" c\\/d\\\\e\" }", false));
    JSON_String quoted("a \"b\" c\\d");
    EXPECT_EQ(std::string("\"a \"b\" c\\d\""), std::string(quoted.render())); // written as it is, too
}
