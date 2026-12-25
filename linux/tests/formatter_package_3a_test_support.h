#pragma once

#include <string>
#include <vector>

struct Package3AEvent {
    std::string source;
    bool formatted;     // A usable string was produced by UTF-8 formatting or the legacy fallback.
    bool utf8Formatted; // True only when the UTF-8 formatter produced the published string.
    std::string text;
};

void Package3ARecord(const char* source, bool formatted, bool utf8Formatted, const char* text);
void Package3AReset();
const std::vector<Package3AEvent>& Package3AEvents();
bool Package3AHas(const char* source);
const Package3AEvent* Package3AFindLast(const char* source);

void Package3ASetInput(const std::vector<int>& keys);
extern int g_package3ATestShipIndex;
extern int g_package3ATestHitRegion;
extern int g_package3ATestMessageBoxCount;

void Package3AInitializeFormatter();
void Package3ASetPlayerNames();
void Package3AResetGameState();
void Package3AAddNameMetadataTranslation(int gender, int plural, const char* translated);
