#include "BGLayer.h"

void BGLayer::initBg(int mapId)
{
	bgMap = Sprite::create(GetMapBgPath(mapId));
	bgMap->setAnchorPoint(Vec2(0, 0));
	bgMap->setPosition(Vec2(0, 192));

	// Keep the scenery full-width. The arena floor is trapezoid-warped
	// independently; warping this background too created black side wedges.
	addChild(bgMap);

	int cameraSize = UserDefault::sharedUserDefault()->getIntegerForKey("cameraSize", 1);
	if (cameraSize < 1 || cameraSize > 3) cameraSize = 1;
	const float cameraZoom = static_cast<float>(cameraSize);
	setScale(cameraZoom);
	const Vec2 screenCenter(winSize.width * 0.5f, winSize.height * 0.5f);
	setPosition(screenCenter * (1.0f - cameraZoom));
}
