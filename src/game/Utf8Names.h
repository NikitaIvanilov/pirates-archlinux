#pragma once

#include "core/Utf8NamesCodec.h"

#include <string>

bool ResetUtf8NamesFromLegacy();
bool EnsureUtf8NamesInitialized();
bool ReconcileUtf8NamesWithLegacy();

const Utf8NamesCodec::Names& GetUtf8Names();
bool SetUtf8Names(const Utf8NamesCodec::Names& names);

bool SyncUtf8PlayerNameFromLegacy();
bool SyncUtf8PlayerShipNameFromLegacy(int index);
// Update the UTF-8 store first, then its byte-oriented compatibility mirror and snapshot.
bool SetUtf8PlayerName(const std::string& name, const std::string& legacyName);

std::string GetUtf8PlayerShipName(int index);
bool SetUtf8PlayerShipName(int index, const std::string& name);
bool SetUtf8PlayerShipName(int index, const std::string& name, const std::string& legacyName);
// Fleet mutation contract: after changing a legacy g_playerShipNames text slot (for example via
// AssignShipName), call the matching UTF-8 wrapper in the same operation. CP1251 name projection
// is not injective (U+2013/U+2014 and ASCII '-' can share byte 0x2D), so reconciliation cannot
// recover the original UTF-8 identity from legacy bytes alone. This wrapper moves the UTF-8 name
// and refreshes the destination snapshot; it intentionally does not clear the source slot.
bool MoveUtf8PlayerShipName(int fromIndex, int toIndex);
