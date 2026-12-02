#pragma once

#include "managers/KeyManager.h"
#include "managers/McuManager.h"
#include "managers/PageManager.h"
#include "mcuProtocol/mcuProtoParse.h"
#include "pages/NoiseGardenPage.h"

#include <memory>
#include <os/SystemProperties.h>

namespace {

#define TIMER_GARDEN_TICK 1

const char* GARDEN_PAGE = "NoiseGardenPage";
bool sGardenVisible = false;

NoiseGardenPage* gardenPage() {
	return static_cast<NoiseGardenPage*>(
		PageManager::getInstance().getPage(GARDEN_PAGE));
}

void keyEventCb(int keyCode, int keyStatus) {
	PageManager::getInstance().onKeyEvent(keyCode, keyStatus);
}

}  // namespace

static S_ACTIVITY_TIMEER REGISTER_ACTIVITY_TIMER_TAB[] = {
};

static void onUI_init() {
	static bool initialized = false;
	if (initialized) return;
	initialized = true;

	SystemProperties::setString("sys.zkapp.state", "running");
	McuManager::getInstance().initialize(
		new PixelMcuProto::McuParse("/dev/ttyS1", 1500000));

	std::string mcuVer;
	McuManager::getInstance().queryMcuVersion(mcuVer);
	LOGI_TRACE("NoiseGarden: mcuVer [%s]", mcuVer.c_str());

	PageManager::getInstance().registerPage(
		std::unique_ptr<PageBase>(new NoiseGardenPage(GARDEN_PAGE)));
	KeyManager::getInstance().start();
}

static void onUI_intent(const Intent *intentPtr) {
	(void)intentPtr;
}

static void onUI_show() {
	sGardenVisible = true;
	KeyManager::getInstance().addKeyEventCallback(keyEventCb);
	PageManager::getInstance().navigateTo(GARDEN_PAGE);
	NoiseGardenPage* page = gardenPage();
	if (page) mActivityPtr->registerUserTimer(TIMER_GARDEN_TICK, page->getTickIntervalMs());
}

static void onUI_hide() {
	sGardenVisible = false;
	KeyManager::getInstance().removeKeyEventCallback(keyEventCb);
	mActivityPtr->unregisterUserTimer(TIMER_GARDEN_TICK);
}

static void onUI_quit() {
	sGardenVisible = false;
	KeyManager::getInstance().removeKeyEventCallback(keyEventCb);
	mActivityPtr->unregisterUserTimer(TIMER_GARDEN_TICK);
}

static void onProtocolDataUpdate(const SProtocolData &data) {
	(void)data;
}

static bool onUI_Timer(int id) {
	if (id == TIMER_GARDEN_TICK && sGardenVisible) {
		NoiseGardenPage* page = gardenPage();
		if (page) page->tick();
	}
	return true;
}

static bool onpetAnimationActivityTouchEvent(const MotionEvent &ev) {
	(void)ev;
	return false;
}
