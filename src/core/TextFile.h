#ifndef CORE_TEXTFILE_H
#define CORE_TEXTFILE_H

#include <NiTArray.h>

#include "core/AssetIndex.h"
#include "core/String.h"
#include "game/GameTypes.h"

// An asset stream that holds a whole text file in memory, as narrow or as wide characters: 8-bit or UTF-16 text,
// from disk or from a pack. In memory (read mode) positions and lengths are in characters of the text held.
class TextFileStream : public AssetStream {
public:
    TextFileStream() : m_bWide(0), m_readPos(0), m_textStart(0)
#if defined(PIRATES_MODERN)
        , m_isUtf8(false)
#endif
    {}
    virtual ~TextFileStream();

    virtual int Close();
    virtual DWORD GetLength();
    virtual DWORD Seek(LONG distance, DWORD method);
    virtual DWORD Read(void* dest, DWORD count);
    virtual DWORD Write(const void* data, DWORD count);

    // Opens the file, reads its byte-order mark, and in read mode reads the whole text.
    int OpenText(const char* path, eFileMode mode, eFileFlags flags, int bufferSize);
    bool AtEnd() {
        return Seek(0, FILE_CURRENT) >= GetLength();
    }

    // Reads the byte-order mark: sets m_bWide and leaves the stream after the mark.
    void DetectEncoding();
    // Reads the whole text (after the mark) into m_text or m_wideText.
    void LoadText();
    // A line without its line break, read as the file's characters and narrowed when they are wide.
    int ReadLineNarrow(String* line);
    // A line of an 8-bit file (0 for a wide one); returns its length.
    int ReadLine(String* line);
    // A line of a UTF-16 file (0 for an 8-bit one); returns its length.
    int ReadLineWide(WideString* line);
    // Writes the line and a line break in the file's characters.
    int WriteLine(String* line);
    int WriteNarrowLine(String* line);
    int WriteWideLine(WideString* line);
    bool ReadCharNarrow(char* c);
    bool ReadChar(char* c);
    bool ReadWideChar(wchar_t* c);
    // Steps back over c (nothing for a NUL).
    void UnreadChar(char c);

    int m_bWide;
    String m_text;
    WideString m_wideText;
    int m_readPos;    // in memory: the next character to read
    int m_textStart;  // the first byte after the byte-order mark
#if defined(PIRATES_MODERN)
    bool m_isUtf8;    // true only for a UTF-8 BOM; legacy 8-bit files remain code-page text
#endif
};

__forceinline int TextFileStream::OpenText(const char* path, eFileMode mode, eFileFlags flags, int bufferSize) {
    int result = AssetStream::Open(path, mode, flags, bufferSize);
    if (result == FR_Ok) {
        DetectEncoding();
        if (m_entry != NULL) {
            m_textStart = m_entry->position;
        } else {
            m_textStart = FileStream::Seek(0, FILE_CURRENT);
        }
        if (GetMode() == FM_Read) {
            LoadText();
        }
    }
    return result;
}

// Reads the rest of a text file into lines, one String per line; returns the length of the longest line.
unsigned int ReadTextLines(NiTArray<String>* lines, TextFileStream* file, bool unescape);
// Opens the text asset and reads its lines (ReadTextLines); 0 when it cannot be opened.
unsigned int ReadTextAssetLines(NiTArray<String>* lines, const char* path, bool unescape);

#endif
