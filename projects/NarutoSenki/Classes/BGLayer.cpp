#include "BGLayer.h"

void BGLayer::initBg(int mapId)
{
	bgMap = Sprite::create(GetMapBgPath(mapId));
	bgMap->setAnchorPoint(Vec2(0, 0));
	bgMap->setPosition(Vec2(0, 192));

	// Match the arena's trapezoid with the background image. The background
	// is rendered through its own grid, so gameplay sprites and HUD are not
	// included in this deformation.
	if (UserDefault::sharedUserDefault()->getBoolForKey("cameraPreview25D", false))
	{
		const Size viewSize = Director::sharedDirector()->getWinSize();
		CCGrid3D *backgroundGrid = CCGrid3D::create(CCSizeMake(1, 1));
		if (backgroundGrid)
		{
			const float topInset = viewSize.width * 0.18f;
			ccVertex3F bottomLeft = {0.0f, 0.0f, 0.0f};
			ccVertex3F bottomRight = {viewSize.width, 0.0f, 0.0f};
			ccVertex3F topRight = {viewSize.width - topInset, viewSize.height, 0.0f};
			ccVertex3F topLeft = {topInset, viewSize.height, 0.0f};
			backgroundGrid->setVertex(ccp(0, 0), bottomLeft);
			backgroundGrid->setVertex(ccp(1, 0), bottomRight);
			backgroundGrid->setVertex(ccp(1, 1), topRight);
			backgroundGrid->setVertex(ccp(0, 1), topLeft);
			backgroundGrid->setActive(true);
			bgMap->setGrid(backgroundGrid);
		}
	}
	addChild(bgMap);
}
