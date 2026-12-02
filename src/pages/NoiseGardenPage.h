#ifndef PAGES_NOISEGARDENPAGE_H_
#define PAGES_NOISEGARDENPAGE_H_

#include "pages/PageBase.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class NoiseGardenPage : public PageBase {
public:
    explicit NoiseGardenPage(const std::string& pageName);
    virtual ~NoiseGardenPage();

    virtual void draw() override;
    virtual void onEnter() override;
    virtual void onExit() override;
    virtual bool onKeyEvent(int keyCode, int keyStatus) override;

    void tick();
    int getTickIntervalMs() const { return 66; }

private:
    std::mutex mMutex;
    std::vector<uint8_t> mSprouts;
    bool mActive;
    bool mSoundArmed;
    int mSampleCount;
    int mRawMic;
    double mNoiseFloor;
    double mDeviation;
    double mSnailX;
    double mDirection;
    double mPlantTimer;
    double mGardenTimer;
    uint64_t mLastTickMs;
    uint64_t mHiddenUntilMs;
    uint64_t mHideStartedMs;
    uint64_t mHideDurationMs;
    uint64_t mLastLoudMs;
    uint32_t mRng;
    uint8_t mShellColor;
    uint8_t mSoundPulse;
    uint8_t mBiome;
    uint8_t mNextBiome;
    uint64_t mTransitionStartMs;
    uint64_t mLastSceneChangeMs;
    uint8_t mEventType;
    uint8_t mEventBiome;
    int mEventX;
    int mEventDirection;
    bool mEventScared;
    uint64_t mEventStartMs;
    uint64_t mEventDurationMs;
    uint64_t mNextEventMs;
    uint64_t mHappyStartedMs;
    uint64_t mHappyUntilMs;
    uint64_t mClockCelebrateUntilMs;
    uint8_t mRareEventType;
    uint8_t mRareEventBiome;
    uint8_t mRarePendingMask;
    int mRareEventX;
    int mRareEventDirection;
    bool mRareEventScared;
    uint64_t mRareEventStartMs;
    uint64_t mRareEventDurationMs;
    uint64_t mNextRareEventMs[4];

    void processSoundLocked(int raw, uint64_t now);
    void updateWorldLocked(double dt, uint64_t now);
    void plantAtLocked(int x, int amount);
    void beginTransitionLocked(uint8_t biome, uint64_t now);
    void startRandomEventLocked(uint64_t now);
    void scareSnailLocked(uint64_t now, uint64_t durationMs);
    void updateEventLocked(uint64_t now);
    void renderEventLocked(std::vector<uint8_t>& frame, uint64_t now);
    void startRareEventLocked(uint8_t type, uint64_t now);
    void updateRareEventLocked(uint64_t now);
    void renderRareEventLocked(std::vector<uint8_t>& frame, uint64_t now);
    void renderBiomeLocked(std::vector<uint8_t>& frame, uint8_t biome,
                           int fromX, int toX, uint64_t now);
    void renderSnailLocked(std::vector<uint8_t>& frame, uint8_t biome, uint64_t now);
    void renderClockLocked(std::vector<uint8_t>& frame, uint64_t now);
    void renderLocked(uint64_t now);
    uint32_t randomLocked();
};

#endif
