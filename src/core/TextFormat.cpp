#include "core/TextFormat.h"

#include <locale.h>
#include <new>
#include <stdlib.h>
#include <string.h>
#if defined(PIRATES_MODERN)
#include <string>
#include <utility>

#include "core/Cp1251.h"
#include "core/Cp1252.h"
#endif

#include "core/IniFile.h"
#include "core/String.h"
#include "core/StringTable.h"
#if defined(PIRATES_MODERN)
#include "core/Utf8Text.h"
#endif
#include "game/GameGlobals.h"

enum {
    TEXT_CAPACITY = 4095,
};

// ---- The text formatter

static bool TextTranslates(const TextFormatter* formatter) {
    return g_pStringTable != NULL && formatter->m_language != LANGUAGE_ENGLISH_US;
}

static void DeleteStringTable(TextFormatter* formatter) {
    StringTable* table = formatter->m_stringTable;
    if (table != NULL) {
        delete table;
        formatter->m_stringTable = NULL;
    }
}

static void ReserveText(String* text, int capacity) {
    int length = text->Length();
    if (text->Capacity() < capacity) {
        text->Reallocate(capacity);
    }
    text->Header()->length = capacity;
    text->Header()->length = length;
}

static void SwapTexts(String** a, String** b) {
    String* t = *a;
    *a = *b;
    *b = t;
}

TextFormatter::TextFormatter() {
    ReserveText(&m_format, TEXT_CAPACITY);
    ReserveText(&m_text, TEXT_CAPACITY);
    m_language = LANGUAGE_ENGLISH_US;
    m_stringTable = NULL;
    m_outputSize = 0;
    m_output = NULL;
    m_tokenPrefix = '@';
#if !defined(PIRATES_LINUX)
    setlocale(LC_CTYPE, "");
#endif
    // Linux keeps the "C" locale: under glibc's Turkish or Azeri LC_CTYPE, strcasecmp("I", "i") is not 0 and every
    // case-insensitive compare of the game's and the effect compiler's identifiers breaks. Nothing here needs more
    // than "C" (no multibyte conversion; bytes above 127 are not letters in the UTF-8 locales either).
}

// Reads the tokens from text.ini: a [group] per token, its Type = __NUM ... __PLUR (anything else is a __STR), and
// for a __VAR its Value lines.
bool TextFormatter::LoadTokens(const char* iniPath) {
    String text;
    IniFile ini;
    bool loaded = iniPath != NULL;
    if (loaded && (loaded = ini.Load(iniPath)) != false) {
        ClearVariables();
        for (unsigned int i = 0; i < ini.m_groups.GetSize(); i++) {
            TextVariable* variable = new TextVariable;
#if defined(PIRATES_MODERN)
            variable->valuesAreUtf8 = ini.m_isUtf8;
#endif
            if (i < ini.m_groups.GetSize()) {
                text = ini.m_groups.GetAt(i)->name;
            }
            variable->name = text.m_chars;
            ini.SetGroup(text.m_chars);
            ini.GetString("Type", &text);
            if (_stricmp(text.m_chars, "__NUM") == 0) {
                variable->kind = TTK_NUMBER;
            } else if (_stricmp(text.m_chars, "__STR") == 0) {
                variable->kind = TTK_STRING;
            } else if (_stricmp(text.m_chars, "__CHAR") == 0) {
                variable->kind = TTK_CHAR;
            } else if (_stricmp(text.m_chars, "__VAR") == 0) {
                variable->kind = TTK_LIST;
                IniGroup* group = ini.m_current;
                text = "Value";
                for (unsigned int k = 0; k < group->keys.GetSize(); k++) {
                    IniKey* key = group->keys.GetAt(k);
                    if (_stricmp(text.m_chars, key->name.m_chars) == 0) {
                        key->value.Unescape();
                        TextVariable_AddValue(variable, &key->value);
                    }
                }
            } else if (_stricmp(text.m_chars, "__GEN") == 0) {
                variable->kind = TTK_GENERIC;
            } else if (_stricmp(text.m_chars, "__PER") == 0) {
                variable->kind = TTK_PERSON;
            } else if (_stricmp(text.m_chars, "__MALE") == 0) {
                variable->kind = TTK_MALE;
            } else if (_stricmp(text.m_chars, "__MP") == 0) {
                variable->kind = TTK_MALE_PLURAL;
            } else if (_stricmp(text.m_chars, "__FEMALE") == 0) {
                variable->kind = TTK_FEMALE;
            } else if (_stricmp(text.m_chars, "__FP") == 0) {
                variable->kind = TTK_FEMALE_PLURAL;
            } else if (_stricmp(text.m_chars, "__NEUTER") == 0) {
                variable->kind = TTK_NEUTER;
            } else if (_stricmp(text.m_chars, "__NP") == 0) {
                variable->kind = TTK_NEUTER_PLURAL;
            } else if (_stricmp(text.m_chars, "__SING") == 0) {
                variable->kind = TTK_SINGULAR;
            } else if (_stricmp(text.m_chars, "__PLUR") == 0) {
                variable->kind = TTK_PLURAL;
            } else {
                variable->kind = TTK_STRING;
            }
            m_variables.Add(variable);
        }
        if (m_variables.GetEffectiveSize() != 0) {
            qsort(m_variables.GetBase(), m_variables.GetSize(), sizeof(TextVariable*),
                  CompareVariableNamesDescending);
        }
    }
    text.Free();
    return loaded;
}

void TextFormatter::SelectDefaultLanguage(bool useBlockCache) {
    int language = LANGUAGE_ENGLISH_US;
    switch (PRIMARYLANGID(GetUserDefaultLangID())) {
    case LANG_GERMAN:
        language = LANGUAGE_GERMAN;
        break;
    case LANG_ENGLISH:
        language = LANGUAGE_ENGLISH_US;
        switch (SUBLANGID(GetUserDefaultLangID())) {
        case SUBLANG_ENGLISH_UK:
            if (HasStringTable(LANGUAGE_ENGLISH_UK)) {
                language = LANGUAGE_ENGLISH_UK;
            }
            break;
        case SUBLANG_ENGLISH_CAN:
            if (HasStringTable(LANGUAGE_ENGLISH_CANADA)) {
                language = LANGUAGE_ENGLISH_CANADA;
            }
            break;
        }
        break;
    case LANG_SPANISH:
        language = LANGUAGE_SPANISH;
        break;
    case LANG_FRENCH:
        language = LANGUAGE_FRENCH;
        break;
    case LANG_ITALIAN:
        language = LANGUAGE_ITALIAN;
        break;
    case LANG_RUSSIAN:
        language = LANGUAGE_RUSSIAN;
        break;
    case LANG_DUTCH:
        language = LANGUAGE_DUTCH;
        break;
    case LANG_PORTUGUESE:
        language = LANGUAGE_PORTUGUESE;
        if (SUBLANGID(GetUserDefaultLangID()) == SUBLANG_PORTUGUESE_BRAZILIAN &&
            HasStringTable(LANGUAGE_PORTUGUESE_BRAZIL)) {
            language = LANGUAGE_PORTUGUESE_BRAZIL;
        }
        break;
    }
    // A locale is an overlay of loose files. Mount it before checking its string table and loading text.ini.
    String localizationDirectory;
    GetLocalizationDirectory(language, &localizationDirectory);
    if (localizationDirectory.Length() != 0 && DoesPathExist(localizationDirectory.m_chars)) {
        String virtualRoot = localizationDirectory;
        virtualRoot += "/";
        MountAssetIndex(localizationDirectory.m_chars, virtualRoot.m_chars);
    }
    if (!HasStringTable(language)) {
        language = LANGUAGE_ENGLISH_US;
    }
    SetLanguage(language, useBlockCache);
}

void TextFormatter::SetLanguage(int language, bool useBlockCache) {
    String fileName;
    m_language = language;
    GetStringTableName(language, &fileName);
    if (fileName.Length() != 0 && AssetExists(fileName.m_chars)) {
        if (m_stringTable == NULL) {
            m_stringTable = new StringTable;
        }
        if (m_stringTable->Open(&fileName, useBlockCache, true) != STE_OK) {
            DeleteStringTable(this);
            g_pStringTable = NULL;
        }
    } else {
        DeleteStringTable(this);
    }
}

void TextFormatter::GetStringTableName(int language, String* name) {
    switch (language) {
    case LANGUAGE_DUTCH:
        *name = "str_NLD.STR";
        return;
    case LANGUAGE_ENGLISH_US:
        *name = "str_ENU.STR";
        return;
    case LANGUAGE_ENGLISH_UK:
        *name = "str_ENG.STR";
        return;
    case LANGUAGE_ENGLISH_CANADA:
        *name = "str_ENC.STR";
        return;
    case LANGUAGE_RUSSIAN:
        *name = "strings.tsv";
        return;
    case LANGUAGE_FRENCH:
        *name = "str_FRA.STR";
        return;
    case LANGUAGE_GERMAN:
        *name = "str_DEU.STR";
        return;
    case LANGUAGE_ITALIAN:
        *name = "str_ITA.STR";
        return;
    case LANGUAGE_PORTUGUESE:
        *name = "str_PTG.STR";
        return;
    case LANGUAGE_PORTUGUESE_BRAZIL:
        *name = "str_PTB.STR";
        return;
    case LANGUAGE_SPANISH:
        *name = "str_ESP.STR";
        return;
    }
    name->Clear();
}

void TextFormatter::GetLocalizationDirectory(int language, String* name) {
    switch (language) {
    case LANGUAGE_DUTCH:
        *name = "localization/nl";
        return;
    case LANGUAGE_ENGLISH_US:
        *name = "localization/en";
        return;
    case LANGUAGE_ENGLISH_UK:
        *name = "localization/en-gb";
        return;
    case LANGUAGE_ENGLISH_CANADA:
        *name = "localization/en-ca";
        return;
    case LANGUAGE_RUSSIAN:
        *name = "localization/ru";
        return;
    case LANGUAGE_FRENCH:
        *name = "localization/fr";
        return;
    case LANGUAGE_GERMAN:
        *name = "localization/de";
        return;
    case LANGUAGE_ITALIAN:
        *name = "localization/it";
        return;
    case LANGUAGE_PORTUGUESE:
        *name = "localization/pt";
        return;
    case LANGUAGE_PORTUGUESE_BRAZIL:
        *name = "localization/pt-br";
        return;
    case LANGUAGE_SPANISH:
        *name = "localization/es";
        return;
    }
    name->Clear();
}

String TextFormatter::GetLanguageCode() {
    String code;
    switch (m_language) {
    case LANGUAGE_DUTCH:
        code = "nld";
        break;
    case LANGUAGE_ENGLISH_US:
        code = "enu";
        break;
    case LANGUAGE_ENGLISH_UK:
        code = "eng";
        break;
    case LANGUAGE_ENGLISH_CANADA:
        code = "enc";
        break;
    case LANGUAGE_RUSSIAN:
        // GOG's loose text resources are named with the original _enu suffix; the locale overlay keeps those names.
        code = "enu";
        break;
    case LANGUAGE_FRENCH:
        code = "fra";
        break;
    case LANGUAGE_GERMAN:
        code = "deu";
        break;
    case LANGUAGE_ITALIAN:
        code = "ita";
        break;
    case LANGUAGE_PORTUGUESE:
        code = "ptg";
        break;
    case LANGUAGE_PORTUGUESE_BRAZIL:
        code = "ptb";
        break;
    case LANGUAGE_SPANISH:
        code = "esp";
        break;
    }
    return code;
}

// A language with no string table name counts as present.
bool TextFormatter::HasStringTable(int language) {
    // A locale may translate text.ini and loose text files without having a compiled string table yet.
    String localizationDirectory;
    GetLocalizationDirectory(language, &localizationDirectory);
    if (localizationDirectory.Length() != 0 && DoesPathExist(localizationDirectory.m_chars)) {
        return true;
    }
    String fileName;
    GetStringTableName(language, &fileName);
    return fileName.Length() == 0 || AssetExists(fileName.m_chars);
}

// The token the text starts with; a token matches when the text begins with its name.
int TextFormatter::FindVariable(const char* text) {
    for (unsigned int i = 0; i < m_variables.GetSize(); i++) {
        const String& name = m_variables.GetAt(i)->name;
        if (_strnicmp(name.m_chars, text, name.Length()) == 0) {
            return (int)i;
        }
    }
    return -1;
}

#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
char* TextFormatter::SetTextArgs(const char* format, ...) {
#else
char* TextFormatter::SetText(const char* format, ...) {
#endif
    va_list args;
    va_start(args, format);
    return FormatV(format, args, false);
}

#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
char* TextFormatter::AppendTextArgs(const char* format, ...) {
#else
char* TextFormatter::AppendText(const char* format, ...) {
#endif
    va_list args;
    va_start(args, format);
    return FormatV(format, args, true);
}

char* TextFormatter::FormatV(const char* format, va_list args, bool append) {
    String* out = &m_text;
    String* in = &m_format;
    *in = format;
    String* result = in;
    if (in->Length() != 0) {
        ExpandTokens(&in, &out, args);
        if (TextTranslates(this)) {
            Translate(&in, &out);
            ResolvePlaceholders(&in, &out);
        }
        result = out;
    }
    OnTextFormatted(result);
    if (m_output != NULL && m_outputSize > 0) {
        const size_t capacity = (size_t)m_outputSize;
        size_t used = 0;
        if (append) {
            while (used < capacity && m_output[used] != '\0') {
                ++used;
            }
            if (used == capacity) {
                m_output[capacity - 1] = '\0';
                used = capacity - 1;
            }
        }
        size_t available = capacity - used - 1;
        size_t count = strlen(result->m_chars);
        if (count > available) {
            count = available;
        }
        memmove(m_output + used, result->m_chars, count);
        m_output[used + count] = '\0';
    }
    return result->m_chars;
}

#if defined(PIRATES_MODERN)
// Lossless UTF-8 formatting for literal source text. This is intentionally separate from
// FormatV/ExpandTokens/Translate/ResolvePlaceholders, which retain their legacy String contract.
bool TextFormatter::FormatUtf8Literal(std::string_view source, Utf8Text* output) const {
    if (output == NULL) {
        return false;
    }

    Utf8Text sourceText;
    if (!Utf8Text::TryCreate(source, sourceText)) {
        return false;
    }

    // This API is deliberately literal-only. Do not accidentally run tokenized text
    // through the legacy placeholder machinery or hash a partially expanded string.
    if (source.find(m_tokenPrefix) != std::string_view::npos) {
        return false;
    }

    Utf8Text result;
    if (m_language != LANGUAGE_ENGLISH_US && m_stringTable != NULL) {
        // Match TextFormatter::Translate exactly: hash the original source bytes with
        // hash = hash * 33 + byte. In particular, do not decode, normalize, or re-encode
        // the key before hashing it.
        unsigned int hash = 0;
        for (char byte : source) {
            hash = hash * 33 + byte;
        }

        Utf8Text translation;
        if (m_stringTable->LookupUtf8(hash, &translation)) {
            result = std::move(translation);
        } else {
            result = std::move(sourceText);
        }
    } else {
        result = std::move(sourceText);
    }

    *output = std::move(result);
    return true;
}
#endif

static const char* GenderSuffix(int gender, bool plural) {
    switch (gender) {
    case NG_MALE:
        return plural ? "__MALE_PLURAL" : "__MALE";
    case NG_FEMALE:
        return plural ? "__FEMALE_PLURAL" : "__FEMALE";
    case NG_NEUTER:
        return plural ? "__NEUTER_PLURAL" : "__NEUTER";
    }
    return NULL;
}

// The suffix of a name token's placeholder, from the token's kind and the record's gender and plural flag.
static const char* NamePlaceholderSuffix(int kind, const NameRecord* record) {
    switch (kind) {
    case TTK_GENERIC:
        return GenderSuffix(record->gender, record->plural != 0);
    case TTK_PERSON:
        if (record->gender == NG_FEMALE) {
            return "__FEMALE";
        }
        if (record->gender == NG_MALE) {
            return "__MALE";
        }
        return NULL;
    case TTK_MALE:
        return "__MALE";
    case TTK_FEMALE:
        return "__FEMALE";
    case TTK_NEUTER:
        return "__NEUTER";
    case TTK_MALE_PLURAL:
        return "__MALE_PLURAL";
    case TTK_FEMALE_PLURAL:
        return "__FEMALE_PLURAL";
    case TTK_NEUTER_PLURAL:
        return "__NEUTER_PLURAL";
    case TTK_SINGULAR:
        return GenderSuffix(record->gender, false);
    case TTK_PLURAL:
        return GenderSuffix(record->gender, true);
    }
    return NULL;
}

#if defined(PIRATES_MODERN)
bool TextFormatter::FormatUtf8(
    std::string_view source,
    const std::vector<Utf8FormatArgument>& arguments,
    Utf8Text* output) const {
    if (output == NULL) {
        return false;
    }

    Utf8Text validatedSource;
    if (!Utf8Text::TryCreate(source, validatedSource)) {
        return false;
    }

    const bool translates = m_language != LANGUAGE_ENGLISH_US && m_stringTable != NULL;
    enum eNumericPlaceholderKind { NPK_NUMBER, NPK_CHARACTER };
    std::vector<std::string> numericValues;
    std::vector<eNumericPlaceholderKind> numericKinds;
    std::vector<std::string> stringValues;
    std::vector<std::string> nameValues;
    std::string expanded;
    std::string legacySourceKey;
    bool legacyKeyRepresentable = true;
    std::size_t argumentIndex = 0;

    const auto asciiEqualAt = [](std::string_view text, std::size_t offset,
                                 std::string_view expected) -> bool {
        if (offset > text.size() || expected.size() > text.size() - offset) return false;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            char actual = text[offset + i];
            char wanted = expected[i];
            if (actual >= 'A' && actual <= 'Z') actual = static_cast<char>(actual - 'A' + 'a');
            if (wanted >= 'A' && wanted <= 'Z') wanted = static_cast<char>(wanted - 'A' + 'a');
            if (actual != wanted) return false;
        }
        return true;
    };

    const auto validTokenName = [](const String& name) -> bool {
        const int length = name.Length();
        if (name.m_chars == NULL || length <= 0) return false;
        for (int i = 0; i < length; ++i) {
            const char c = name.m_chars[i];
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '_')) return false;
        }
        return true;
    };

    // Convert UTF-8 source literals into the exact configured legacy code page
    // for the catalogue key. A scalar not representable in that code page means
    // there can be no legacy key; the expanded UTF-8 result remains valid.
    const auto appendUtf8ToLegacy = [](std::string_view utf8, std::string& legacy) -> bool {
        std::size_t offset = 0;
        while (offset < utf8.size()) {
            char32_t cp = 0;
            std::size_t next = offset;
            if (Utf8::DecodeNext(utf8, offset, cp, next) != Utf8::DecodeStatus::Success) return false;
            unsigned char byte = 0;
#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1252
            if (!Cp1252::EncodeByte(cp, &byte)) return false;
#else
            if (!Cp1251::EncodeByte(cp, &byte)) return false;
#endif
            legacy.push_back(static_cast<char>(byte));
            offset = next;
        }
        return true;
    };

    const auto appendLiteral = [&](std::string_view literal) {
        expanded.append(literal.data(), literal.size());
        if (legacyKeyRepresentable && !appendUtf8ToLegacy(literal, legacySourceKey)) {
            legacyKeyRepresentable = false;
        }
    };
    const auto appendPlaceholder = [&](const std::string& spelling) {
        expanded += spelling;
        if (legacyKeyRepresentable) legacySourceKey += spelling;
    };

    const auto appendLegacyListValue = [&](const String& legacyValue) -> bool {
        std::string utf8Value;
        for (int i = 0; i < legacyValue.Length(); ++i) {
            const unsigned char byte = static_cast<unsigned char>(legacyValue.m_chars[i]);
            char32_t cp = 0;
#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1252
            if (!Cp1252::DecodeByte(byte, &cp)) return false;
#else
            if (!Cp1251::DecodeByte(byte, &cp) || cp == 0 || cp == 0xFFFD) return false;
#endif
            if (!Utf8::Encode(cp, utf8Value)) return false;
        }
        expanded += utf8Value;
        if (legacyKeyRepresentable) {
            legacySourceKey.append(legacyValue.m_chars, static_cast<std::size_t>(legacyValue.Length()));
        }
        return true;
    };

    std::size_t position = 0;
    while (position < source.size()) {
        const std::size_t marker = source.find(m_tokenPrefix, position);
        if (marker == std::string_view::npos) {
            appendLiteral(source.substr(position));
            break;
        }
        appendLiteral(source.substr(position, marker - position));
        const std::size_t tokenStart = marker + 1;
        TextVariable* variable = NULL;
        std::size_t tokenLength = 0;

        for (unsigned int i = 0; i < m_variables.GetSize(); ++i) {
            TextVariable* candidate = m_variables.GetAt(i);
            if (candidate == NULL || !validTokenName(candidate->name)) continue;
            const std::size_t length = static_cast<std::size_t>(candidate->name.Length());
            const std::string_view name(candidate->name.m_chars, length);
            if (length > tokenLength && asciiEqualAt(source, tokenStart, name)) {
                variable = candidate;
                tokenLength = length;
            }
        }
        if (variable == NULL || argumentIndex >= arguments.size()) return false;

        const Utf8FormatArgument& arg = arguments[argumentIndex++];
        switch (variable->kind) {
        case TTK_NUMBER: {
            if (arg.m_kind != Utf8FormatArgument::UFA_NUMBER) return false;
            const std::string number = std::to_string(arg.m_number);
            if (!translates) {
                expanded += number;
            } else if (arg.m_number == 1) {
                expanded += "1";
                if (legacyKeyRepresentable) legacySourceKey += "1";
            } else {
                const std::size_t index = numericValues.size();
                numericValues.push_back(number);
                numericKinds.push_back(NPK_NUMBER);
                std::string placeholder(1, m_tokenPrefix);
                placeholder += "__NUM";
                placeholder += std::to_string(index);
                appendPlaceholder(placeholder);
            }
            break;
        }
        case TTK_STRING: {
            if (arg.m_kind != Utf8FormatArgument::UFA_STRING) return false;
            const std::string value(arg.m_text.Bytes());
            if (!translates) {
                expanded += value;
            } else {
                const std::size_t index = stringValues.size();
                stringValues.push_back(value);
                std::string placeholder(1, m_tokenPrefix);
                placeholder += "__STR";
                placeholder += std::to_string(index);
                appendPlaceholder(placeholder);
            }
            break;
        }
        case TTK_CHAR: {
            if (arg.m_kind != Utf8FormatArgument::UFA_CHARACTER) return false;
            Utf8Text character;
            if (!character.AppendCodePoint(arg.m_character)) return false;
            const std::string value(character.Bytes());
            if (!translates) {
                expanded += value;
            } else {
                const std::size_t index = numericValues.size();
                numericValues.push_back(value);
                numericKinds.push_back(NPK_CHARACTER);
                std::string placeholder(1, m_tokenPrefix);
                placeholder += "__CHAR";
                placeholder += std::to_string(index);
                appendPlaceholder(placeholder);
            }
            break;
        }
        case TTK_LIST: {
            if (arg.m_kind != Utf8FormatArgument::UFA_LIST_INDEX ||
                variable->values == NULL || arg.m_listIndex >= variable->values->GetSize()) return false;
            const String& listValue =
                variable->values->GetAt(static_cast<unsigned int>(arg.m_listIndex));
            if (listValue.m_chars == NULL || listValue.Length() < 0) return false;

            if (variable->valuesAreUtf8) {
                Utf8Text value;
                const std::string_view bytes(listValue.m_chars,
                                             static_cast<std::size_t>(listValue.Length()));
                if (!Utf8Text::TryCreate(bytes, value)) return false;
                expanded.append(value.Bytes());
                if (legacyKeyRepresentable &&
                    !appendUtf8ToLegacy(value.Bytes(), legacySourceKey)) {
                    legacyKeyRepresentable = false;
                }
            } else if (!appendLegacyListValue(listValue)) {
                return false;
            }
            break;
        }
        case TTK_GENERIC:
        case TTK_PERSON:
        case TTK_MALE:
        case TTK_FEMALE:
        case TTK_NEUTER:
        case TTK_MALE_PLURAL:
        case TTK_FEMALE_PLURAL:
        case TTK_NEUTER_PLURAL:
        case TTK_SINGULAR:
        case TTK_PLURAL: {
            if (arg.m_kind != Utf8FormatArgument::UFA_NAME ||
                (arg.m_gender != NG_MALE && arg.m_gender != NG_FEMALE &&
                 arg.m_gender != NG_NEUTER)) return false;

            std::string suffix;
            switch (variable->kind) {
            case TTK_GENERIC:
                if (arg.m_gender == NG_MALE) suffix = arg.m_plural ? "__MALE_PLURAL" : "__MALE";
                else if (arg.m_gender == NG_FEMALE) suffix = arg.m_plural ? "__FEMALE_PLURAL" : "__FEMALE";
                else suffix = arg.m_plural ? "__NEUTER_PLURAL" : "__NEUTER";
                break;
            case TTK_PERSON:
                if (arg.m_gender == NG_MALE) suffix = "__MALE";
                else if (arg.m_gender == NG_FEMALE) suffix = "__FEMALE";
                break;
            case TTK_MALE: suffix = "__MALE"; break;
            case TTK_FEMALE: suffix = "__FEMALE"; break;
            case TTK_NEUTER: suffix = "__NEUTER"; break;
            case TTK_MALE_PLURAL: suffix = "__MALE_PLURAL"; break;
            case TTK_FEMALE_PLURAL: suffix = "__FEMALE_PLURAL"; break;
            case TTK_NEUTER_PLURAL: suffix = "__NEUTER_PLURAL"; break;
            case TTK_SINGULAR:
                if (arg.m_gender == NG_MALE) suffix = "__MALE";
                else if (arg.m_gender == NG_FEMALE) suffix = "__FEMALE";
                else suffix = "__NEUTER";
                break;
            case TTK_PLURAL:
                if (arg.m_gender == NG_MALE) suffix = "__MALE_PLURAL";
                else if (arg.m_gender == NG_FEMALE) suffix = "__FEMALE_PLURAL";
                else suffix = "__NEUTER_PLURAL";
                break;
            default: return false;
            }

            const std::string value(arg.m_text.Bytes());
            if (!translates) {
                expanded += value;
            } else {
                const std::size_t index = nameValues.size();
                nameValues.push_back(value);
                std::string placeholder(1, m_tokenPrefix);
                placeholder.append(variable->name.m_chars,
                                   static_cast<std::size_t>(variable->name.Length()));
                placeholder += suffix;
                placeholder += std::to_string(index);
                appendPlaceholder(placeholder);
            }
            break;
        }
        default:
            return false;
        }
        position = tokenStart + tokenLength;
    }

    if (argumentIndex != arguments.size()) return false;

    Utf8Text result;
    if (!Utf8Text::TryCreate(expanded, result)) return false;

    if (translates) {
        // The legacy formatter hashes its expanded narrow String. Catalogue keys
        // therefore use the configured legacy-codepage bytes, not UTF-8 output bytes.
        if (legacyKeyRepresentable) {
            unsigned int hash = 0;
            for (char byte : legacySourceKey) hash = hash * 33 + byte;
            Utf8Text translation;
            if (m_stringTable->LookupUtf8(hash, &translation)) {
                result = std::move(translation);
            }
        }

        // Match the legacy resolver's name-placeholder contract: the name token and
        // recognized gender suffix are syntax; the numbered index selects the name.
        // This permits translations to use another valid gender suffix for the same name.
        const auto parseIndex = [](std::string_view text, std::size_t start,
                                   std::size_t& end, std::size_t& index) -> bool {
            if (start >= text.size() || text[start] < '0' || text[start] > '9') return false;
            std::size_t value = 0;
            std::size_t cursor = start;
            while (cursor < text.size() && text[cursor] >= '0' && text[cursor] <= '9') {
                const std::size_t digit = static_cast<std::size_t>(text[cursor] - '0');
                if (value > (static_cast<std::size_t>(-1) - digit) / 10) return false;
                value = value * 10 + digit;
                ++cursor;
            }
            end = cursor;
            index = value;
            return true;
        };
        static const char* genderSuffixes[] = {
            "__NEUTER_PLURAL", "__MALE_PLURAL", "__FEMALE_PLURAL",
            "__NEUTER", "__MALE", "__FEMALE",
        };

        std::string resolved;
        const std::string_view translated = result.Bytes();
        std::size_t cursor = 0;
        while (cursor < translated.size()) {
            if (translated[cursor] != m_tokenPrefix) {
                resolved.push_back(translated[cursor++]);
                continue;
            }

            const std::size_t tokenStart = cursor + 1;
            std::size_t index = 0;
            std::size_t afterIndex = 0;
            if (asciiEqualAt(translated, tokenStart, "__NUM")) {
                if (!parseIndex(translated, tokenStart + 5, afterIndex, index) ||
                    index >= numericValues.size() || numericKinds[index] != NPK_NUMBER) return false;
                resolved += numericValues[index];
                cursor = afterIndex;
            } else if (asciiEqualAt(translated, tokenStart, "__CHAR")) {
                if (!parseIndex(translated, tokenStart + 6, afterIndex, index) ||
                    index >= numericValues.size() || numericKinds[index] != NPK_CHARACTER) return false;
                resolved += numericValues[index];
                cursor = afterIndex;
            } else if (asciiEqualAt(translated, tokenStart, "__STR")) {
                if (!parseIndex(translated, tokenStart + 5, afterIndex, index) ||
                    index >= stringValues.size()) return false;
                resolved += stringValues[index];
                cursor = afterIndex;
            } else {
                TextVariable* nameVariable = NULL;
                std::size_t nameLength = 0;
                for (unsigned int i = 0; i < m_variables.GetSize(); ++i) {
                    TextVariable* candidate = m_variables.GetAt(i);
                    if (candidate == NULL || !validTokenName(candidate->name) ||
                        candidate->kind < TTK_GENERIC || candidate->kind > TTK_PLURAL) continue;
                    const std::size_t length = static_cast<std::size_t>(candidate->name.Length());
                    const std::string_view name(candidate->name.m_chars, length);
                    if (length > nameLength && asciiEqualAt(translated, tokenStart, name)) {
                        nameVariable = candidate;
                        nameLength = length;
                    }
                }
                if (nameVariable == NULL) return false;

                std::size_t indexStart = tokenStart + nameLength;
                for (std::size_t i = 0;
                     i < sizeof(genderSuffixes) / sizeof(genderSuffixes[0]); ++i) {
                    const std::string_view suffix(genderSuffixes[i]);
                    if (asciiEqualAt(translated, indexStart, suffix)) {
                        indexStart += suffix.size();
                        break;
                    }
                }
                if (!parseIndex(translated, indexStart, afterIndex, index) ||
                    index >= nameValues.size()) return false;
                resolved += nameValues[index];
                cursor = afterIndex;
            }
        }

        Utf8Text resolvedText;
        if (!Utf8Text::TryCreate(resolved, resolvedText)) return false;
        result = std::move(resolvedText);
    }

    *output = std::move(result);
    return true;
}
#endif



// Writes the text of in into out with each token replaced by its argument. To translate, an argument is kept aside
// instead and a placeholder written: @__NUM<n>, @__STR<n>, @__CHAR<n>, @<token><gender suffix><n>, with n the
// argument's number in its list. A number 1 stays in the text, so that the translation can agree with it.
void TextFormatter::ExpandTokens(String** in, String** out, va_list args) {
    int position = (*in)->Find(m_tokenPrefix);
    if (position == -1) {
        SwapTexts(in, out);
        return;
    }
    m_numbers.RemoveAll();
    m_strings.RemoveAll();
    m_names.RemoveAll();
    (*out)->Clear();
    do {
        **out += (*in)->Left(position);
        **in = (*in)->Mid(position + 1, (*in)->Length() - (position + 1));

        int index = FindVariable((*in)->m_chars);
        if (index < 0) {
            (*out)->AppendChar(m_tokenPrefix);
        } else {
            TextVariable* variable = m_variables.GetAt(index);
            const String* value = NULL;
            switch (variable->kind) {
            case TTK_NUMBER: {
                int number = va_arg(args, int);
                if (!TextTranslates(this)) {
                    g_numberText.Format("%d", number);
                    value = &g_numberText;
                } else if (number == 1) {
                    **out += "1";
                } else {
                    g_numberText.Format("%d", m_numbers.GetSize());
                    m_numbers.Add(number);
                    (*out)->AppendChar(m_tokenPrefix);
                    **out += "__NUM";
                    value = &g_numberText;
                }
                break;
            }
            case TTK_STRING:
                if (TextTranslates(this)) {
                    g_numberText.Format("%d", m_strings.GetSize());
                    String* text = new String;
                    *text = va_arg(args, const char*);
                    m_strings.AddFirstEmpty(text);
                    (*out)->AppendChar(m_tokenPrefix);
                    **out += "__STR";
                    value = &g_numberText;
                } else {
                    **out += va_arg(args, const char*);
                }
                break;
            case TTK_CHAR:
                if (TextTranslates(this)) {
                    g_numberText.Format("%d", m_numbers.GetSize());
                    m_numbers.Add((char)va_arg(args, int));
                    (*out)->AppendChar(m_tokenPrefix);
                    **out += "__CHAR";
                    value = &g_numberText;
                } else {
                    (*out)->AppendChar((char)va_arg(args, int));
                }
                break;
            case TTK_LIST:
                value = variable->values->GetBase() + va_arg(args, int);
                break;
            case TTK_GENERIC:
            case TTK_PERSON:
            case TTK_MALE:
            case TTK_FEMALE:
            case TTK_NEUTER:
            case TTK_MALE_PLURAL:
            case TTK_FEMALE_PLURAL:
            case TTK_NEUTER_PLURAL:
            case TTK_SINGULAR:
            case TTK_PLURAL: {
#if defined(PIRATES_LINUX) || defined(PIRATES_MACOS)
                const NameRecord* record = va_arg(args, const NameRecord*);
#else
                const NameRecord* record = &va_arg(args, NameRecord);
#endif
                if (!TextTranslates(this)) {
                    value = &record->text;
                    break;
                }
                g_numberText.Format("%d", m_names.GetSize());
                String* text = new String;
                *text = record->text;
                if (variable->kind <= TTK_PERSON) {
                    m_names.Add(text);
                } else {
                    m_names.AddFirstEmpty(text);
                }
                (*out)->AppendChar(m_tokenPrefix);
                **out += variable->name;
                const char* suffix = NamePlaceholderSuffix(variable->kind, record);
                if (suffix != NULL) {
                    **out += suffix;
                }
                value = &g_numberText;
                break;
            }
            }
            if (value != NULL) {
                **out += *value;
            }
            int nameLength = m_variables.GetAt(index)->name.Length();
            **in = (*in)->Mid(nameLength, (*in)->Length() - nameLength);
        }
        position = (*in)->Find(m_tokenPrefix);
    } while (position != -1);
    if ((*in)->Length() != 0) {
        **out += **in;
    }
}

// Translates the text in out from the string table, looked up by a hash of the text, into in; copies it there
// unchanged when the table has no entry for it.
void TextFormatter::Translate(String** in, String** out) {
    if (!TextTranslates(this)) {
        SwapTexts(in, out);
        return;
    }
    unsigned int hash = 0;
    for (const char* c = (*out)->m_chars; c != NULL && *c != '\0'; c++) {
        hash = hash * 33 + *c;
    }
    if (!g_pStringTable->Lookup(hash, *in)) {
        **in = **out;
    }
}

// The length of the gender suffix a name placeholder starts with, 0 when none.
static int PlaceholderSuffixLength(const char* text) {
    if (_strnicmp(text, "__NEUTER_PLURAL", 15) == 0) {
        return 15;
    }
    if (_strnicmp(text, "__NEUTER", 8) == 0) {
        return 8;
    }
    if (_strnicmp(text, "__MALE_PLURAL", 13) == 0) {
        return 13;
    }
    if (_strnicmp(text, "__MALE", 6) == 0) {
        return 6;
    }
    if (_strnicmp(text, "__FEMALE_PLURAL", 15) == 0) {
        return 15;
    }
    if (_strnicmp(text, "__FEMALE", 8) == 0) {
        return 8;
    }
    return 0;
}

// Fills the placeholders ExpandTokens left in the (translated) text of in with the arguments it kept aside.
void TextFormatter::ResolvePlaceholders(String** in, String** out) {
    if (!TextTranslates(this)) {
        SwapTexts(in, out);
        return;
    }
    int position = (*in)->Find(m_tokenPrefix);
    if (position == -1) {
        SwapTexts(in, out);
        return;
    }
    (*out)->Clear();
    do {
        **out += (*in)->Left(position);
        **in = (*in)->Mid(position + 1, (*in)->Length() - (position + 1));

        const char* text = (*in)->m_chars;
        if (_strnicmp(text, "__STR", 5) == 0) {
            String* string = m_strings.RemoveAt(text[5] - '0');
            **out += *string;
            delete string;
            **in = (*in)->Mid(6, (*in)->Length() - 6);
        } else if (_strnicmp(text, "__NUM", 5) == 0) {
            g_numberText.Format("%d", m_numbers.GetBase()[text[5] - '0']);
            **out += g_numberText;
            **in = (*in)->Mid(6, (*in)->Length() - 6);
        } else if (_strnicmp(text, "__CHAR", 6) == 0) {
            (*out)->AppendChar((char)m_numbers.GetBase()[text[6] - '0']);
            **in = (*in)->Mid(7, (*in)->Length() - 7);
        } else {
            int index = FindVariable(text);
            if (index < 0) {
                (*out)->AppendChar(m_tokenPrefix);
            } else {
                int nameLength = m_variables.GetAt(index)->name.Length();
                **in = (*in)->Mid(nameLength, (*in)->Length() - nameLength);
                int suffixLength = PlaceholderSuffixLength((*in)->m_chars);
                String* name = m_names.RemoveAt((*in)->m_chars[suffixLength] - '0');
                **out += *name;
                delete name;
                **in = (*in)->Mid(suffixLength + 1, (*in)->Length() - (suffixLength + 1));
            }
        }
        position = (*in)->Find(m_tokenPrefix);
    } while (position != -1);
    if ((*in)->Length() != 0) {
        **out += **in;
    }
}

TextFormatter::~TextFormatter() {
    Reset();
}

void TextFormatter::Reset() {
    for (unsigned int i = 0; i < m_names.GetSize(); i++) {
        delete m_names.RemoveAt(i);
    }
    m_names.RemoveAll();
    for (unsigned int i = 0; i < m_strings.GetSize(); i++) {
        delete m_strings.RemoveAt(i);
    }
    m_strings.RemoveAll();
    ClearVariables();
    m_numbers.RemoveAll();
    if (m_stringTable != NULL) {
        delete m_stringTable;
        m_stringTable = NULL;
    }
}

void TextFormatter::ClearVariables() {
    for (unsigned int i = 0; i < m_variables.GetSize(); i++) {
        TextVariable* variable = m_variables.RemoveAt(i);
        if (variable != NULL) {
            if (variable->values != NULL) {
                variable->values->RemoveAll();
                delete variable->values;
                variable->values = NULL;
            }
            delete variable;
        }
    }
    m_variables.RemoveAll();
}

// The names in descending order, for qsort.
int __cdecl CompareVariableNamesDescending(const void* a, const void* b) {
    const TextVariable* first = *static_cast<TextVariable* const*>(a);
    const TextVariable* second = *static_cast<TextVariable* const*>(b);
    return -strcmp(first->name.m_chars, second->name.m_chars);
}

void TextVariable_AddValue(TextVariable* variable, const String* value) {
    if (variable->values == NULL) {
        variable->values = new NiTArray<String>;
    }
    variable->values->Add(*value);
}

// ---- The game's formatter

enum {
    PIRATE_WORD_COUNT = 32,
    PIRATE_SPEECH_MIN_LENGTH = 32,  // shorter texts get the words but no interjection
    PIRATE_SPEECH_MAX_INDENT = 10,  // nor texts whose first word starts this far in
    CANADIAN_MIN_LENGTH = 21,
    CANADIAN_MIN_END = 11,          // the last word must end past this
};

// What the pirate says instead of the word at the same index of s_plainWords. Whole words only.
static String s_pirateWords[PIRATE_WORD_COUNT] = {
    "I be", "he be", "He be", "she be", "She be", "ye be", "Ye be", "we be", "We be", "they be", "They be",
    "be", "be", "be", "ye", "Ye", "yer", "Yer", "yers", "Yers", "aye!", "Aye!", "arrr!", "Arrr!", "mateys",
    "Mateys", "booty", "scurvy bilge rats", "scurvy dog", "Avast, ye scurvy dog, an' have at thee",
    "is full of lazy, scurvy landlubbers!",
    "hoist the yardarms, swab the decks, and batten down the hatches! It's time fer some plunderin'! Yarrr",
};
static String s_plainWords[PIRATE_WORD_COUNT] = {
    "I'm", "he's", "He's", "she's", "She's", "you're", "You're", "we're", "We're", "they're", "They're",
    "am", "is", "are", "you", "You", "your", "Your", "yours", "Yours", "yes", "Yes", "hmmm", "Hmmm", "lads",
    "Lads", "cargo", "slackers", "pathetic creature", "En Garde", "needs plundering.",
    "prepare to set sail for further adventures",
};

PiratesTextFormatter g_textFormatter;

String PiratesTextFormatter::GetLanguageCode() {
    String code;
    code = "_" + TextFormatter::GetLanguageCode();
    _strupr(code.m_chars);
    if (m_language == LANGUAGE_ENGLISH_CANADA) {
        code = "_ENU";
    }
    return code;
}

void PiratesTextFormatter::OnTextFormatted(String* text) {
    if (g_bTalkLikeAPirateDay) {
        for (int i = 0; i < PIRATE_WORD_COUNT; i++) {
            int pos;
            int start = 0;
            while ((pos = text->FindWord(s_plainWords[i].m_chars, start)) >= 0) {
                text->Delete(pos, s_plainWords[i].Length());
                text->Insert(pos, s_pirateWords[i].m_chars);
                start = pos + 1;
            }
        }
        if (text->Length() >= PIRATE_SPEECH_MIN_LENGTH) {
            int first = 0;
            while (first < text->Length() && !IsAlnumChar(text->m_chars[first])) {
                first++;
            }
            if (first < PIRATE_SPEECH_MAX_INDENT) {
                unsigned int hash = 0;
                for (const char* p = text->m_chars; p != NULL && *p != '\0'; p++) {
                    hash = hash * 33 + *p;
                }
                // Three texts in seven.
                if (hash % 7 <= 2) {
                    switch (hash & 3) {
                    case 0:
                        text->Insert(first, "Shiver me timbers! ");
                        return;
                    case 1:
                        text->Insert(first, "Arrr! ");
                        return;
                    case 2:
                        text->Insert(first, "Avast! ");
                        return;
                    case 3:
                        text->Insert(first, "Ahoy! ");
                        return;
                    }
                }
            }
        }
    } else if (m_language == LANGUAGE_ENGLISH_CANADA && text->Length() >= CANADIAN_MIN_LENGTH) {
        int last = text->Length() - 1;
        while (last >= 0 && !IsAlnumChar(text->m_chars[last])) {
            last--;
        }
        if (last >= CANADIAN_MIN_END) {
            text->Insert(last + 1, ", eh?");
        }
    }
}

void PiratesTextFormatter::GetStringTableName(int language, String* name) {
    if (language == LANGUAGE_ENGLISH_US) {
        name->Clear();
        return;
    }
    TextFormatter::GetStringTableName(language, name);
}

void PiratesTextFormatter::SelectDefaultLanguage(bool useBlockCache) {
    TextFormatter::SelectDefaultLanguage(useBlockCache);
    if (m_language >= LANGUAGE_ENGLISH_US && m_language <= LANGUAGE_ENGLISH_LAST) {
        SYSTEMTIME now;
        GetLocalTime(&now);
        if (now.wMonth == 9 && now.wDay == 19) {
            g_bTalkLikeAPirateDay = true;
            g_bCanadian = false;
        }
    }
    // Canadian mode is an English variant; it must not replace the independent Russian locale.
    if (m_language == LANGUAGE_RUSSIAN) {
        return;
    }
    if (m_language == LANGUAGE_ENGLISH_CANADA) {
        if (!g_bCanadian) {
            SetLanguage(LANGUAGE_ENGLISH_US, useBlockCache);
        }
    } else if (g_bCanadian) {
        SetLanguage(LANGUAGE_ENGLISH_CANADA, useBlockCache);
    }
}

void ParseNameRecord(const String* line, NameRecord* name) {
    String part;
    int comma = line->ReverseFind(',');
    if (comma >= 0) {
        part = line->Left(comma);
        part.TrimStart();
        part.TrimEnd();
        name->text = part.m_chars;
        part = line->Mid(comma + 1, line->Length() - (comma + 1));
        part.TrimStart();
        part.TrimEnd();
        _strupr(part.m_chars);
        if (part.Find('M') >= 0) {
            name->gender = NG_MALE;
        } else if (part.Find('F') >= 0) {
            name->gender = NG_FEMALE;
        } else if (part.Find('N') >= 0) {
            name->gender = NG_NEUTER;
        }
        if (part.Find('S') >= 0) {
            name->plural = 0;
        } else if (part.Find('P') >= 0) {
            name->plural = 1;
        }
    } else {
        name->text = line->m_chars;
    }
}
