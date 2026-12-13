#include "BGLayer.h"

void BGLayer::initBg(int mapId)
{
	bgMap = Sprite::create(GetMapBgPath(mapId));
	bgMap->setAnchorPoint(Vec2(0, 0));
	bgMap->setPosition(Vec2(0, 192));

	// Keep the scenery full-width. The arena floor is trapezoid-warped
	// independently; warping this background too created black side wedges.
	addChild(bgMap);
}
