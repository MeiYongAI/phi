#include "game.hpp"
#include "il2cpp.hpp"
#include <android/log.h>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace game {
using namespace il2cpp;
std::atomic<uint32_t> features{0};
std::atomic<bool> ready{false};
std::atomic<uint32_t> pendingAction{0};
ScoreRequest pendingScoreRequest{DiffAll, 1000000, 100.0f, 1};
std::atomic<int32_t> lastActionStatus{0};
namespace {
bool enabled(Feature feature) {
    return ready.load(std::memory_order_acquire) && (features.load(std::memory_order_relaxed) & feature);
}
Class* gameClass(const char* name) { return klass("Assembly-CSharp.dll", "", name); }

using Judge = bool(Object*, const Method*);
struct NoteBinding {
    Call<Judge> judge;
    Judge* original{};
    Field note, progress, isJudged;
    void bind(const char* name) {
        auto klass = gameClass(name);
        judge.bind(klass, "Judge", "System.Boolean", {});
        note = field(klass, "noteInfor", "ChartNote");
        progress = field(klass, "progressControl", "ProgressControl");
        isJudged = field(klass, "isJudged", "System.Boolean");
    }
};
NoteBinding click, drag, flick, hold;
Field noteTime, progressTime, holdJudged, holdMissed, holdOver, holdSafeFrame;

// The real Judge method keeps note removal, SFX, hit FX, ghost-note bookkeeping
// and score events. Only the input timing/state is supplied by AutoPlay.
bool judgeNote(NoteBinding& binding, Object* self, const Method* method) {
    if (!enabled(AutoPlay)) return binding.original(self, method);
    auto note = binding.note.get<Object*>(self);
    auto progress = binding.progress.get<Object*>(self);
    const float time = noteTime.get<float>(note);
    const float now = progressTime.get<float>(progress);
    if (now < time) return false;
    binding.isJudged.set(self, true);
    progressTime.set(progress, time);
    const bool done = binding.original(self, method);
    progressTime.set(progress, now);
    return done;
}
bool clickJudge(Object* self, const Method* method) { return judgeNote(click, self, method); }
bool dragJudge(Object* self, const Method* method) { return judgeNote(drag, self, method); }
bool flickJudge(Object* self, const Method* method) { return judgeNote(flick, self, method); }
bool holdJudge(Object* self, const Method* method) {
    if (!enabled(AutoPlay) || holdMissed.get<bool>(self) || holdOver.get<bool>(self))
        return hold.original(self, method);
    const auto note = hold.note.get<Object*>(self);
    const auto progress = hold.progress.get<Object*>(self);
    const float time = noteTime.get<float>(note);
    const float now = progressTime.get<float>(progress);
    if (now < time) return false;
    // Refresh the game's existing per-frame release grace. The original method
    // performs head Perfect, sustained visuals, tail scoring and cleanup.
    holdSafeFrame.set(self, 2);
    if (holdJudged.get<bool>(self)) return hold.original(self, method);
    hold.isJudged.set(self, true);
    progressTime.set(progress, time);
    const bool done = hold.original(self, method);
    progressTime.set(progress, now);
    return done;
}

Call<void(Object*, const Method*)> update, stopAudio;
Call<void(Object*, const Method*)> levelUpdate;
void (*originalLevelUpdate)(Object*, const Method*);
Call<Object*(const Method*)> mainInformation;
struct Color { float r, g, b, a; };
Call<Color(Object*, const Method*)> getMaskColor;
Call<void(Object*, Color, const Method*)> setMaskColor;
Call<Object*(Object*, const Method*)> getMaskTexture;
Call<void(Object*, Object*, const Method*)> setMaskTexture;
Call<Object*(Object*, Object*, const Method*)> getComponent;
Class* progressClass;
Field sceneSwitchMask, chartLoaded, judgeLineColorSetOver, inChallengeMode;
bool challengeMaskHeld = false;
Call<void(Object*, const Method*)> challengeAwake;
void (*originalChallengeAwake)(Object*, const Method*);
void beginChallengePresentation(Object* self, const Method* method) {
    originalChallengeAwake(self, method);
    // The next challenge card owns presentation from here, including the
    // final visit that routes to the three-song results. Release our image
    // at this scene boundary, not during the outgoing gameplay frame.
    if (challengeMaskHeld) {
        auto mask = sceneSwitchMask.get<Object*>(mainInformation());
        setMaskColor(mask, Color{0, 0, 0, 0});
        setMaskTexture(mask, nullptr);
        challengeMaskHeld = false;
    }
}
void updateLevelPresentation(Object* self, const Method* method) {
    // Intercept only the gameplay reveal. Later frames belong to the native
    // scene transition, including the challenge's additive scene lifecycle.
    if (!enabled(FastPass) || !chartLoaded.get<bool>(self) || judgeLineColorSetOver.get<bool>(self)) {
        originalLevelUpdate(self, method);
        return;
    }
    // The challenge's incoming screenshot lasts through this skipped level;
    // the next challenge card releases it in beginChallengePresentation.
    auto progress = getComponent(self, typeObject(progressClass));
    challengeMaskHeld = inChallengeMode.get<bool>(progress);
    auto mask = sceneSwitchMask.get<Object*>(mainInformation());
    auto texture = getMaskTexture(mask);
    const auto color = getMaskColor(mask);
    originalLevelUpdate(self, method);
    // LevelInformation clears BOTH the texture and opacity of the persistent
    // transition mask. Keep the incoming image through the end-of-frame
    // capture; an opaque RawImage with no texture would render solid white.
    setMaskTexture(mask, texture);
    setMaskColor(mask, color);
}
void (*originalUpdate)(Object*, const Method*);
Field progressLevel, progressAudio, progressOverTime, progressPlaying, levelOver, audioLoaded;
void progressUpdate(Object* self, const Method* method) {
    if (enabled(FastPass)) {
        auto level = progressLevel.get<Object*>(self);
        auto audio = progressAudio.get<Object*>(self);
        if (chartLoaded.get<bool>(level) && audioLoaded.get<bool>(audio) && !levelOver.get<bool>(level)) {
            // Completion precedes the normal audio-start deadline. End the
            // playing state so Update cannot schedule a released audio clip.
            progressPlaying.set(self, false);
            stopAudio(audio);
            levelOver.set(level, true);
            // Expire the game's end timer before this frame's Update. The
            // original method consumes it once and sets its own finished state.
            // No duplicated 1.2/3.5-second constants or separate challenge path.
            progressOverTime.set(self, std::numeric_limits<float>::infinity());
            __android_log_print(ANDROID_LOG_INFO, "Phi-Native", "Fast Pass: resources ready -> finish");
        }
    }
    originalUpdate(self, method);
}

Call<Object*(Object*, const Method*)> result;
Object* (*originalResult)(Object*, const Method*);
Call<void(Object*, float, const Method*)> setScore, setPercent;
Field scoreLevel, noteCount, resultPerfect, resultCombo;
std::array<Field, 5> resultFailures;
Object* levelResult(Object* self, const Method* method) {
    auto info = originalResult(self, method);
    if (!enabled(FastPass)) return info;
    const int notes = noteCount.get<int>(scoreLevel.get<Object*>(self));
    setScore(info, 1000000.0f);
    setPercent(info, 100.0f);
    resultPerfect.set(info, notes);
    resultCombo.set(info, notes);
    for (const auto& field : resultFailures) field.set(info, 0);
    __android_log_print(ANDROID_LOG_INFO, "Phi-Native", "Fast Pass result: %d Perfect", notes);
    return info;
}

Call<bool(Object*, Object*, const Method*)> spend;
bool (*originalSpend)(Object*, Object*, const Method*);
bool spendMoney(Object* self, Object* money, const Method* method) {
    return enabled(FreePurchase) || originalSpend(self, money, method);
}
using ItemConstructor = void(Object*, Object*, int, Object*, Object*, const Method*);
Call<ItemConstructor> itemConstructor;
ItemConstructor* originalItemConstructor;
Call<Object*(int, const Method*)> moneyForMB;
Field itemPrice;
void constructItem(Object* self, Object* song, int unlockType, Object* unlockInfo,
                   Object* chartUnlockInfo, const Method* method) {
    originalItemConstructor(self, song, unlockType, unlockInfo, chartUnlockInfo, method);
    if (enabled(FreePurchase) && itemPrice.get<Object*>(self))
        itemPrice.setObject(self, moneyForMB(0));
}

// One-shot main-thread actions: Unlock all collections & clear all songs/difficulties
Field infoCollectionControl, infoSongs;
Field colOriginalItems, colItems, colAvatars;
Call<void(Object*, const Method*)> getableGet;
Call<void(Object*, const Method*)> colReload, colEvaluate;
Call<Object*(Object*, const Method*)> songBaseGetAll;
Class* illustrationInfoClass;
Call<void(Object*, const Method*)> illustrationInfoCtor;
Field illustrationKeyField;
Field songIdField, songKeyField, songLevelsField;
Class* levelRecordClass;
Call<void(Object*, const Method*)> levelRecordCtor;
Field recScore, recAcc, recCombo;
Call<void(Object*, Object*, Object*, Object*, const Method*)> setSongRecord;
Call<void(Object*, const Method*)> updateRankingScore;
Call<void(const Method*)> willRenderCanvases;
void (*originalWillRenderCanvases)(const Method*);

template<class Fn>
int32_t forEachObject(Object* container, Fn&& fn) {
    if (!container) return 0;
    std::vector<Object*> snapshot;
    auto* cls = objectClass(container);
    const char* name = className(cls);
    // Snapshot elements first so mutations inside callbacks (e.g. Get() removing
    // unlocked items from a List<T>) never shift indices or throw out-of-range.
    if (name && std::strchr(name, '[')) {
        const uint32_t len = arrayLength(container);
        snapshot.reserve(len);
        for (uint32_t i = 0; i < len; ++i) snapshot.push_back(arrayObjectAt(container, i));
    } else {
        const auto* countMethod = methodByName(cls, "get_Count", 0, false);
        const auto* itemMethod = methodByName(cls, "get_Item", 1, false);
        auto getCount = reinterpret_cast<int32_t(*)(Object*, const Method*)>(entryPoint(countMethod));
        auto getItem = reinterpret_cast<Object*(*)(Object*, int32_t, const Method*)>(entryPoint(itemMethod));
        const int32_t count = getCount(container, countMethod);
        snapshot.reserve(count > 0 ? static_cast<size_t>(count) : 0);
        for (int32_t i = 0; i < count; ++i) snapshot.push_back(getItem(container, i, itemMethod));
    }
    for (Object* item : snapshot) fn(item);
    return static_cast<int32_t>(snapshot.size());
}

int32_t runUnlockCollections() {
    auto* main = mainInformation();
    if (!main) {
        __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "UnlockCollections: GameInformation.main is null");
        return -1;
    }
    auto* col = infoCollectionControl.get<Object*>(main);
    if (!col) {
        __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "UnlockCollections: getCollectionControl is null");
        return -2;
    }
    auto* origList = colOriginalItems.get<Object*>(col);
    auto* curList = colItems.get<Object*>(col);
    auto* avatars = colAvatars.get<Object*>(col);
    int32_t count = 0;
    auto unlockItem = [&](Object* item) {
        if (!item) return;
        getableGet(item);
        ++count;
    };
    const int32_t origCount = forEachObject(origList, unlockItem);
    const int32_t curCount = (origCount == 0) ? forEachObject(curList, unlockItem) : 0;
    const int32_t avatarCount = forEachObject(avatars, unlockItem);

    // Unlock song illustrations via IllustrationInfo (inherits GetableItem)
    int32_t illusCount = 0;
    auto* songBase = infoSongs.get<Object*>(main);
    if (songBase) {
        auto* allSongs = songBaseGetAll(songBase);
        forEachObject(allSongs, [&](Object* song) {
            if (!song) return;
            auto* key = songKeyField.get<Object*>(song);
            if (!key || stringLength(key) <= 0) return;
            auto* illus = newObject(illustrationInfoClass);
            if (!illus) return;
            illustrationInfoCtor(illus);
            illustrationKeyField.setObject(illus, key);
            getableGet(illus);
            ++illusCount;
            ++count;
        });
    }

    colEvaluate(col);
    colReload(col);
    __android_log_print(ANDROID_LOG_INFO, "Phi-Native",
        "UnlockCollections done: orig=%d curFallback=%d avatars=%d illus=%d total=%d",
        origCount, curCount, avatarCount, illusCount, count);
    return count;
}

static char asciiUpper(uint16_t ch) {
    if (ch >= 'a' && ch <= 'z') return static_cast<char>(ch - 'a' + 'A');
    return ch < 128 ? static_cast<char>(ch) : '?';
}

static uint32_t classifyDifficulty(Object* levelStr) {
    const int32_t len = stringLength(levelStr);
    const uint16_t* chars = stringChars(levelStr);
    if (!chars || len <= 0) return 0;
    if (len == 2) {
        const char a = asciiUpper(chars[0]);
        const char b = asciiUpper(chars[1]);
        if (a == 'E' && b == 'Z') return DiffEZ;
        if (a == 'H' && b == 'D') return DiffHD;
        if (a == 'I' && b == 'N') return DiffIN;
        if (a == 'A' && b == 'T') return DiffAT;
    }
    return DiffOther;
}

int32_t runSetScores(const ScoreRequest& req) {
    auto* main = mainInformation();
    if (!main) {
        __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "SetScores: GameInformation.main is null");
        return -1;
    }
    auto* songBase = infoSongs.get<Object*>(main);
    if (!songBase) {
        __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "SetScores: GameInformation.song is null");
        return -2;
    }
    auto* songs = songBaseGetAll(songBase);
    if (!songs) {
        __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "SetScores: AllSongs is null");
        return -3;
    }
    int32_t songCount = 0;
    int32_t chartCount = 0;
    forEachObject(songs, [&](Object* song) {
        if (!song) return;
        auto* id = songIdField.get<Object*>(song);
        auto* levels = songLevelsField.get<Object*>(song);
        if (!id || stringLength(id) <= 0 || !levels) return;
        ++songCount;
        forEachObject(levels, [&](Object* level) {
            if (!level || stringLength(level) <= 0) return;
            const uint32_t diffBit = classifyDifficulty(level);
            if ((diffBit & req.diffMask) == 0) return;
            auto* rec = newObject(levelRecordClass);
            if (!rec) return;
            levelRecordCtor(rec);
            recScore.set<int32_t>(rec, req.score);
            recAcc.set<float>(rec, req.acc);
            recCombo.set<int32_t>(rec, req.fc);
            setSongRecord(main, id, level, rec);
            ++chartCount;
        });
    });
    updateRankingScore(main);
    __android_log_print(ANDROID_LOG_INFO, "Phi-Native",
        "SetScores done: mask=0x%x score=%d acc=%.2f fc=%d songs=%d charts=%d",
        req.diffMask, req.score, req.acc, req.fc, songCount, chartCount);
    return chartCount;
}

void onWillRenderCanvases(const Method* method) {
    const uint32_t action = pendingAction.exchange(None, std::memory_order_acq_rel);
    if (action != None) {
        __android_log_print(ANDROID_LOG_INFO, "Phi-Native", "Action %u starting on main thread", action);
        int32_t result = -99;
        try {
            if (action == UnlockCollections) result = runUnlockCollections();
            else if (action == SetScores) result = runSetScores(pendingScoreRequest);
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_ERROR, "Phi-Native", "Action %u failed: %s", action, e.what());
            result = -10;
        }
        lastActionStatus.store(result, std::memory_order_release);
    }
    originalWillRenderCanvases(method);
}

template<class Signature> void install(HookFunction hook, const char* name,
        const Call<Signature>& method, Signature* replacement, Signature*& original) {
    const int error = hook(reinterpret_cast<void*>(method.function),
                           reinterpret_cast<void*>(replacement), reinterpret_cast<void**>(&original));
    if (error != 0) throw std::runtime_error(std::string("Hook failed: ") + name + " (" + std::to_string(error) + ")");
    __android_log_print(ANDROID_LOG_INFO, "Phi-Native", "bound %s @ %p", name, method.function);
}
}

void bind(HookFunction hook) {
    click.bind("ClickControl"); drag.bind("DragControl");
    flick.bind("FlickControl"); hold.bind("HoldControl");
    noteTime = field(gameClass("ChartNote"), "realTime", "System.Single");
    auto holdClass = gameClass("HoldControl");
    holdJudged = field(holdClass, "judged", "System.Boolean");
    holdMissed = field(holdClass, "missed", "System.Boolean");
    holdOver = field(holdClass, "judgeOver", "System.Boolean");
    holdSafeFrame = field(holdClass, "_safeFrame", "System.Int32");
    auto progress = gameClass("ProgressControl");
    progressClass = progress;
    getComponent.bind(klass("UnityEngine.CoreModule.dll", "UnityEngine", "Component"),
        "GetComponent", "UnityEngine.Component", {"System.Type"});
    inChallengeMode = field(progress, "_inChallengeMode", "System.Boolean");
    progressTime = field(progress, "nowTime", "System.Single");
    progressLevel = field(progress, "levelInformation", "LevelInformation");
    progressAudio = field(progress, "audioSource", "AddressableAudioSource");
    progressOverTime = field(progress, "_overTime", "System.Single");
    progressPlaying = field(progress, "isPlaying", "System.Boolean");
    audioLoaded = field(gameClass("AddressableAudioSource"), "loadOver", "System.Boolean");
    update.bind(progress, "Update", "System.Void", {});
    stopAudio.bind(gameClass("AddressableAudioSource"), "Stop", "System.Void", {});
    auto level = gameClass("LevelInformation");
    levelUpdate.bind(level, "Update", "System.Void", {});
    challengeAwake.bind(klass("Assembly-CSharp.dll", "Phigros2.ChallengeMode.Scripts", "ChallengeModeControl"),
        "Awake", "System.Void", {});
    auto information = gameClass("GameInformation");
    mainInformation.bind(information, "get_main", "GameInformation", {}, true);
    sceneSwitchMask = field(information, "sceneSwitchMask", "UnityEngine.UI.RawImage");
    getMaskColor.bind(klass("UnityEngine.UI.dll", "UnityEngine.UI", "Graphic"),
        "get_color", "UnityEngine.Color", {});
    setMaskColor.bind(klass("UnityEngine.UI.dll", "UnityEngine.UI", "Graphic"),
        "set_color", "System.Void", {"UnityEngine.Color"});
    auto rawImage = klass("UnityEngine.UI.dll", "UnityEngine.UI", "RawImage");
    getMaskTexture.bind(rawImage, "get_texture", "UnityEngine.Texture", {});
    setMaskTexture.bind(rawImage, "set_texture", "System.Void", {"UnityEngine.Texture"});
    chartLoaded = field(level, "chartLoaded", "System.Boolean");
    judgeLineColorSetOver = field(level, "judgeLineColorSetOver", "System.Boolean");
    levelOver = field(level, "levelOver", "System.Boolean");
    noteCount = field(level, "numOfNotes", "System.Int32");
    auto score = gameClass("ScoreControl");
    scoreLevel = field(score, "levelInformation", "LevelInformation");
    result.bind(score, "GetLevelResultInfo", "LevelResultInfo", {});
    auto resultClass = gameClass("LevelResultInfo");
    setScore.bind(resultClass, "set_Score", "System.Void", {"System.Single"});
    setPercent.bind(resultClass, "set_Percent", "System.Void", {"System.Single"});
    resultPerfect = field(resultClass, "perfect", "System.Int32");
    resultCombo = field(resultClass, "maxCombo", "System.Int32");
    const char* failureNames[] = {"good", "bad", "miss", "early", "late"};
    for (size_t i = 0; i < resultFailures.size(); ++i)
        resultFailures[i] = field(resultClass, failureNames[i], "System.Int32");
    spend.bind(gameClass("MoneyControl"), "SpendMoney", "System.Boolean", {"Money"});
    auto item = gameClass("SongSelectorItem");
    itemConstructor.bind(item, ".ctor", "System.Void",
        {"SongsItem", "System.Int32", "System.String", "System.Boolean[]"});
    itemPrice = field(item, "price", "Money");
    moneyForMB.bind(gameClass("Money"), "ForMB", "Money", {"System.Int32"}, true);

    // One-shot action bindings: UnlockAllCollections & ClearAllSongs
    infoCollectionControl = field(information, "getCollectionControl", "GetCollectionControl");
    infoSongs = fieldAny(information, "song");
    auto colClass = gameClass("GetCollectionControl");
    colOriginalItems = fieldAny(colClass, "originalCollectionItems");
    colItems = fieldAny(colClass, "collectionItems");
    colAvatars = fieldAny(colClass, "avatars");
    colReload.bind(colClass, "ReloadCollectionItems", "System.Void", {});
    colEvaluate.bind(colClass, "EvaluateStateUnlocks", "System.Void", {});
    getableGet.bind(gameClass("GetableItem"), "Get", "System.Void", {});

    auto songBaseClass = gameClass("SongBase");
    songBaseGetAll.bind(songBaseClass, "get_AllSongsBypassLimitedAndOthers",
        "System.Collections.Generic.List<SongsItem>", {});
    illustrationInfoClass = gameClass("IllustrationInfo");
    illustrationInfoCtor.bind(illustrationInfoClass, ".ctor", "System.Void", {});
    illustrationKeyField = field(illustrationInfoClass, "key", "System.String");
    auto songClass = gameClass("SongsItem");
    songIdField = field(songClass, "songsId", "System.String");
    songKeyField = field(songClass, "songsKey", "System.String");
    songLevelsField = field(songClass, "levels", "System.String[]");
    levelRecordClass = gameClass("LevelRecord");
    levelRecordCtor.bind(levelRecordClass, ".ctor", "System.Void", {});
    recScore = field(levelRecordClass, "s", "System.Int32");
    recAcc = field(levelRecordClass, "a", "System.Single");
    recCombo = field(levelRecordClass, "c", "System.Int32");
    setSongRecord.bind(information, "SetSongRecord", "System.Void",
        {"System.String", "System.String", "LevelRecord"});
    updateRankingScore.bind(information, "UpdateRankingScore", "System.Void", {});

    willRenderCanvases.bind(klass("UnityEngine.UIModule.dll", "UnityEngine", "Canvas"),
        "SendWillRenderCanvases", "System.Void", {}, true);

    // Bind the complete contract before modifying any method entry point.
    install(hook, "ClickControl.Judge", click.judge, clickJudge, click.original);
    install(hook, "DragControl.Judge", drag.judge, dragJudge, drag.original);
    install(hook, "FlickControl.Judge", flick.judge, flickJudge, flick.original);
    install(hook, "HoldControl.Judge", hold.judge, holdJudge, hold.original);
    install(hook, "ProgressControl.Update", update, progressUpdate, originalUpdate);
    install(hook, "LevelInformation.Update", levelUpdate, updateLevelPresentation, originalLevelUpdate);
    install(hook, "ChallengeModeControl.Awake", challengeAwake, beginChallengePresentation, originalChallengeAwake);
    install(hook, "ScoreControl.GetLevelResultInfo", result, levelResult, originalResult);
    install(hook, "MoneyControl.SpendMoney", spend, spendMoney, originalSpend);
    install(hook, "SongSelectorItem..ctor", itemConstructor, constructItem, originalItemConstructor);
    install(hook, "Canvas.SendWillRenderCanvases", willRenderCanvases, onWillRenderCanvases, originalWillRenderCanvases);
    ready.store(true, std::memory_order_release);
}
} // namespace game
