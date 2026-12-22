#pragma once
#include <atomic>
#include <cstdint>
using HookFunction = int (*)(void*, void*, void**);
namespace game {
enum Feature : uint32_t { AutoPlay = 1, FastPass = 2, FreePurchase = 4 };
enum Action : uint32_t { None = 0, UnlockCollections = 1, SetScores = 2 };
enum DiffMask : uint32_t { DiffEZ = 1, DiffHD = 2, DiffIN = 4, DiffAT = 8, DiffOther = 16, DiffAll = 31 };
struct ScoreRequest {
    uint32_t diffMask;
    int32_t score;
    float acc;
    int32_t fc;
};
extern std::atomic<uint32_t> features;
extern std::atomic<bool> ready;
extern std::atomic<uint32_t> pendingAction;
extern ScoreRequest pendingScoreRequest;
// Status encoding: 0 = idle/pending, >0 = processed count, <0 = error code
extern std::atomic<int32_t> lastActionStatus;
void bind(HookFunction hook);
}
