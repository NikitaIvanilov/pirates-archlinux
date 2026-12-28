#include "utf8_name_lifecycle_support.h"

#include <cstdint>
#include <string>
#include <vector>

namespace LifecycleTest {
std::vector<std::uint8_t> disk;
std::size_t filePosition = 0;
bool fileExists = false;
std::string cityVersion = "1";
std::string Fixture(const char*) { return {}; }
}

bool g_bTalkLikeAPirateDay = false;
char g_bCanadian = 0;


#include <fstream>

#include "core/AssetIndex.h"
#include "core/Remarks.h"
#include "core/StringTable.h"
#include "core/Thread.h"
#include "render/SceneModel.h"

// Production TextFormat/StringTable code is linked in this target. Only the
// engine asset-index, archive and thread services remain at the test boundary.
StringTable* g_pStringTable = nullptr;
NiTArray<StringTable*>* g_openStringTables = nullptr;
int g_tempFileCount = 0;
Mutex g_fileMutex;
TlsSlot g_threadSlot;

AssetIndex* MountAssetIndex(const char*, const char*) { return nullptr; }

bool AssetExists(const char* path) {
    if (path == nullptr) return false;
    const std::string fullPath = std::string(PIRATES_TEST_SOURCE_DIR) + "/" + path;
    std::ifstream input(fullPath, std::ios::binary);
    return input.good();
}

bool OutputIniParserRemarksF(int, const char*, ...) { return true; }

DWORD FpkArchive::ReadEntry(DWORD, AssetEntry*, void*) {
    return 0;
}

unsigned int AssetEntry::Seek(LONG distance, DWORD method) {
    long long next = static_cast<long long>(position);
    if (method == FILE_BEGIN) {
        next = distance;
    } else if (method == FILE_CURRENT) {
        next += distance;
    } else if (method == FILE_END) {
        next = static_cast<long long>(size) + distance;
    }
    if (next < 0) next = 0;
    if (next > static_cast<long long>(size)) next = size;
    position = static_cast<unsigned int>(next);
    return position;
}

TlsSlot::~TlsSlot() {
    if (m_index != TLS_OUT_OF_INDEXES) TlsFree(m_index);
}

DWORD Thread::Wait(HANDLE handle, DWORD milliseconds) {
    return WaitForSingleObject(handle, milliseconds);
}

// Shipwright's non-Headless translation unit references the scene-model vtable;
// the refusal harness never constructs or renders a model.
unsigned int NiRefObject::ms_uiObjects = 0;
SceneModel::~SceneModel() {}
