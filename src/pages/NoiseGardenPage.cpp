#include "pages/NoiseGardenPage.h"

#include "managers/KeyManager.h"
#include "managers/McuManager.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>

namespace {

const int W = 52;
const int H = 16;
const int GROUND_Y = 14;
const uint64_t TRANSITION_MS = 1800;
const uint64_t AUTO_SCENE_MS = 45000;
const uint64_t RARE_HOUR_MS = 60ULL * 60ULL * 1000ULL;

struct Rgb { uint8_t r, g, b; };
const Rgb BLACK = {0, 0, 0};
const Rgb SOIL_A = {35, 18, 13};
const Rgb SOIL_B = {58, 30, 18};
const Rgb BODY = {205, 170, 70};
const Rgb BODY_DIM = {100, 75, 35};
const Rgb EYE = {230, 230, 190};
const Rgb STEM = {20, 125, 55};
const Rgb LEAF = {35, 200, 75};
const Rgb FLOWER = {235, 90, 130};
const Rgb SHELLS[4] = {{55,180,190},{160,75,210},{225,115,35},{75,125,235}};
const Rgb SNOW = {190, 225, 245};
const Rgb ICE = {80, 155, 205};
const Rgb STAR = {235, 220, 130};
const Rgb SEAWEED = {20, 175, 125};
const Rgb SAND = {155, 105, 45};

uint64_t monotonicMs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

template <typename T>
T clampValue(T value, T low, T high) {
    return std::max(low, std::min(high, value));
}

void pixel(std::vector<uint8_t>& frame, int x, int y, const Rgb& color) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    const size_t i = static_cast<size_t>((y * W + x) * 3);
    frame[i] = color.r;
    frame[i + 1] = color.g;
    frame[i + 2] = color.b;
}

void rect(std::vector<uint8_t>& frame, int x, int y, int width, int height, const Rgb& color) {
    for (int py = y; py < y + height; ++py)
        for (int px = x; px < x + width; ++px) pixel(frame, px, py, color);
}

void tinyDigit(std::vector<uint8_t>& frame, int x, int y, int digit, const Rgb& color) {
    static const uint8_t rows[10][5] = {
        {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
        {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7}
    };
    digit = clampValue(digit, 0, 9);
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col < 3; ++col) {
            if (rows[digit][row] & (1U << (2-col))) pixel(frame,x+col,y+row,color);
        }
    }
}

int terrainY(int x, uint8_t biome) {
    const double slow = std::sin(x * 0.20 + biome * 0.7);
    const double detail = std::sin(x * 0.47 + 1.4) * 0.55;
    const double scale = biome == 3 ? 0.55 : 0.85;
    return clampValue(14 - static_cast<int>(std::lround((slow + detail) * scale)), 12, 14);
}

}  // namespace

NoiseGardenPage::NoiseGardenPage(const std::string& name)
    : PageBase(name), mSprouts(W, 0), mActive(false), mSoundArmed(false),
      mSampleCount(0), mRawMic(0), mNoiseFloor(0), mDeviation(100),
      mSnailX(3), mDirection(1), mPlantTimer(0), mGardenTimer(0),
      mLastTickMs(0), mHiddenUntilMs(0), mHideStartedMs(0), mHideDurationMs(0), mLastLoudMs(0),
      mRng(0x85ebca6bU), mShellColor(0), mSoundPulse(0),
      mBiome(0), mNextBiome(0), mTransitionStartMs(0), mLastSceneChangeMs(0),
      mEventType(0), mEventBiome(0), mEventX(0), mEventDirection(1),
      mEventScared(false), mEventStartMs(0), mEventDurationMs(0), mNextEventMs(0),
      mHappyStartedMs(0), mHappyUntilMs(0), mClockCelebrateUntilMs(0),
      mRareEventType(0), mRareEventBiome(0), mRarePendingMask(0),
      mRareEventX(0), mRareEventDirection(1), mRareEventScared(false),
      mRareEventStartMs(0), mRareEventDurationMs(0) {
    for (int i = 0; i < 4; ++i) mNextRareEventMs[i] = 0;
    setenv("TZ", "PST8PDT,M3.2.0,M11.1.0", 1);
    tzset();
}

NoiseGardenPage::~NoiseGardenPage() {}

uint32_t NoiseGardenPage::randomLocked() {
    uint32_t x = mRng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    mRng = x ? x : 0x9e3779b9U;
    return mRng;
}

void NoiseGardenPage::onEnter() {
    std::lock_guard<std::mutex> lock(mMutex);
    mActive = true;
    mLastTickMs = monotonicMs();
    mLastSceneChangeMs = mLastTickMs;
    mNextEventMs = mLastTickMs + 9000 + randomLocked() % 7000;
    mRarePendingMask = 0;
    mRareEventType = 0;
    for (int i = 0; i < 4; ++i) {
        mNextRareEventMs[i] = mLastTickMs + 30000 + randomLocked() % (RARE_HOUR_MS - 30000);
    }
    mSampleCount = 0;
    mNoiseFloor = 0;
    mDeviation = 100;
    mSoundArmed = false;
    McuManager::getInstance().setAutoMicReport(true);
}

void NoiseGardenPage::onExit() {
    std::lock_guard<std::mutex> lock(mMutex);
    mActive = false;
    McuManager::getInstance().setAutoMicReport(false);
}

bool NoiseGardenPage::onKeyEvent(int keyCode, int keyStatus) {
    std::lock_guard<std::mutex> lock(mMutex);
    const bool rotary = keyCode == E_KEYCODE_CLOCKWISE || keyCode == E_KEYCODE_ANTI_CLOCKWISE;
    if (keyStatus != 1 && !rotary) return true;
    const int x = clampValue(static_cast<int>(std::lround(mSnailX)) + 4, 1, W - 2);
    switch (keyCode) {
        case E_KEYCODE_KNOB_BUTTON:
            plantAtLocked(x, 1);
            return false;
        case E_KEYCODE_LEFT_BUTTON:
            beginTransitionLocked(static_cast<uint8_t>((mBiome + 3) % 4), monotonicMs());
            return false;
        case E_KEYCODE_ANTI_CLOCKWISE:
            mDirection = -1;
            return false;
        case E_KEYCODE_RIGHT_BUTTON:
            beginTransitionLocked(static_cast<uint8_t>((mBiome + 1) % 4), monotonicMs());
            return false;
        case E_KEYCODE_CLOCKWISE:
            mDirection = 1;
            return false;
        case E_KEYCODE_MIDDLE_BUTTON:
            scareSnailLocked(monotonicMs(), 1600);
            mSoundPulse = 80;
            return false;
        default:
            return true;
    }
}

void NoiseGardenPage::tick() {
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mActive) return;
    const uint64_t now = monotonicMs();
    const double dt = clampValue((now - mLastTickMs) / 1000.0, 0.01, 0.25);
    mLastTickMs = now;
    const int raw = McuManager::getInstance().queryMicValue();
    if (raw >= 0) {
        mRawMic = raw;
        processSoundLocked(raw, now);
    }
    updateWorldLocked(dt, now);
    renderLocked(now);
}

void NoiseGardenPage::draw() {
    std::lock_guard<std::mutex> lock(mMutex);
    renderLocked(monotonicMs());
}

void NoiseGardenPage::processSoundLocked(int raw, uint64_t now) {
    ++mSampleCount;
    mRng ^= static_cast<uint32_t>(raw + now + (mRng << 5));
    if (mSampleCount <= 18) {
        if (mSampleCount == 1) mNoiseFloor = raw;
        else mNoiseFloor += (raw - mNoiseFloor) / mSampleCount;
        if (mSampleCount == 18) mSoundArmed = true;
        return;
    }

    const double gap = std::max(650.0, 4.0 * mDeviation + 120.0);
    const double level = std::max(0.0, (raw - mNoiseFloor) / gap);
    if (mSoundArmed && level > 1.0) {
        const uint64_t hideMs = static_cast<uint64_t>(700 + std::min(1800.0, level * 320.0));
        scareSnailLocked(now, hideMs);
        mSoundPulse = static_cast<uint8_t>(std::min(220.0, 55.0 + level * 35.0));
        const bool loud = level > 2.7 && now - mLastLoudMs > 2300;
        if (loud) {
            mLastLoudMs = now;
            mDirection = -mDirection;
            mShellColor = static_cast<uint8_t>((mShellColor + 1 + randomLocked() % 3) & 3);
            plantAtLocked(clampValue(static_cast<int>(std::lround(mSnailX)) + 4, 1, W - 2), 2);
        }
        mSoundArmed = false;
    } else if (!mSoundArmed && level < 0.32) {
        mSoundArmed = true;
    }

    if (level < 0.8) {
        const double delta = std::fabs(raw - mNoiseFloor);
        mNoiseFloor = mNoiseFloor * 0.99 + raw * 0.01;
        mDeviation = mDeviation * 0.97 + delta * 0.03;
    }
}

void NoiseGardenPage::plantAtLocked(int x, int amount) {
    x = clampValue(x, 1, W - 2);
    mSprouts[static_cast<size_t>(x)] = static_cast<uint8_t>(
        clampValue(static_cast<int>(mSprouts[static_cast<size_t>(x)]) + amount, 0, 4));
}

void NoiseGardenPage::scareSnailLocked(uint64_t now, uint64_t durationMs) {
    mHappyUntilMs = 0;
    mHideStartedMs = now;
    mHideDurationMs = durationMs;
    mHiddenUntilMs = now + durationMs;
    mSoundPulse = std::max<uint8_t>(mSoundPulse, 120);
}

void NoiseGardenPage::startRandomEventLocked(uint64_t now) {
    mEventBiome = mBiome;
    mEventDirection = (randomLocked() & 1U) ? 1 : -1;
    mEventScared = false;
    mEventStartMs = now;
    const uint32_t roll = randomLocked() % 100;
    const bool treat = mBiome == 3 ? roll < 46 : roll < 34;
    if (treat) {
        const int snailCenter = static_cast<int>(std::lround(mSnailX)) + 4;
        const int distance = 4 + static_cast<int>(randomLocked() % 2);
        int side = (randomLocked() & 1U) ? 1 : -1;
        if (snailCenter < 13) side = 1;
        else if (snailCenter > W - 14) side = -1;
        mEventX = clampValue(snailCenter + side * distance, 3, W - 4);
        mEventType = 4;
        mEventDurationMs = 5000;
    } else if (mBiome == 3) {
        mEventX = 5 + static_cast<int>(randomLocked() % (W - 10));
        mEventType = 3;
        mEventDurationMs = 4200;
    } else if (roll < 59) {
        mEventX = 5 + static_cast<int>(randomLocked() % (W - 10));
        mEventType = 2;
        mEventDurationMs = 1050;
    } else {
        mEventX = 5 + static_cast<int>(randomLocked() % (W - 10));
        mEventType = 1;
        mEventDurationMs = 2200;
    }
}

void NoiseGardenPage::updateEventLocked(uint64_t now) {
    if (!mEventType) {
        if (!mTransitionStartMs && now >= mNextEventMs) startRandomEventLocked(now);
        return;
    }
    const uint64_t elapsed = now - mEventStartMs;
    const double progress = clampValue(elapsed / static_cast<double>(mEventDurationMs), 0.0, 1.0);
    if (mEventType == 2 && !mEventScared) {
        mEventScared = true;
        scareSnailLocked(now, 1700);
    } else if (mEventType == 1 && !mEventScared && progress > 0.66) {
        mEventScared = true;
        scareSnailLocked(now, 1900);
        plantAtLocked(mEventX, 2);
    } else if (mEventType == 3 && !mEventScared) {
        const double travel = -13.0 + progress * (W + 26.0);
        const double fishX = mEventDirection > 0 ? travel : W - travel;
        if (std::fabs(fishX - mSnailX) < 10.0) {
            mEventScared = true;
            scareSnailLocked(now, 2100);
        }
    } else if (mEventType == 4 && now >= mHiddenUntilMs) {
        const double snailCenter = mSnailX + 4.0;
        if (std::fabs(snailCenter - mEventX) < 1.7) {
            mHappyStartedMs = now;
            mHappyUntilMs = now + 2800;
            mClockCelebrateUntilMs = now + 10000;
            plantAtLocked(mEventX, 4);
            mEventType = 0;
            mNextEventMs = now + 18000 + randomLocked() % 18000;
            return;
        }
    }
    if (elapsed >= mEventDurationMs) {
        mEventType = 0;
        mNextEventMs = now + 18000 + randomLocked() % 22000;
    }
}

void NoiseGardenPage::updateWorldLocked(double dt, uint64_t now) {
    updateEventLocked(now);
    updateRareEventLocked(now);

    if (mTransitionStartMs && now - mTransitionStartMs >= TRANSITION_MS) {
        mBiome = mNextBiome;
        mTransitionStartMs = 0;
        mLastSceneChangeMs = now;
    } else if (!mTransitionStartMs && mEventType == 0 && mRareEventType == 0 && now >= mHappyUntilMs &&
               now - mLastSceneChangeMs >= AUTO_SCENE_MS) {
        beginTransitionLocked(static_cast<uint8_t>((mBiome + 1) % 4), now);
    }

    bool visitorMeeting = false;
    if (mRareEventType == 4 && mRareEventDurationMs) {
        const double visitorProgress = clampValue(
            (now - mRareEventStartMs) / static_cast<double>(mRareEventDurationMs), 0.0, 1.0);
        visitorMeeting = visitorProgress >= 0.30 && visitorProgress <= 0.72;
        if (visitorMeeting) mDirection = -mRareEventDirection;
    }

    if (now >= mHiddenUntilMs && now >= mHappyUntilMs && !visitorMeeting) {
        double speed = 0.62;
        if (mEventType == 4) {
            const double target = mEventX - 4.0;
            mDirection = target >= mSnailX ? 1 : -1;
            speed = 1.35;
        }
        mSnailX += mDirection * dt * speed;
        if (mSnailX <= 2) { mSnailX = 2; mDirection = 1; }
        if (mSnailX >= W - 10) { mSnailX = W - 10; mDirection = -1; }

        mPlantTimer += dt;
        if (mPlantTimer >= 4.5) {
            mPlantTimer = 0;
            const int behind = static_cast<int>(std::lround(mSnailX)) + (mDirection > 0 ? 0 : 7);
            if ((randomLocked() % 100) < 72) plantAtLocked(behind, 1);
        }
    }

    mGardenTimer += dt;
    if (mGardenTimer >= 11.0) {
        mGardenTimer = 0;
        std::vector<int> living;
        for (int x = 1; x < W - 1; ++x) if (mSprouts[static_cast<size_t>(x)] > 0) living.push_back(x);
        if (!living.empty()) {
            const int x = living[randomLocked() % living.size()];
            plantAtLocked(x, 1);
        }
    }

    if (mSoundPulse > 2) mSoundPulse = static_cast<uint8_t>(mSoundPulse - 2);
    else mSoundPulse = 0;
}

void NoiseGardenPage::beginTransitionLocked(uint8_t biome, uint64_t now) {
    biome &= 3;
    if (mTransitionStartMs && biome == mNextBiome) return;
    mNextBiome = biome;
    mTransitionStartMs = now;
    mEventType = 0;
    mRareEventType = 0;
    mNextEventMs = now + TRANSITION_MS + 9000 + randomLocked() % 9000;
}

void NoiseGardenPage::renderBiomeLocked(std::vector<uint8_t>& frame, uint8_t biome,
                                        int fromX, int toX, uint64_t now) {
    fromX = clampValue(fromX, 0, W);
    toX = clampValue(toX, 0, W);
    const int phase = static_cast<int>(now / 260);
    for (int x = fromX; x < toX; ++x) {
        const int groundY = terrainY(x, biome);
        for (int y = 0; y < H; ++y) {
            Rgb sky = BLACK;
            if (biome == 1) sky = {2, 10, 28};
            else if (biome == 2) sky = {5, 2, 24};
            else if (biome == 3) sky = {0, static_cast<uint8_t>(28 + y * 3), static_cast<uint8_t>(55 + y * 5)};
            pixel(frame, x, y, sky);
        }

        if (biome == 0) {
            const int hillY = 10 + static_cast<int>(std::lround(std::sin(x * 0.15) * 1.4));
            for (int y=hillY; y<groundY; ++y) pixel(frame,x,y,{3,28,20});
            if (((x * 17 + phase) % 67) == 0) pixel(frame,x,6 + (x%4),{80,115,45});
        } else if (biome == 1) {
            const int mountainY = 7 + std::abs((x % 20) - 10) / 2;
            for (int y=mountainY; y<groundY; ++y) pixel(frame,x,y,{12,32,58});
            if (mountainY < groundY) pixel(frame,x,mountainY,ICE);
        } else if (biome == 2) {
            const int ridgeY = 11 + static_cast<int>(std::lround(std::sin(x * 0.12 + 1.0)));
            for (int y=ridgeY; y<groundY; ++y) pixel(frame,x,y,{18,10,42});
            const int moonDx = x - 8;
            for (int y=1; y<6; ++y) {
                const int moonDy = y - 3;
                if (moonDx*moonDx + moonDy*moonDy <= 5) pixel(frame,x,y,{155,165,185});
            }
        } else {
            const int reefY = 11 + static_cast<int>(std::lround(std::sin(x * 0.18) * 1.2));
            for (int y=reefY; y<groundY; ++y) pixel(frame,x,y,{5,55,70});
            if ((x % 13) < 2) for (int y=0; y<reefY; ++y)
                if (((y + phase/3) & 3) == 0) pixel(frame,x,y,{8,70,95});
        }

        if (biome == 0) {
            for (int y=groundY; y<H; ++y) pixel(frame,x,y,((x+y)&1)?SOIL_A:SOIL_B);
        } else if (biome == 1) {
            for (int y=groundY; y<H; ++y) pixel(frame,x,y,y==groundY?SNOW:(((x+y)&1)?ICE:Rgb{55,95,135}));
            if (((x * 7 + phase * 3) % 29) < 2) pixel(frame, x, (x * 5 + phase) % groundY, SNOW);
        } else if (biome == 2) {
            for (int y=groundY; y<H; ++y) pixel(frame,x,y,y==groundY?Rgb{30,20,55}:Rgb{18,12,38});
            if (((x * 13 + 7) % 37) < 3) {
                const int sy = (x * 7 + 3) % std::max(1,groundY-2);
                pixel(frame, x, sy, ((phase + x) & 3) ? STAR : EYE);
            }
        } else {
            for (int y=groundY; y<H; ++y) pixel(frame,x,y,y==groundY?SAND:(((x+y)&1)?Rgb{110,75,38}:SAND));
            if (((x * 11 + phase) % 41) < 2) {
                const int by = 2 + ((x * 3 - phase + 1000000) % std::max(1,groundY-3));
                pixel(frame, x, by, {80,190,220});
            }
        }

        const int height = mSprouts[static_cast<size_t>(x)];
        if (!height) continue;
        if (biome == 0) {
            for (int h = 1; h <= std::min(height, 3); ++h) pixel(frame, x, groundY-h, STEM);
            if (height >= 2) pixel(frame, x + ((x&1)?1:-1), groundY-2, LEAF);
            if (height >= 4) pixel(frame, x, groundY-4, FLOWER);
        } else if (biome == 1) {
            for (int h = 1; h <= std::min(height, 3); ++h) pixel(frame, x, groundY-h, ICE);
            if (height >= 3) pixel(frame, x, groundY-4, SNOW);
        } else if (biome == 2) {
            for (int h = 1; h <= std::min(height, 2); ++h) pixel(frame, x, groundY-h, {70,45,130});
            if (height >= 2) pixel(frame, x, groundY-3, ((x+phase)&1) ? FLOWER : Rgb{65,210,220});
        } else {
            for (int h = 1; h <= std::min(height + 1, 5); ++h) {
                const int sway = ((h + phase + x) % 4 == 0) ? 1 : 0;
                pixel(frame, clampValue(x+sway, fromX, toX-1), groundY-h, SEAWEED);
            }
        }
    }
}

void NoiseGardenPage::renderEventLocked(std::vector<uint8_t>& frame, uint64_t now) {
    if (!mEventType || !mEventDurationMs) return;
    const double progress = clampValue((now-mEventStartMs) / static_cast<double>(mEventDurationMs), 0.0, 1.0);
    if (mEventType == 1) {
        const int ground = terrainY(mEventX,mEventBiome);
        const double fall = std::min(1.0, progress / 0.72);
        const int y = -2 + static_cast<int>(std::lround(fall * ground));
        pixel(frame,mEventX,y,{245,145,45});
        pixel(frame,mEventX+1,y,{255,210,80});
        pixel(frame,mEventX,y+1,{180,70,25});
        pixel(frame,mEventX,y-1,{100,60,40});
        pixel(frame,mEventX,y-2,{55,45,45});
        if (progress > 0.72) {
            const Rgb flash = ((now/90)&1U) ? EYE : Rgb{235,90,35};
            pixel(frame,mEventX-2,ground-1,flash); pixel(frame,mEventX+2,ground-1,flash);
            pixel(frame,mEventX-1,ground-2,flash); pixel(frame,mEventX+1,ground-2,flash);
        }
    } else if (mEventType == 2) {
        const int ground = terrainY(mEventX,mEventBiome);
        int boltX = mEventX;
        for (int y=0; y<ground; ++y) {
            if (y && y%3==0) boltX += ((y/3)&1) ? 1 : -1;
            pixel(frame,boltX,y,((now/75)&1U)?EYE:Rgb{130,165,255});
        }
        if (progress < 0.32 && ((now/70)&1U)) {
            for (int x=0; x<W; x+=3) pixel(frame,x,(x*7)%10,{80,90,130});
        }
    } else if (mEventType == 3) {
        const double travel = -13.0 + progress * (W + 26.0);
        const int fx = static_cast<int>(std::lround(mEventDirection>0 ? travel : W-travel-11));
        const int fy = 4 + static_cast<int>(std::lround(std::sin(progress*12.0)));
        const Rgb fish = {35,135,185};
        const Rgb fin = {25,85,145};
        rect(frame,fx+2,fy,7,4,fish);
        pixel(frame,fx+1,fy+1,fish); pixel(frame,fx+1,fy+2,fish);
        pixel(frame,fx+9,fy+1,fish); pixel(frame,fx+9,fy+2,fish);
        if (mEventDirection>0) {
            pixel(frame,fx,fy,fin); pixel(frame,fx,fy+3,fin); pixel(frame,fx+10,fy+1,fish);
            pixel(frame,fx+8,fy+1,EYE); pixel(frame,fx+8,fy+2,{5,25,45});
        } else {
            pixel(frame,fx+10,fy,fin); pixel(frame,fx+10,fy+3,fin); pixel(frame,fx,fy+1,fish);
            pixel(frame,fx+2,fy+1,EYE); pixel(frame,fx+2,fy+2,{5,25,45});
        }
        pixel(frame,fx+5,fy-1,fin); pixel(frame,fx+5,fy+4,fin);
    } else if (mEventType == 4) {
        const int bob = mEventBiome == 3 ? static_cast<int>(std::lround(std::sin(now / 360.0))) : 0;
        const int boxY = mEventBiome == 3 ? 7 + bob : terrainY(mEventX,mEventBiome) - 4;
        const bool flip = ((now / 180) & 1U) != 0;
        const Rgb glowA = flip ? Rgb{150,115,175} : Rgb{95,165,160};
        const Rgb glowB = flip ? Rgb{100,155,175} : Rgb{185,135,115};
        pixel(frame,mEventX,boxY,glowA);
        pixel(frame,mEventX+1,boxY,glowB);
        pixel(frame,mEventX,boxY+1,glowB);
        pixel(frame,mEventX+1,boxY+1,glowA);
    }
}

void NoiseGardenPage::startRareEventLocked(uint8_t type, uint64_t now) {
    if (type < 1 || type > 4) return;
    mRareEventType = type;
    mRareEventBiome = mBiome;
    mRareEventStartMs = now;
    mRareEventScared = false;
    mRareEventDirection = (randomLocked() & 1U) ? 1 : -1;
    mRareEventX = 6 + static_cast<int>(randomLocked() % (W - 12));

    if (type == 1) {
        mRareEventDurationMs = 3600;
    } else if (type == 2) {
        mRareEventDurationMs = 7500;
    } else if (type == 3) {
        mRareEventDurationMs = 9000;
    } else {
        mRareEventDurationMs = 10000;
        const int snailX = static_cast<int>(std::lround(mSnailX));
        if (snailX < 13) mRareEventDirection = -1;
        else if (snailX > W - 20) mRareEventDirection = 1;
        mRareEventX = clampValue(snailX + (mRareEventDirection > 0 ? -8 : 10), 2, W - 8);
    }

    mRarePendingMask &= static_cast<uint8_t>(~(1U << (type-1)));
    mNextRareEventMs[type-1] = now + RARE_HOUR_MS;
}

void NoiseGardenPage::updateRareEventLocked(uint64_t now) {
    for (int i = 0; i < 4; ++i) {
        const uint8_t bit = static_cast<uint8_t>(1U << i);
        if (!(mRarePendingMask & bit) && now >= mNextRareEventMs[i]) {
            if ((randomLocked() % 100) < 52) mRarePendingMask |= bit;
            else mNextRareEventMs[i] = now + RARE_HOUR_MS;
        }
    }

    if (mRareEventType) {
        const uint64_t elapsed = now - mRareEventStartMs;
        const double progress = clampValue(
            elapsed / static_cast<double>(mRareEventDurationMs), 0.0, 1.0);
        if (mRareEventType == 1 && !mRareEventScared && progress > 0.68) {
            mRareEventScared = true;
            scareSnailLocked(now, 1750);
        }
        if (elapsed >= mRareEventDurationMs) mRareEventType = 0;
        return;
    }

    if (mTransitionStartMs) return;
    for (uint8_t type = 1; type <= 4; ++type) {
        const uint8_t bit = static_cast<uint8_t>(1U << (type-1));
        if (!(mRarePendingMask & bit)) continue;
        const bool compatible = (type == 1 && mBiome != 3) ||
                                (type == 2 && (mBiome == 0 || mBiome == 1)) ||
                                (type == 3 && mBiome == 3) || type == 4;
        if (compatible) {
            startRareEventLocked(type,now);
            break;
        }
    }
}

void NoiseGardenPage::renderRareEventLocked(std::vector<uint8_t>& frame, uint64_t now) {
    if (!mRareEventType || !mRareEventDurationMs) return;
    const double progress = clampValue(
        (now-mRareEventStartMs) / static_cast<double>(mRareEventDurationMs), 0.0, 1.0);

    if (mRareEventType == 1) {
        const int ground = terrainY(mRareEventX,mRareEventBiome);
        const double fall = std::min(1.0, progress / 0.72);
        const int startX = mRareEventX - mRareEventDirection * 14;
        const int headX = static_cast<int>(std::lround(startX +
            (mRareEventX-startX) * fall));
        const int headY = static_cast<int>(std::lround(-2 + (ground+1) * fall));
        for (int i = 0; i < 6; ++i) {
            const Rgb tail = i < 2 ? Rgb{205,180,120} : Rgb{95,75,95};
            pixel(frame,headX-mRareEventDirection*i,headY-i,tail);
        }
        pixel(frame,headX,headY,EYE);
        if (progress > 0.72) {
            const int pulse = static_cast<int>((now/100)&1U);
            const Rgb spark = pulse ? Rgb{195,155,105} : Rgb{120,105,145};
            pixel(frame,mRareEventX-3,ground-1,spark); pixel(frame,mRareEventX+3,ground-1,spark);
            pixel(frame,mRareEventX-2,ground-3,spark); pixel(frame,mRareEventX+2,ground-3,spark);
            pixel(frame,mRareEventX,ground-5,spark);
        }
    } else if (mRareEventType == 2) {
        static const Rgb rainbow[3] = {{145,85,105},{165,130,80},{75,145,125}};
        const int shimmer = static_cast<int>((now/420)%3);
        for (int x = 2; x <= 32; ++x) {
            const double u = (x-17) / 15.0;
            const int archY = 10 - static_cast<int>(std::lround((1.0-u*u)*6.0));
            for (int band = 0; band < 3; ++band) {
                pixel(frame,x,archY+band,rainbow[(band+shimmer)%3]);
            }
        }
    } else if (mRareEventType == 3) {
        const double travel = -16.0 + progress * (W + 32.0);
        const int sx = static_cast<int>(std::lround(
            mRareEventDirection > 0 ? travel : W-travel-13));
        const int sy = 9 + static_cast<int>(std::lround(std::sin(progress*10.0)));
        const Rgb wood = {72,48,38};
        const Rgb oldWood = {105,67,42};
        rect(frame,sx+1,sy+1,11,2,wood);
        rect(frame,sx+3,sy+3,7,1,oldWood);
        for (int y=sy-4; y<=sy; ++y) pixel(frame,sx+6,y,oldWood);
        pixel(frame,sx+7,sy-3,oldWood); pixel(frame,sx+8,sy-2,oldWood);
        pixel(frame,sx+9,sy-1,oldWood); pixel(frame,sx,sy,wood);
        pixel(frame,sx+12,sy,wood);
        if (((now/300)&1U) != 0) pixel(frame,sx+10,sy-5,{65,165,180});
        if (((now/450)&1U) != 0) pixel(frame,sx+12,sy-7,{75,185,195});
    } else if (mRareEventType == 4) {
        const double enterEnd = 0.30;
        const double leaveStart = 0.72;
        const double startX = mRareEventDirection > 0 ? -8.0 : W+2.0;
        double visitorX = mRareEventX;
        int visitorDirection = mRareEventDirection;
        if (progress < enterEnd) {
            const double t = progress / enterEnd;
            visitorX = startX + (mRareEventX-startX)*t;
        } else if (progress > leaveStart) {
            const double t = (progress-leaveStart)/(1.0-leaveStart);
            visitorX = mRareEventX + (startX-mRareEventX)*t;
            visitorDirection = -mRareEventDirection;
        }
        const int vx = static_cast<int>(std::lround(visitorX));
        const int baseY = mRareEventBiome == 3
            ? 11 + static_cast<int>(std::lround(std::sin(now/620.0)))
            : terrainY(vx+3,mRareEventBiome);
        const Rgb visitorBody = mRareEventBiome == 3 ? Rgb{105,185,175} : Rgb{175,145,65};
        const Rgb visitorShell = {145,85,165};
        const int shellX = visitorDirection > 0 ? vx+1 : vx+2;
        rect(frame,vx,baseY-1,6,1,visitorBody);
        pixel(frame,shellX+1,baseY-5,visitorShell);
        rect(frame,shellX,baseY-4,3,2,visitorShell);
        pixel(frame,shellX+1,baseY-2,visitorShell);
        pixel(frame,shellX+1,baseY-3,{55,28,70});
        const int headX = visitorDirection > 0 ? vx+4 : vx;
        rect(frame,headX,baseY-3,2,2,visitorBody);
        const int eyeA = visitorDirection > 0 ? vx+4 : vx;
        const int eyeB = visitorDirection > 0 ? vx+5 : vx+1;
        pixel(frame,eyeA,baseY-4,visitorBody); pixel(frame,eyeB,baseY-4,visitorBody);
        if (((now/160)%31) != 0) {
            pixel(frame,eyeA,baseY-5,EYE); pixel(frame,eyeB,baseY-5,EYE);
        }
    }
}

void NoiseGardenPage::renderSnailLocked(std::vector<uint8_t>& frame, uint8_t biome, uint64_t now) {
    const int x = static_cast<int>(std::lround(mSnailX));
    const bool hidden = now < mHiddenUntilMs;
    const bool happy = now < mHappyUntilMs;
    int baseY = terrainY(x + 4, biome);
    if (biome == 3) {
        const int floatingY = 11 + static_cast<int>(std::lround(std::sin(now / 700.0)));
        double sink = 0.0;
        if (hidden && mHideDurationMs) {
            const double hideProgress = clampValue(
                (now - mHideStartedMs) / static_cast<double>(mHideDurationMs), 0.0, 1.0);
            sink = std::min(3.0, hideProgress * 6.0);
        } else if (mHideDurationMs && now >= mHiddenUntilMs && now - mHiddenUntilMs < 1100) {
            sink = 3.0 * (1.0 - (now - mHiddenUntilMs) / 1100.0);
        }
        baseY = std::min(14, floatingY + static_cast<int>(std::lround(sink)));
    }
    const int shellX = mDirection > 0 ? x + 1 : x + 2;
    const bool blink = ((now / 140) % 43) == 0;
    const int shellY = baseY - 6;
    const Rgb shell = SHELLS[mShellColor & 3];
    const Rgb body = biome == 3 ? Rgb{115,210,190} : BODY;
    rect(frame, shellX+1, shellY, 3, 1, shell);
    rect(frame, shellX, shellY+1, 5, 3, shell);
    rect(frame, shellX+1, shellY+4, 3, 1, shell);
    const Rgb shellDark = {static_cast<uint8_t>(shell.r/3), static_cast<uint8_t>(shell.g/3),
                           static_cast<uint8_t>(shell.b/3)};
    pixel(frame,shellX+1,shellY+1,shellDark); pixel(frame,shellX+2,shellY+1,shellDark);
    pixel(frame,shellX+3,shellY+1,shellDark); pixel(frame,shellX+3,shellY+2,shellDark);
    pixel(frame,shellX+2,shellY+3,shellDark); pixel(frame,shellX+1,shellY+3,shellDark);
    pixel(frame,shellX+1,shellY+2,shellDark);
    if (mSoundPulse) pixel(frame,shellX+2,shellY+2,EYE);

    const auto drawEyes = [&](int eyeA, int eyeB, int eyeY, bool oneEye, bool closed) {
        if (closed) {
            pixel(frame,eyeA,eyeY+1,BODY_DIM);
            if (!oneEye) pixel(frame,eyeB,eyeY+1,BODY_DIM);
            return;
        }
        pixel(frame,eyeA,eyeY,EYE); pixel(frame,eyeA,eyeY+1,EYE);
        if (!oneEye) { pixel(frame,eyeB,eyeY,EYE); pixel(frame,eyeB,eyeY+1,EYE); }
    };

    double hideProgress = 1.0;
    if (hidden && mHideDurationMs) {
        hideProgress = clampValue((now - mHideStartedMs) / static_cast<double>(mHideDurationMs), 0.0, 1.0);
    }
    if (!hidden) {
        rect(frame,x,baseY-1,8,1,body);
        const int headX = mDirection > 0 ? x+6 : x;
        rect(frame,headX,baseY-3,2,2,body);
        const int eyeA = mDirection > 0 ? x+6 : x;
        const int eyeB = mDirection > 0 ? x+7 : x+1;
        pixel(frame,eyeA,baseY-4,body); pixel(frame,eyeB,baseY-4,body);
        drawEyes(eyeA,eyeB,baseY-5,false,happy || blink);
        pixel(frame,mDirection>0?x+7:x,baseY-2,happy ? FLOWER : shellDark);
        if (happy) {
            const uint64_t happyAge = now - mHappyStartedMs;
            const int bounce = happyAge < 480 ? static_cast<int>(happyAge / 160) : 2;
            const int heartX = clampValue(shellX + (mDirection > 0 ? 5 : -5), 0, W-5);
            const int heartY = shellY - 1 - bounce;
            pixel(frame,heartX,heartY,FLOWER);
            pixel(frame,heartX+1,heartY,FLOWER);
            pixel(frame,heartX+3,heartY,FLOWER);
            pixel(frame,heartX+4,heartY,FLOWER);
            rect(frame,heartX,heartY+1,5,2,FLOWER);
            rect(frame,heartX+1,heartY+3,3,1,FLOWER);
            pixel(frame,heartX+2,heartY+4,FLOWER);
        }
    } else if (hideProgress < 0.18 || hideProgress > 0.93) {
        rect(frame,shellX-1,baseY-1,7,1,BODY_DIM);
        const int eyeA = mDirection > 0 ? shellX+5 : shellX-1;
        const int eyeB = eyeA + (mDirection > 0 ? 1 : -1);
        rect(frame,mDirection>0?shellX+4:shellX-1,baseY-3,2,2,BODY_DIM);
        drawEyes(eyeA,eyeB,baseY-4,false,false);
    } else if (hideProgress < 0.32 || hideProgress > 0.82) {
        rect(frame,shellX-1,baseY-1,7,1,BODY_DIM);
        const int eyeA = mDirection > 0 ? shellX+5 : shellX-1;
        const int eyeB = eyeA + (mDirection > 0 ? 1 : -1);
        const bool oneEye = hideProgress < 0.25 || (hideProgress > 0.82 && hideProgress < 0.88);
        drawEyes(eyeA,eyeB,baseY-3,oneEye,false);
    } else {
        rect(frame,shellX-1,baseY-1,7,1,BODY_DIM);
    }
    if (biome == 3 && !hidden) {
        pixel(frame, mDirection > 0 ? x-1 : x+8, baseY-1, {70,180,210});
        pixel(frame, mDirection > 0 ? x-2 : x+9, baseY-2, {70,180,210});
    }
}

void NoiseGardenPage::renderClockLocked(std::vector<uint8_t>& frame, uint64_t now) {
    const std::time_t wallTime = std::time(NULL);
    struct tm local;
    if (!localtime_r(&wallTime, &local)) return;

    const Rgb clockColor = {220,225,195};
    static const Rgb softColors[4] = {
        {105,155,175}, {150,120,170}, {180,145,95}, {105,165,130}
    };
    const bool celebrating = now < mClockCelebrateUntilMs;
    const int phase = static_cast<int>((now / 360) & 3U);
    const Rgb digit0 = celebrating ? softColors[(phase+0)&3] : clockColor;
    const Rgb digit1 = celebrating ? softColors[(phase+1)&3] : clockColor;
    const Rgb digit2 = celebrating ? softColors[(phase+2)&3] : clockColor;
    const Rgb digit3 = celebrating ? softColors[(phase+3)&3] : clockColor;
    const Rgb colonColor = ((now / 500) & 1U)
        ? (celebrating ? softColors[(phase+2)&3] : clockColor)
        : Rgb{55,65,60};
    const int x = 34;
    const int y = 0;
    tinyDigit(frame,x,y,local.tm_hour/10,digit0);
    tinyDigit(frame,x+4,y,local.tm_hour%10,digit1);
    pixel(frame,x+8,y+1,colonColor);
    pixel(frame,x+8,y+3,colonColor);
    tinyDigit(frame,x+10,y,local.tm_min/10,digit2);
    tinyDigit(frame,x+14,y,local.tm_min%10,digit3);
}

void NoiseGardenPage::renderLocked(uint64_t now) {
    std::vector<uint8_t> frame(static_cast<size_t>(W * H * 3), 0);
    renderBiomeLocked(frame, mBiome, 0, W, now);
    uint8_t snailBiome = mBiome;
    if (mTransitionStartMs) {
        const int wipe = clampValue(static_cast<int>((now-mTransitionStartMs) * W / TRANSITION_MS), 0, W);
        renderBiomeLocked(frame, mNextBiome, 0, wipe, now);
        if (mSnailX + 4 < wipe) snailBiome = mNextBiome;
        const int edge = std::min(W-1, wipe);
        for (int y = 0; y < H; ++y) pixel(frame, edge, y, {80,80,95});
    }
    renderEventLocked(frame,now);
    renderRareEventLocked(frame,now);
    renderSnailLocked(frame, snailBiome, now);
    renderClockLocked(frame,now);
    sendLedData(frame);
}
