#ifndef CORE_INIFILE_H
#define CORE_INIFILE_H

#include <NiColor.h>
#include <NiTArray.h>

#include "core/FileStream.h"
#include "core/String.h"
#include "game/GameTypes.h"

// Ini files: [group] lines and key = value lines; a .pse file is the same text, encrypted (every character one up,
// String::Encrypt).

struct IniKey {
    String name;
    String value;
    int intValue;
    float floatValue;
};

struct IniGroup {
    ~IniGroup();

    String name;
    NiTArray<IniKey*> keys;
};

// SetInt / SetFloat / SetString change a key of the current group that exists; PutInt / PutFloat / PutString add it
// when it does not. A key keeps its text and its int and float readings of it.
struct IniFile {
    ~IniFile();

    bool Load(const char* path);
    bool Parse(const char* path);
    bool SetGroup(const char* name);
    bool AddGroup(const char* name);
    bool GetInt(const char* key, int* value);
    bool GetFloat(const char* key, float* value);
    bool GetText(const char* key, char* buffer);
    bool GetString(const char* key, String* value);
    bool SetInt(const char* key, const int* value);
    bool SetFloat(const char* key, const float* value);
    bool SetString(const char* key, const char* value);
    bool PutInt(const char* key, const int* value);
    bool PutFloat(const char* key, const float* value);
    bool PutString(const char* key, const char* value);
    bool Save(const char* path, bool encrypt);

    IniKey* CurrentKey(int index) { return m_current->keys.GetAt(index); }

    NiTArray<IniGroup*> m_groups;
    IniGroup* m_current;
#if defined(PIRATES_MODERN)
    bool m_isUtf8;  // set by Parse from the text file's byte-order mark
#endif
};

// Reads an ini value "r,g,b" (0..255 each) into a colour (0..1 each); the commas in text are overwritten.
void ParseColorText(char* text, NiColor* color);

// A file in the current directory under a fresh temporary name, deleted when closed.
class TempFile : public FileStream {
public:
    TempFile();
    virtual ~TempFile();

    String m_path;
};

#endif
