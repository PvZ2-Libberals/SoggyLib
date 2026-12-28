#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <jni.h>
#include <unistd.h>
#include "logging.h"
#include "memUtils.h"
#include "offsets.h"

typedef long      (*SaveBool_t)(uintptr_t, uintptr_t, char);
typedef long      (*ReadBool_t)(uintptr_t, uintptr_t, uintptr_t);
typedef long      (*BoardLayout_t)(uintptr_t);
typedef long      (*BoardZoom_t)(uintptr_t);
typedef void      (*ShakeBoard_t)(uintptr_t, int, int, float);
typedef bool      (*WeakPtrValid_t)(uintptr_t);
typedef uintptr_t (*StreetDinos_t)(uintptr_t, int, char);
typedef uintptr_t (*CreateTab_t)(uintptr_t, uint32_t, uintptr_t, uintptr_t, uintptr_t);
typedef long      (*AddWidget_t)(uintptr_t, uintptr_t, uint8_t, float);
typedef int       (*Dispatch_t)(uintptr_t, uint32_t, char);
typedef uintptr_t (*CreateCB_t)(uintptr_t, uint32_t, uintptr_t, char, int);
typedef void      (*StrCreate_t)(uintptr_t, const wchar_t*, uint32_t);
typedef long      (*AddLabel_t)(uintptr_t, uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef long      (*DrawPaths_t)(uintptr_t, uintptr_t);

static BoardLayout_t oBoardLayout;
static BoardZoom_t   oBoardZoom;
static StreetDinos_t oStreetDinos;
static CreateTab_t   oCreateTab;
static AddWidget_t   oAddWidget;
static Dispatch_t    oDispatch;
static CreateCB_t    oCreateCB;
static AddLabel_t    oAddLabel;
static DrawPaths_t   oDrawPaths;

static std::atomic<uintptr_t> g_base{0};

static uintptr_t getBase() {
    uintptr_t base = g_base.load(std::memory_order_acquire);
    if (!base) {
        base = getLibraryAddress("libPVZ2.so");
        g_base.store(base, std::memory_order_release);
    }
    return base;
}

template <typename T>
static inline T& at(uintptr_t ptr, uintptr_t offset) {
    return *(T*)(ptr + offset);
}

static uintptr_t getApp() {
    uintptr_t base = getBase();
    return base ? at<uintptr_t>(base, OFF_G_DisplayInfo) : 0;
}

struct GameString {
    uint64_t flag = 0x21;
    uint64_t size;
    char*    data;

    explicit GameString(const char* text) : size(strlen(text)), data((char*)operator new(0x20)) {
        strcpy(data, text);
    }
    ~GameString() { if (flag & 1) operator delete(data); }

    GameString(const GameString&) = delete;
    GameString& operator=(const GameString&) = delete;
};

static constexpr const char* kHighViewKey = "UseHighViewAngle";
static bool g_highView = true;
static bool g_highViewLoaded = false;

static bool getHighView() {
    if (g_highViewLoaded) return g_highView;

    uintptr_t app = getApp();
    if (!app) return g_highView;

    GameString key(kHighViewKey);
    auto readBool = (ReadBool_t)(getBase() + OFF_PersistReadBool);
    if (readBool(app, (uintptr_t)&key, app + CONFIG_USE_HIGH_VIEW_ANGLE))
        g_highView = at<uint8_t>(app, CONFIG_USE_HIGH_VIEW_ANGLE) != 0;

    g_highViewLoaded = true;
    LOGI("UseHighViewAngle=%d", (int)g_highView);
    return g_highView;
}

static void setHighView(bool on) {
    uintptr_t app = getApp();
    if (!app || getHighView() == on) return;

    g_highView = on;
    at<uint8_t>(app, CONFIG_USE_HIGH_VIEW_ANGLE) = on;

    uintptr_t manager = at<uintptr_t>(getBase(), OFF_PersistManager);
    if (!manager) return;
    GameString key(kHighViewKey);
    ((SaveBool_t)(getBase() + OFF_PersistSave))(manager, (uintptr_t)&key, on);
}

static constexpr float kFullLawnMinAspect = 1.69335f;

static uintptr_t g_currentBoard = 0;
static uintptr_t g_alignedBoard = 0;
static uintptr_t g_shakenBoard  = 0;
static int       g_nativeOrigin = 0;
static int       g_alignedLeft  = 0;

static bool isAligned(uintptr_t board) {
    return board && board == g_alignedBoard && at<int>(board, BOARD_270) == g_alignedLeft;
}

static void restoreBoard(uintptr_t board) {
    if (isAligned(board)) {
        at<int>(board, BOARD_270)      = g_nativeOrigin;
        at<int>(board, BOARD_CAMERA_X) = g_nativeOrigin;
    }
    g_alignedBoard = 0;
}

static void refreshCamera(uintptr_t board) {
    if (board == g_shakenBoard) return;

    uintptr_t base = getBase();
    if (!((WeakPtrValid_t)(base + OFF_WeakPtrValid))(board + BOARD_ACTION_MGR)) return;

    g_shakenBoard = board;
    ((ShakeBoard_t)(base + OFF_ShakeBoard))(board, 0, 0, 0.01f);
}

static void alignBoard(uintptr_t board, int left) {
    if (!isAligned(board)) {
        g_nativeOrigin = at<int>(board, BOARD_270);
        g_alignedBoard = board;
        g_shakenBoard  = 0;
    }

    g_alignedLeft = left;
    at<int>(board, BOARD_270)      = left;
    at<int>(board, BOARD_284)      = left;
    at<int>(board, BOARD_CAMERA_X) = left;
    refreshCamera(board);
}

static void alignFullLawn(uintptr_t board, int screenW, int screenH) {
    if ((float)screenW / screenH <= kFullLawnMinAspect) {
        at<int>(board, BOARD_CAMERA_X) = at<int>(board, BOARD_270);
        return;
    }

    int left  = at<int>(board, BOARD_283);
    int right = at<int>(board, BOARD_286);
    if (right <= left || left > 0 || -left > screenW) return;

    alignBoard(board, -left);
    at<int>(board, BOARD_285) = (left + right) / 2;
}

static void hideGrayBar(uintptr_t board, int screenW) {
    float zoom  = at<float>(board, BOARD_280);
    float pivot = at<float>(board, BOARD_281);
    int   left  = at<int>(board, BOARD_283);
    int   right = at<int>(board, BOARD_286);
    if (!(zoom >= 1.0f && pivot > 0.0f) || right <= left) return;

    float camera = std::ceil(pivot - (pivot + left) / zoom);
    if (camera >= 0.0f && camera <= screenW && camera < at<int>(board, BOARD_284))
        alignBoard(board, (int)camera);
}

static long hkBoardLayout(uintptr_t board) {
    bool fullLawn = getHighView();
    if (fullLawn) {
        at<float>(board, BOARD_280) = 1.0f;
    } else {
        restoreBoard(board);
        oBoardZoom(board);
    }

    long result = oBoardLayout(board);
    g_currentBoard = board;

    uintptr_t app = getApp();
    if (!app) return result;
    int screenW = at<int>(app, DISPLAYINFO_SCREEN_WIDTH);
    int screenH = at<int>(app, DISPLAYINFO_SCREEN_HEIGHT);
    if (screenW <= 0 || screenH <= 0) return result;

    if (fullLawn) alignFullLawn(board, screenW, screenH);
    else hideGrayBar(board, screenW);
    return result;
}

static long hkBoardZoom(uintptr_t board) {
    if (getHighView()) {
        long result = oBoardZoom(board);
        at<float>(board, BOARD_280) = 1.0f;
        return result;
    }

    if (!isAligned(board)) return oBoardZoom(board);

    at<int>(board, BOARD_270) = g_nativeOrigin;
    long result = oBoardZoom(board);
    at<int>(board, BOARD_270) = g_alignedLeft;
    return result;
}

static uintptr_t hkStreetDinos(uintptr_t ctx, int x, char spawnMode) {
    if (isAligned(g_currentBoard)) x += g_nativeOrigin - g_alignedLeft;
    return oStreetDinos(ctx, x, spawnMode);
}

static constexpr uint32_t kFullLawnId = 30;

static bool      g_injected = false;
static uintptr_t g_hiddenCB = 0;

static bool skip(uint32_t id) {
    switch (id) {
        case 7: case 8: case 9: case 10: case 12: case 15: case 18:
            return true;
        default:
            return false;
    }
}

static void addFullLawnCheckbox(uintptr_t page) {
    alignas(16) uint8_t label[24] = {};
    ((StrCreate_t)(getBase() + OFF_SettingsStringCreate))((uintptr_t)label, L"Full lawn (wide view)", 21);

    uintptr_t checkbox = oCreateCB(page, kFullLawnId, (uintptr_t)label, getHighView(), 0);
    uintptr_t container = at<uintptr_t>(page, SETTINGS_PAGE_CONTAINER);
    if (checkbox && container) oAddWidget(container, checkbox, 0, 0.0f);
}

static uintptr_t hkCreateTab(uintptr_t page, uint32_t id, uintptr_t title, uintptr_t iconN, uintptr_t iconS) {
    if (id == 3) {
        g_injected = false;
        g_hiddenCB = 0;
    }
    if (id == 6 && !g_injected && oCreateCB && oAddWidget) {
        g_injected = true;
        addFullLawnCheckbox(page);
    }

    // uncomment to hide ea's stuff
    // if (skip(id)) return 0;
    return oCreateTab(page, id, title, iconN, iconS);
}

static uintptr_t hkCreateCB(uintptr_t page, uint32_t id, uintptr_t label, char checked, int x) {
    if (id != 48) return oCreateCB(page, id, label, checked, x);

    uintptr_t checkbox = oCreateCB(page, id, label, 0, x);
    if (checkbox) g_hiddenCB = checkbox;
    return checkbox;
}

static long hkAddWidget(uintptr_t container, uintptr_t widget, uint8_t centered, float spacing) {
    if (!widget || widget == g_hiddenCB) return 0;
    return oAddWidget(container, widget, centered, spacing);
}

static int hkDispatch(uintptr_t page, uint32_t id, char checked) {
    if (id == kFullLawnId) {
        setHighView(checked != 0);
        at<uint8_t>(page, SETTINGS_PAGE_DIRTY) = 1;
        return 0;
    }
    if (id == 4) return 0;
    return oDispatch ? oDispatch(page, id, checked) : 0;
}

static const char* strAt(uintptr_t obj, uintptr_t offset) {
    uint64_t flag = at<uint64_t>(obj, offset);
    if (!flag) return "";
    return (flag & 1) ? at<const char*>(obj, offset + 0x10) : (const char*)(obj + offset + 1);
}

static const char* hiddenParent(uintptr_t event) {
    const char* narration = strAt(event, 0xD0);
    if (!narration[0]) return nullptr;
    return strcmp(narration, strAt(event, 0x80)) == 0 ? narration : nullptr;
}

static bool isNamed(uintptr_t event, const char* name) {
    return name && strcmp(strAt(event, 0x20), name) == 0;
}

static long hkDrawPaths(uintptr_t map, uintptr_t renderer) {
    uintptr_t groupEnd = at<uintptr_t>(map, 0x370);
    for (uintptr_t group = at<uintptr_t>(map, 0x368); group < groupEnd; group += 0x20) {
        uintptr_t path = at<uintptr_t>(group, 0x00);
        uintptr_t end  = at<uintptr_t>(group, 0x08);
        if (path >= end) continue;

        uintptr_t from = at<uintptr_t>(group, 0x18);
        const char* fromParent = hiddenParent(from);

        uintptr_t out = path;
        for (; path < end; path += 0x20) {
            uintptr_t to = at<uintptr_t>(path, 0x10);
            if (isNamed(to, fromParent) || isNamed(from, hiddenParent(to))) continue;
            if (out != path) memcpy((void*)out, (void*)path, 0x20);
            out += 0x20;
        }
        at<uintptr_t>(group, 0x08) = out;
    }
    return oDrawPaths(map, renderer);
}

static constexpr const char* kBuildDate = __DATE__ " " __TIME__;
static std::string g_versionLabel;

static std::string extract(const std::string& text, const char* tag) {
    size_t start = text.find(tag);
    if (start == std::string::npos) return "";
    start += strlen(tag);
    size_t end = text.find_first_of(" |\n\t", start);
    return text.substr(start, end == std::string::npos ? end : end - start);
}

static long hkAddLabel(uintptr_t page, uint32_t id, uintptr_t p, uintptr_t r, uintptr_t label, uintptr_t value) {
    if (id == 70 && value) {
        const auto& version = *(std::string*)value;
        g_versionLabel = "a:" + extract(version, "a:") + " | d:" + extract(version, "d:") + " | Build date: " + kBuildDate;
        value = (uintptr_t)&g_versionLabel;
    }
    return oAddLabel ? oAddLabel(page, id, p, r, label, value) : 0;
}

static void patchBuildDate() {
    if (uintptr_t app = getApp()) at<std::string>(app, 2312) = kBuildDate;
}

static void ApplyHooks() {
    uintptr_t base;
    while (!(base = getBase())) usleep(100000);
    LOGI("base = %p", (void*)base);

    getHighView();
    patchBuildDate();

    PVZ2HookFunction(OFF_SettingsAddWidget, (void*)hkAddWidget, (void**)&oAddWidget);
    PVZ2HookFunction(OFF_SettingsCreate,  (void*)hkCreateTab, (void**)&oCreateTab);
    PVZ2HookFunction(OFF_SettingsDispatch,  (void*)hkDispatch,  (void**)&oDispatch);
    PVZ2HookFunction(OFF_CheckboxCreate,  (void*)hkCreateCB,  (void**)&oCreateCB);
    PVZ2HookFunction(OFF_BoardZoom2,  (void*)hkBoardZoom, (void**)&oBoardZoom);
    PVZ2HookFunction(OFF_BoardLayout, (void*)hkBoardLayout, (void**)&oBoardLayout);
    PVZ2HookFunction(OFF_StreetDinos, (void*)hkStreetDinos, (void**)&oStreetDinos);
    PVZ2HookFunction(OFF_DrawPaths, (void*)hkDrawPaths, (void**)&oDrawPaths);
    PVZ2HookFunction(OFF_AddSettingLabel, (void*)hkAddLabel,  (void**)&oAddLabel);

    LOGI("Soggylib hooked");
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM*, void*) {
    std::thread(ApplyHooks).detach();
    return JNI_VERSION_1_6;
}
