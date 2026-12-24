#include "core/IniFile.h"

#include <new>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "core/AssetIndex.h"
#include "core/Remarks.h"
#include "core/String.h"
#include "core/TextFile.h"
#include "game/GameGlobals.h"

// ---- Ini files

enum {
    INI_COMMENT = ';',
    INI_GROUP_OPEN = '[',
    INI_GROUP_CLOSE = ']',
    INI_KEY_SEPARATOR = '=',
};

// Drops the extension after the last '.', a trailing '.' aside.
static void StripIniExtension(String* name) {
    int dot = name->ReverseFind('.');
    if (dot >= 0) {
        String stem = name->Left(dot);
        *name = stem;
    }
}

static void WriteIniLine(TextFileStream* file, String* line) {
    if (file->m_bWide == 1) {
        WideString wideLine;
        if (line->m_chars != NULL && (int)strlen(line->m_chars) >= 0) {
            String copy(line->m_chars, strlen(line->m_chars));
            WideString formatted;
            formatted.Format(L"%S", copy.m_chars);
            wideLine.Assign(formatted.m_chars, formatted.Length());
        }
        file->WriteWideLine(&wideLine);
    } else {
        file->WriteNarrowLine(line);
    }
}

IniFile::~IniFile() {
    while (m_groups.GetSize() != 0) {
        IniGroup* group = m_groups.RemoveEnd();
        if (group != NULL) {
            delete group;
        }
    }
}

// A .pse file next to the ini replaces it: it is decrypted into a temporary file, which is parsed.
bool IniFile::Load(const char* path) {
    String name;
    bool loaded = false;
    if (AssetExists(path)) {
        name = path;
        StripIniExtension(&name);
        name += ".pse";
        if (AssetExists(name.m_chars)) {
            String line;
            TempFile plain;
            TextFileStream file;
            if (file.OpenText(name.m_chars, FM_Read, FF_None, 0) == 0) {
                while (!file.AtEnd()) {
                    file.ReadLineNarrow(&line);
                    line.Decrypt();
                    int length = line.Length();
                    line.Unlock();
                    plain.FileStream::Write(line.m_chars, length);
                }
                file.Close();
                plain.FileStream::Close();
                loaded = Parse(plain.m_path.m_chars);
            }
        } else {
            loaded = Parse(path);
        }
    }
    return loaded;
}

bool IniFile::Parse(const char* path) {
    String line;
    TextFileStream file;
    bool parsed = false;
    m_current = NULL;
#if defined(PIRATES_MODERN)
    m_isUtf8 = false;
#endif
    if (file.OpenText(path, FM_Read, FF_None, 0) == 0) {
#if defined(PIRATES_MODERN)
        m_isUtf8 = file.m_isUtf8;
#endif
        while (!file.AtEnd()) {
            if (file.m_bWide == 1) {
                WideString wideLine;
                file.ReadLineWide(&wideLine);
                if (wideLine.m_chars != NULL && (int)wcslen(wideLine.m_chars) >= 0) {
                    WideString copy(wideLine.m_chars, wcslen(wideLine.m_chars));
                    String narrow;
                    narrow.Format("%S", copy.m_chars);
                    line.Assign(narrow.m_chars, narrow.Length());
                }
            } else {
                file.ReadLine(&line);
            }
            line.TrimStart();
            line.TrimEnd();
            int length = line.Length();
            if (length == 0 || line.m_chars[0] == INI_COMMENT) {
                continue;
            }
            if (line.m_chars[0] == INI_GROUP_OPEN && line.m_chars[length - 1] == INI_GROUP_CLOSE) {
                IniGroup* group = new IniGroup;
                line.TrimStart(INI_GROUP_OPEN);
                line.TrimEnd(INI_GROUP_CLOSE);
                group->name = line;
                m_groups.Add(group);
                m_current = group;
            } else if (m_current != NULL && length > 0) {
                int split = line.Find(INI_KEY_SEPARATOR);
                if (split > 0 && split < line.Length() - 1) {
                    IniKey* key = new IniKey;
                    String part = line.Left(split);
                    key->name = part;
                    key->name.TrimStart();
                    key->name.TrimEnd();
                    part = line.Mid(split + 1, line.Length() - (split + 1));
                    key->value = part;
                    key->value.TrimStart();
                    key->value.TrimEnd();
                    key->intValue = atoi(key->value.m_chars);
                    key->floatValue = (float)atof(key->value.m_chars);
                    m_current->keys.Add(key);
                }
            }
        }
        m_current = NULL;
        file.Close();
        parsed = true;
    }
    return parsed;
}

bool IniFile::SetGroup(const char* name) {
    for (unsigned int i = 0; i < m_groups.GetSize(); ++i) {
        IniGroup* group = m_groups.GetAt(i);
        if (_stricmp(group->name.m_chars, name) == 0) {
            m_current = m_groups.GetAt(i);
            OutputIniParserRemarksF(RL_Detail, "Group key set to: %s", name);
            return true;
        }
    }
    OutputIniParserRemarksF(RL_Warning, "Group key not found: %s", name);
    m_current = NULL;
    return false;
}

bool IniFile::AddGroup(const char* name) {
    if (!SetGroup(name)) {
        IniGroup* group = new IniGroup;
        group->name = name;
        m_groups.Add(group);
        m_current = group;
    }
    return true;
}

bool IniFile::GetInt(const char* key, int* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            int found = CurrentKey(i)->intValue;
            *value = found;
            OutputIniParserRemarksF(RL_Detail, "Key value found: %s (value = %d)", key, found);
            return true;
        }
    }
    OutputIniParserRemarksF(RL_Warning, "Key value not found: %s", key);
    return false;
}

bool IniFile::GetFloat(const char* key, float* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            float found = CurrentKey(i)->floatValue;
            *value = found;
            OutputIniParserRemarksF(RL_Detail, "Key value found: %s (value = %f)", key, (double)found);
            return true;
        }
    }
    OutputIniParserRemarksF(RL_Warning, "Key value not found: %s", key);
    return false;
}

bool IniFile::GetText(const char* key, char* buffer) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            strcpy(buffer, CurrentKey(i)->value.m_chars);
            OutputIniParserRemarksF(RL_Detail, "Key value found: %s (value = %s)", key, buffer);
            return true;
        }
    }
    OutputIniParserRemarksF(RL_Warning, "Key value not found: %s", key);
    return false;
}

bool IniFile::GetString(const char* key, String* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            const String* found = &CurrentKey(i)->value;
            value->Assign(found->m_chars, found->Length());
            OutputIniParserRemarksF(RL_Detail, "Key value found: %s (value = %s)", key, value->m_chars);
            return true;
        }
    }
    OutputIniParserRemarksF(RL_Warning, "Key value not found: %s", key);
    return false;
}

bool IniFile::SetInt(const char* key, const int* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            CurrentKey(i)->intValue = *value;
            CurrentKey(i)->floatValue = (float)*value;
            CurrentKey(i)->value.Format("%d", *value);
            return true;
        }
    }
    return false;
}

bool IniFile::SetFloat(const char* key, const float* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            CurrentKey(i)->intValue = (int)*value;
            CurrentKey(i)->floatValue = *value;
            CurrentKey(i)->value.Format("%f", (double)*value);
            return true;
        }
    }
    return false;
}

bool IniFile::SetString(const char* key, const char* value) {
    if (m_current == NULL) {
        return false;
    }
    for (unsigned int i = 0; i < m_current->keys.GetSize(); ++i) {
        if (_stricmp(CurrentKey(i)->name.m_chars, key) == 0) {
            CurrentKey(i)->value = value;
            CurrentKey(i)->intValue = atoi(CurrentKey(i)->value.m_chars);
            CurrentKey(i)->floatValue = (float)atof(CurrentKey(i)->value.m_chars);
            return true;
        }
    }
    return false;
}

bool IniFile::PutInt(const char* key, const int* value) {
    if (m_current == NULL) {
        return false;
    }
    if (!SetInt(key, value)) {
        IniKey* added = new IniKey;
        added->name = key;
        added->value.Format("%d", *value);
        added->intValue = *value;
        added->floatValue = (float)*value;
        m_current->keys.Add(added);
    }
    return true;
}

bool IniFile::PutFloat(const char* key, const float* value) {
    if (m_current == NULL) {
        return false;
    }
    if (!SetFloat(key, value)) {
        IniKey* added = new IniKey;
        added->name = key;
        added->value.Format("%f", (double)*value);
        added->intValue = (int)*value;
        added->floatValue = *value;
        m_current->keys.Add(added);
    }
    return true;
}

bool IniFile::PutString(const char* key, const char* value) {
    if (m_current == NULL) {
        return false;
    }
    if (!SetString(key, value)) {
        IniKey* added = new IniKey;
        added->name = key;
        added->value = value;
        added->intValue = atoi(added->value.m_chars);
        added->floatValue = (float)atof(added->value.m_chars);
        m_current->keys.Add(added);
    }
    return true;
}

bool IniFile::Save(const char* path, bool encrypt) {
    String name;
    String line;
    TextFileStream file;
    bool saved = false;
    if (path != NULL) {
        name = path;
        if (encrypt) {
            StripIniExtension(&name);
            name += ".pse";
        }
        if (file.AssetStream::Open(name.m_chars, FM_Write, FF_None, 0) == 0) {
            file.m_bWide = 0;
            if (file.m_entry != NULL) {
                file.m_textStart = file.m_entry->position;
            } else {
                file.m_textStart = file.FileStream::Seek(0, FILE_CURRENT);
            }
            for (unsigned int g = 0; g < m_groups.GetSize(); ++g) {
                IniGroup* group = m_groups.GetAt(g);
                line.Format("[%s]", group->name.m_chars);
                if (encrypt) {
                    line.Encrypt();
                }
                file.WriteLine(&line);
                for (unsigned int k = 0; k < group->keys.GetSize(); ++k) {
                    IniKey* key = group->keys.GetAt(k);
                    line.Format("%s = %s", key->name.m_chars, key->value.m_chars);
                    if (encrypt) {
                        line.Encrypt();
                    }
                    WriteIniLine(&file, &line);
                }
                if (line.m_chars != g_emptyText && line.Length() != 0) {
                    line.m_chars[0] = '\0';
                    line.Header()->length = 0;
                }
                if (encrypt) {
                    line.Encrypt();
                }
                WriteIniLine(&file, &line);
            }
            file.m_text.Free();
            file.m_wideText.Free();
            file.AssetStream::Close();
            saved = true;
        }
    }
    return saved;
}

IniGroup::~IniGroup() {
    while (keys.GetSize() != 0) {
        IniKey* key = keys.RemoveEnd();
        if (key != NULL) {
            delete key;
        }
    }
}

// ---- Temporary files

TempFile::~TempFile() {
    Close();
    DeleteFileA(m_path.m_chars);
    --g_tempFileCount;
}

TempFile::TempFile() {
    GetTempFileNameA(".", "fxs", 0, m_path.GetBuffer(MAX_PATH));
    m_path.ReleaseBuffer();
    Open(m_path.m_chars, FM_Write, FF_None, FILE_STREAM_BUFFER_SIZE);
    ++g_tempFileCount;
}

void ParseColorText(char* text, NiColor* color) {
#ifdef PIRATES_BUGFIX
    // The comma scans had no end test: a value with fewer than two commas was read and written past its end. They
    // stop at the end now, and a missing part reads 0.
    char* p = text;
    if (*p != 0) {
        while (*++p != ',' && *p != 0) {
        }
    }
    char* next = *p != 0 ? p + 1 : p;
    *p = 0;
    color->r = (float)atof(text) * (1.0f / 255.0f);
    text = next;
    p = next;
    while (*p != ',' && *p != 0) {
        p++;
    }
    next = *p != 0 ? p + 1 : p;
    *p = 0;
    color->g = (float)atof(text) * (1.0f / 255.0f);
    color->b = (float)atof(next) * (1.0f / 255.0f);
#else
    char* p = text;
    while (*++p != ',') {
    }
    *p = 0;
    color->r = (float)atof(text) * (1.0f / 255.0f);
    text = p + 1;
    while (*++p != ',') {
    }
    *p = 0;
    color->g = (float)atof(text) * (1.0f / 255.0f);
    color->b = (float)atof(p + 1) * (1.0f / 255.0f);
#endif
}
