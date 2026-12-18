#include "Defines.h"
#include "CCLuaEngine.h"
#include <utility>
#include "CharacterBase.h"
#include "GameLayer.h"
#include "BGLayer.h"
#include "HudLayer.h"
#include "StartMenu.h"
#include "Core/Provider.hpp"
#include "GameMode/GameModeImpl.h"
#include "Constants/UiFlowKeys.hpp"
#include "Systems/BattleRuntimeSystem.hpp"
#include "Systems/SpawnSystem.hpp"
#include "Systems/SessionState.hpp"

GameLayer *_gLayer = nullptr;
bool _isFullScreen = false;

// Keep shared match atlases loaded once for the lifetime of the process.
// Releasing/reloading these between matches can invalidate frames referenced
// by skill/effect actions in the next GameLayer.
static void addMatchSpritesOnce(const string &plistName)
{
	static vector<string> loadedPlists;
	if (std::find(loadedPlists.begin(), loadedPlists.end(), plistName) == loadedPlists.end())
	{
		addSprites(plistName);
		loadedPlists.push_back(plistName);
	}
}

void BattleRuntimeSystem::onGameStart(GameLayer *layer, bool skipInitFlogs, float flogSpawnDuration) const
{
	if (!layer)
		return;

	layer->_isStarted = true;
	layer->getHudLayer()->openingSprite->removeFromParent();
	layer->getHudLayer()->openingSprite = nullptr;
	layer->schedule(schedule_selector(GameLayer::updateGameTime), 1.0f);
	layer->schedule(schedule_selector(GameLayer::checkBackgroundMusic), 2.0f);
	if (!skipInitFlogs)
	{
		layer->schedule(schedule_selector(GameLayer::addFlog), flogSpawnDuration);
		layer->initFlogs();
		layer->addFlog(0);
	}

	layer->setKeyEventHandler();
	for (auto hero : layer->_CharacterArray)
	{
		hero->setWalkSpeed(hero->_originSpeed);
		if (hero->isCom())
			hero->doAI();
	}
}

void BattleRuntimeSystem::updateGameTime(GameLayer *layer) const
{
	if (!layer)
		return;

	layer->_second += 1;
	if (layer->_second == 60)
	{
		layer->_minute += 1;
		layer->_second = 0;
	}
	auto tempTime = format("{:02d}:{:02d}", layer->_minute, layer->_second);
	layer->getHudLayer()->gameClock->setString(tempTime.c_str());
	layer->setTotalTime(layer->getTotalTime() + 1);
}

void BattleRuntimeSystem::updateViewPoint(GameLayer *layer) const
{
	if (!layer || !layer->currentPlayer)
		return;

	Vec2 playerPoint;
	if (layer->ougisChar)
		playerPoint = layer->ougisChar->getPosition();
	else if (layer->controlChar)
		playerPoint = layer->controlChar->getPosition();
	else
		playerPoint = layer->currentPlayer->getPosition();

	if (!layer->currentMap)
		return;

	const float mapPixelWidth = layer->currentMap->getMapSize().width * layer->currentMap->getTileSize().width;
	const float zoom = MAX(1.0f, layer->getScaleX());
	const float halfViewWorld = winSize.width / (2.0f * zoom);
	float x;
	if (getGameMode() == GameMode::OneVsOne || getGameMode() == GameMode::Boss || layer->_isTrainingMode)
	{
		// Keep the duel arena centered in world coordinates at every preview zoom.
		x = mapPixelWidth / 2.0f;
	}
	else
	{
		x = MAX(playerPoint.x, halfViewWorld);
		x = MIN(x, MAX(halfViewWorld, mapPixelWidth - halfViewWorld));
	}
	const Vec2 targetPosition(winSize.width / 2.0f - x * zoom, 0.0f);
	const Vec2 smoothPosition = ccpLerp(layer->getPosition(), targetPosition, 0.12f);

	// Existing Ougi hit shake is kept; add only a very small camera-layer jitter.
	Vec2 shakeOffset(0.0f, 0.0f);
	if (layer->_isShacking)
		shakeOffset = Vec2(CCRANDOM_MINUS1_1() * 1.25f, CCRANDOM_MINUS1_1() * 1.25f);
	layer->setPosition(smoothPosition + shakeOffset);
}

void SpawnSystem::initMatchUnits(GameLayer *layer) const
{
	if (!layer)
		return;
	layer->initTileMap();
	if (!layer->currentMap)
		return;
	layer->initEffects();
}

GameLayer::GameLayer()
{
	_battleRuntimeSystem = std::make_unique<BattleRuntimeSystem>();
	_spawnSystem = std::make_unique<SpawnSystem>();
	_sessionState = std::make_unique<SessionState>();

	mapId = 0;

	_isAttackButtonRelease = true;
	_isSkillFinish = true;

	_second = 0;
	_minute = 0;
	_playNum = 2;

	kEXPBound = 25;
	aEXPBound = 25;

	_isShacking = false;
	_isSurrender = false;
	_hasSpawnedGuardian = false;

	_isStarted = false;
	_isExiting = false;
	_isGameOver = false;

	ougisChar = nullptr;
	controlChar = nullptr;

	_enableGear = true;
	_isOugis2Game = false;
	_isHardCoreGame = false;
	_isTrainingMode = false;
	_isRandomChar = false;

	currentPlayer = nullptr;

	_isGear = false;
	_isPause = false;

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	_lastPressedMovementKey = -100;
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
	_lastPressedMovementKey = -100;
	_window = GLView::sharedOpenGLView()->m_window;
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
	_lastPressedMovementKey = -100;
#endif
}

GameLayer::~GameLayer()
{
	// A transition can briefly keep an outgoing layer alive while another
	// layer is being created. Never clear the global pointer for a newer layer.
	if (_gLayer == this)
		_gLayer = nullptr;
	removeKeyEventHandler();
}

bool GameLayer::init()
{
	Texture2D::setDefaultAlphaPixelFormat(kCCTexture2DPixelFormat_RGBA8888);
	setTouchEnabled(true);

	_gLayer = this;
	const auto &gd = getGameModeHandler()->gd;
	_enableGear = gd.enableGear;
	_isHardCoreGame = gd.isHardCore;
	_isTrainingMode = gd.isTrainingMode;
	_isRandomChar = gd.isRandomChar;
	is4V4Mode = gd.use4v4SpawnLayout;
	is5V5Mode = gd.use5v5SpawnLayout;
	playerGroup = gd.playerGroup;

	return Layer::init();
}

void GameLayer::onEnter()
{
	Layer::onEnter();

	// Returning from the Result scene must not tear down the game layer while
	// Director is still executing popScene()/onEnter(). Defer cleanup until the
	// scene transition stack has completed this callback.
	if (_isExiting)
	{
		scheduleOnce(schedule_selector(GameLayer::cleanupAfterReturn), 0.0f);
		return;
	}

	if (currentPlayer && !ougisChar)
	{
		if (currentPlayer->getState() == State::WALK)
		{
			currentPlayer->idle();
		}
	}

	if (_isSurrender)
	{
		onGameOver(false);
	}
}

void GameLayer::onExit()
{
	Layer::onExit();

	if (_isExiting)
	{
		_isExiting = false;
	}
}

void GameLayer::onHUDInitialized(const OnHUDInitializedCallback &callback)
{
	callbackssList.push_back(callback);
}

bool GameLayer::isHUDInit()
{
	return isHUDInitialized;
}

void GameLayer::initTileMap()
{
	setRand();

	// All modes load the selected original map. Duel modes only change the
	// playable camera/arena bounds; no extra TMX files are required.
	int mapCount = getMapCount();
	if (mapCount == 0)
	{
		CCMessageBox("Not found any map", "[Error] Not found any map");
		return;
	}
	// Use the map selected on the Character/Map Select screen. A value of
	// zero (or an out-of-range value) preserves the original random behavior.
	const int requestedMapId = getGameModeHandler()->mapId;
	mapId = (requestedMapId >= 1 && requestedMapId <= mapCount)
			? requestedMapId
			: (random(mapCount) + 1);
	currentMap = TMXTiledMap::create(GetMapPath(mapId));
	addChild(currentMap, kMapOrder);
}

void GameLayer::initGard()
{
	const char *guardianName = getGameModeHandler()->getSelectedGuardian();
	auto guardianGroup = playerGroup == Group::Konoha ? Group::Akatsuki : Group::Konoha;
	auto guardian = Provider::create(guardianName, Role::Com, guardianGroup);
	if (!guardian)
	{
		CCLOG("Boss mode: failed to create Guardian '%s'.", guardianName ? guardianName : "(null)");
		return;
	}

	// Spawn the Guardian opposite the player in the center-screen duel arena.
	const float mapCenterX = currentMap->getMapSize().width * currentMap->getTileSize().width / 2.0f;
	const float duelOffset = MIN(180.0f, winSize.width * 0.22f);
	const Vec2 guardianSpawn = Vec2(
		mapCenterX + (playerGroup == Group::Konoha ? duelOffset : -duelOffset),
		80.0f);
	guardian->setPosition(guardianSpawn);
	guardian->setSpawnPoint(guardianSpawn);

	addChild(guardian, -guardian->getPositionY());
	guardian->setLV(6);
	guardian->setHPbar();
	guardian->setShadows();
	guardian->setCharId(_CharacterArray.size() + 1);

	guardian->idle();
	guardian->setSkillEffect("smk");

	guardian->doAI();

	_CharacterArray.push_back(guardian);
	// The minimap is created later by HudLayer::initHeroInterface().
	// LoadLayer adds the Guardian icon once the HUD is ready.
	_hasSpawnedGuardian = true;
}

void GameLayer::initHeros()
{
	_spawnSystem->initMatchUnits(this);
	if (currentMap == nullptr)
	{
		// initTileMap() failed (e.g. no map asset bundled). The error has
		// already been surfaced to the user via CCMessageBox; bail out here
		// instead of dereferencing the null tilemap below.
		return;
	}

	addMatchSpritesOnce("UI/hpBar/hpBar.plist");

	auto handler = getGameModeHandler();
	auto herosDataVector = handler->getHerosArray();

	_isOugis2Game = true;

	TMXObjectGroup *group = currentMap->objectGroupNamed("object");
	if (group == nullptr)
	{
		CCMessageBox("Map is missing the 'object' layer", "[Error] Bad map");
		return;
	}
	CCArray *objectArray = group->getObjects();

	// 5v5 uses five explicit spawn slots per side. The stock maps only
	// contain three object-layer spawn points per side, so do not index those
	// six map objects for a ten-character match.
	if (is5V5Mode)
	{
		int konohaSlot = 0;
		int akatsukiSlot = 0;
		int charId = 1;
		for (auto &data : herosDataVector)
		{
			const bool isKonoha = data.group == Group::Konoha;
			const int slot = isKonoha ? konohaSlot++ : akatsukiSlot++;
			const float inwardOffset = static_cast<float>(slot * 24);
			const float spawnY = 80.0f + static_cast<float>(slot * 40);
			Vec2 spawn = isKonoha
				? Vec2(432.0f + inwardOffset, spawnY)
				: Vec2(2608.0f - inwardOffset, spawnY);
			data.setSpawnPoint(std::move(spawn));
			data.isInit = true;
			addHero(data, charId++);
		}
	}

	// Existing 4v4 spawn layout is retained for Hardcore mode.
	if (is4V4Mode)
	{
		auto &hero1 = herosDataVector.at(0);
		auto &hero5 = herosDataVector.at(4);

		hero1.setSpawnPoint(getCustomSpawnPoint(hero1));
		addHero(hero1, 1);

		hero5.setSpawnPoint(getCustomSpawnPoint(hero5));
		addHero(hero5, 5);
	}

	int i = 0;
	for (auto &data : herosDataVector)
	{
		if (data.isInit)
			continue;

		int mapPos = i;
		if (data.group == Group::Akatsuki)
		{
			if (mapPos <= MapPosCount - 1)
				mapPos += MapPosCount;
		}
		else
		{
			if (mapPos > MapPosCount - 1)
				mapPos -= MapPosCount;
		}

		Ref *mapObject = objectArray->objectAtIndex(mapPos);
		auto mapdict = (CCDictionary *)mapObject;
		int x = ((CCString *)mapdict->objectForKey("x"))->intValue();
		int y = ((CCString *)mapdict->objectForKey("y"))->intValue();
		if (getGameMode() == GameMode::OneVsOne || getGameMode() == GameMode::Boss || _isTrainingMode)
		{
			const float centerX = currentMap->getMapSize().width * currentMap->getTileSize().width / 2.0f;
			const float duelOffset = MIN(180.0f, winSize.width * 0.22f);
			x = (data.group == Group::Konoha)
				? static_cast<int>(centerX - duelOffset)
				: static_cast<int>(centerX + duelOffset);
		}
		data.setSpawnPoint(Vec2(x, y));

		if (is4V4Mode)
		{
			int id = i + 2;
			if (id >= 5)
				id++;
			addHero(data, id);
		}
		else
		{
			addHero(data, i + 1);
		}
		i++;
	}

	// Boss mode creates exactly one selected Guardian opposite the player.
	if (getGameMode() == GameMode::Boss)
		initGard();

	// Respect each mode's tower settings. Mushou disables both teams' towers,
	// while modes with the default settings retain their original setup.
	auto modeHandler = getGameModeHandler();
	if (getGameMode() != GameMode::OneVsOne && getGameMode() != GameMode::Boss &&
		!_isTrainingMode && (modeHandler->enableKonohaTowers || modeHandler->enableAkatsukiTowers))
	{
		initTower();
	}

	// Start every real arena character at level 6 in every mode. Run this
	// after HUD initialization because level-up processing updates the
	// player's Ougi indicators. _CharacterArray contains the player, allied
	// COMs, enemy COMs, and the Boss Guardian; lane minions are kept separate.
	onHUDInitialized([this]()
	{
		for (auto character : _CharacterArray)
		{
			if (!character || character->isClone() || character->isSummon())
				continue;

			character->setEXP(2500);
			for (int levelStep = 0; levelStep < 5; ++levelStep)
				character->changeHPbar();

			character->setHPValue(character->getMaxHP());
		}
	});

	schedule(schedule_selector(GameLayer::updateViewPoint), 0.00f);
	scheduleOnce(schedule_selector(GameLayer::playGameOpeningAnimation), 0.5f);
}

Hero *GameLayer::addHero(const HeroData &data, int charId)
{
	return addHero(data.name, data.role, data.group, data.spawnPoint, charId);
}

Hero *GameLayer::addHero(const string &name, Role role, Group group, Vec2 spawnPoint, int charId)
{
	auto hero = Provider::create(name, role, group);
	if (hero->isPlayer())
	{
		currentPlayer = hero;
	}
	hero->setPosition(spawnPoint);
	hero->setSpawnPoint(spawnPoint);
	// NOTE: Set all characters speed to zero. (Control movement before game real start)
	hero->setWalkSpeed(0);
	if (group == Group::Akatsuki)
	{
		hero->_isFlipped = true;
		hero->setFlipX(true);
	}
	hero->setHPbar();
	hero->setShadows();
	hero->idle();
	hero->setCharId(charId);
	hero->schedule(schedule_selector(CharacterBase::setRestore2), 1.0f);

	addChild(hero, -hero->getPositionY());
	_CharacterArray.push_back(hero);

	getGameModeHandler()->onCharacterInit(hero);
	return hero;
}

void GameLayer::playGameOpeningAnimation(float dt)
{
	getHudLayer()->playGameOpeningAnimation();

	setRand();
	auto path = random(2) == 0 ? "Audio/Menu/battle_start1.ogg" : "Audio/Menu/battle_start.ogg";
	SimpleAudioEngine::sharedEngine()->playEffect(path);

	scheduleOnce(schedule_selector(GameLayer::onGameStart), 0.75f);
}

void GameLayer::onGameStart(float dt)
{
	auto handler = getGameModeHandler();
	_battleRuntimeSystem->onGameStart(this, handler->skipInitFlogs, handler->flogSpawnDuration);

	getGameModeHandler()->onGameStart();
}

void GameLayer::initFlogs()
{
	addMatchSpritesOnce("UI/hpBar/flogBar.plist");

	kName = FlogEnum::KotetsuFlog;
	aName = FlogEnum::FemalePainFlog;
}

void GameLayer::addFlog(float dt)
{
	// A queued 15-second callback may run close to the end-of-match transition.
	if (_isGameOver || _isExiting)
		return;

	auto KonohaFlogName = kName;
	auto AkatsukiFlogName = aName;
	const bool isMushouMode = getGameMode() == GameMode::RandomDeathmatch;
	// In Mushou, spawn only the opposing team's minions. The player's own
	// minions are omitted so every wave pressures the player directly.
	const bool spawnKonohaFlogs = !isMushouMode ||
		(currentPlayer && currentPlayer->getGroup() != Group::Konoha);
	const bool spawnAkatsukiFlogs = !isMushouMode ||
		(currentPlayer && currentPlayer->getGroup() != Group::Akatsuki);

	int i;
	Flog *flog;
	float mainPosY;
	if (spawnKonohaFlogs)
	for (i = 0; i < kFlogCount; i++)
	{
		flog = Flog::create();
		flog->setID(KonohaFlogName, Role::Flog, Group::Konoha);
		if (isMushouMode)
			flog->setNAttackValue(flog->getNAttackValue() * 3);
		if (i < kFlogCount / 2)
			mainPosY = (5.5 - i / 1.5) * 32;
		else
			mainPosY = (3.5 - i / 1.5) * 32;
		flog->_mainPosY = mainPosY;
		flog->setPosition(Vec2(13 * 32, flog->_mainPosY));
		flog->setHPbar();
		flog->idle();
		flog->doAI();
		_KonohaFlogArray.push_back(flog);
		addChild(flog, -int(flog->getPositionY()));
	}

	if (spawnAkatsukiFlogs)
	for (i = 0; i < kFlogCount; i++)
	{
		flog = Flog::create();
		flog->setID(AkatsukiFlogName, Role::Flog, Group::Akatsuki);
		if (isMushouMode)
			flog->setNAttackValue(flog->getNAttackValue() * 3);
		if (i < kFlogCount / 2)
			mainPosY = (5.5 - i / 1.5) * 32;
		else
			mainPosY = (3.5 - i / 1.5) * 32;
		flog->_mainPosY = mainPosY;
		flog->setPosition(Vec2(83 * 32, flog->_mainPosY));
		flog->setHPbar();
		flog->idle();
		flog->doAI();
		_AkatsukiFlogArray.push_back(flog);
		addChild(flog, -flog->getPositionY());
	}
}

void GameLayer::initTower()
{
	addSprites(format("Unit/Tower/Tower{}.plist", mapId));

	TMXObjectGroup *metaGroup = currentMap->objectGroupNamed("meta");
	CCArray *metaArray = metaGroup->getObjects();
	Ref *pObject;
	int i = 0;

	CCARRAY_FOREACH(metaArray, pObject)
	{
		auto dict = (CCDictionary *)pObject;

		int metaX = ((CCString *)dict->objectForKey("x"))->intValue();
		int metaY = ((CCString *)dict->objectForKey("y"))->intValue();

		int metaWidth = ((CCString *)dict->objectForKey("width"))->intValue();
		int metaHeight = ((CCString *)dict->objectForKey("height"))->intValue();

		auto name = ((CCString *)dict->objectForKey("name"))->m_sString;

		Tower *tower = Tower::create();
		char towerName[7] = "abcdef";
		strncpy(towerName, name.c_str(), 6);
		if (is_same(towerName, kGroupKonoha))
		{
			tower->setID(name, Role::Tower, Group::Konoha);
		}
		else
		{
			tower->setID(name, Role::Tower, Group::Akatsuki);
			tower->setFlipX(true);
			tower->_isFlipped = true;
		}
		float posX = metaX + metaWidth / 2;
		float posY = metaY + metaHeight / 2;
		tower->setPosition(Vec2(posX, posY));
		tower->setSpawnPoint(Vec2(posX, posY));
		tower->setCharId(i + 1);

		if (i == 1 || i == 4)
		{
			if (is4V4Mode || is5V5Mode)
			{
				tower->setMaxHPValue(80000, false);
			}
			else
			{
				tower->setMaxHPValue(50000, false);
			}
			tower->setHPValue(tower->getMaxHP(), false);
		}
		tower->setHPbar();
		tower->_hpBar->setVisible(false);
		tower->idle();
		addChild(tower, -tower->getPositionY());

		_TowerArray.push_back(tower);
		i++;
	}
}

void GameLayer::initEffects()
{
    // Weather is emitted across the full TMX map width. Each lane has its own
    // emitter and motion values, so the effect is tiled by independent motion,
    // never stretched as one full-screen image.
    string weather = "NORMAL";
    lua_State *luaState = LuaEngine::defaultEngine()->getLuaStack()->getLuaState();
    if (luaState) {
        lua_getglobal(luaState, "selectedWeather");
        if (lua_isstring(luaState, -1)) weather = lua_tostring(luaState, -1);
        lua_pop(luaState, 1);
    }

    float mapWidth = winSize.width;
    float mapHeight = winSize.height;
    if (currentMap) {
        mapWidth = MAX(winSize.width, currentMap->getMapSize().width * currentMap->getTileSize().width);
        mapHeight = MAX(winSize.height, currentMap->getMapSize().height * currentMap->getTileSize().height);
    }
    const int weatherLanes = 4;
    const float laneWidth = mapWidth / weatherLanes;

    if (weather == "RAIN" || weather == "SNOW") {
        const char *texturePath = weather == "RAIN"
            ? "Weather/rain_streak.png" : "Weather/snowflake.png";
        CCTexture2D *weatherTexture = CCTextureCache::sharedTextureCache()->addImage(texturePath);
        for (int lane = 0; lane < weatherLanes; ++lane) {
            const float laneCenter = laneWidth * (lane + 0.5f);
            if (weather == "RAIN") {
                CCParticleRain *rain = CCParticleRain::createWithTotalParticles(420);
                if (!rain) continue;
                if (weatherTexture) rain->setTexture(weatherTexture);
                rain->setPosition(Vec2(laneCenter, mapHeight + 18.0f));
                rain->setPosVar(Vec2(laneWidth * 0.52f, 0.0f));
                rain->setEmissionRate(34.0f);
                rain->setLife(3.7f);
                rain->setLifeVar(0.45f);
                rain->setStartSize(13.0f);
                rain->setStartSizeVar(4.0f);
                rain->setSpeed(165.0f + lane * 14.0f);
                rain->setSpeedVar(35.0f);
                rain->setAngle(-83.0f + lane * 5.0f);
                rain->setAngleVar(8.0f);
                addChild(rain, 10000);
            } else {
                CCParticleSnow *snow = CCParticleSnow::createWithTotalParticles(360);
                if (!snow) continue;
                if (weatherTexture) snow->setTexture(weatherTexture);
                snow->setPosition(Vec2(laneCenter, mapHeight + 24.0f));
                snow->setPosVar(Vec2(laneWidth * 0.55f, 0.0f));
                snow->setEmissionRate(24.0f);
                snow->setLife(17.0f);
                snow->setLifeVar(5.0f);
                snow->setStartSize(11.0f);
                snow->setStartSizeVar(5.0f);
                snow->setSpeed(18.0f + lane * 3.0f);
                snow->setSpeedVar(9.0f);
                snow->setGravity(Vec2((lane % 2 == 0) ? 5.0f : -5.0f, -2.0f));
                snow->setAngle(-90.0f);
                snow->setAngleVar(24.0f);
                addChild(snow, 10000);
            }
        }
    } else if (weather == "WIND") {
        // Several separate translucent wisps, each with its own drift speed,
        // height and phase. Their X positions span the entire map.
        for (int i = 0; i < 14; ++i) {
            Sprite *wisp = Sprite::create("Weather/wind_fog.png");
            if (!wisp) continue;
            const float x = mapWidth * (i + 0.5f) / 14.0f;
            const float y = mapHeight * (0.25f + 0.55f * ((i * 7) % 13) / 13.0f);
            wisp->setPosition(Vec2(x, y));
            wisp->setRotation(90.0f + (i % 3 - 1) * 9.0f);
            wisp->setScale(0.34f + (i % 4) * 0.12f);
            wisp->setOpacity(38 + (i % 4) * 12);
            addChild(wisp, 9000 + (i % 3));
            const float travel = 95.0f + (i % 5) * 24.0f;
            const float duration = 3.8f + (i % 4) * 1.1f;
            auto drift = Sequence::create(
                MoveBy::create(duration, Vec2(travel, (i % 2 == 0) ? 7.0f : -7.0f)),
                MoveBy::create(duration * 1.08f, Vec2(-travel, (i % 2 == 0) ? -7.0f : 7.0f)),
                nullptr);
            wisp->runAction(RepeatForever::create(drift));
        }
    }

	addMatchSpritesOnce("Effects/SkillEffect.plist");
	skillEffectBatch = SpriteBatchNode::create("Effects/SkillEffect.png");
	addChild(skillEffectBatch, kSkillEffectOrder);

	addMatchSpritesOnce("Effects/DamageEffect.plist");
	damageEffectBatch = SpriteBatchNode::create("Effects/DamageEffect.png");
	addChild(damageEffectBatch, kDamageEffectOrder);

	addMatchSpritesOnce("Effects/Shadows.plist");
	shadowBatch = SpriteBatchNode::create("Effects/Shadows.png");
	addChild(shadowBatch, kShadowOrder);
}

void GameLayer::updateGameTime(float dt)
{
	_battleRuntimeSystem->updateGameTime(this);
}

void GameLayer::updateViewPoint(float dt)
{
	_battleRuntimeSystem->updateViewPoint(this);
}

void GameLayer::setTowerState(int charId)
{
	_hudLayer->setTowerState(charId);
}

void GameLayer::updateHudSkillButtons()
{
	_hudLayer->updateSkillButtons();
}

void GameLayer::setHPLose(float percent)
{
	_hudLayer->setHPLose(percent);
}

void GameLayer::setCKRLose(bool isCRK2)
{
	_hudLayer->setCKRLose(isCRK2);
}

void GameLayer::setReport(const string &slayer, const string &dead, uint32_t killNum)
{
	_hudLayer->setReport(slayer, dead, killNum);
}

void GameLayer::resetStatusBar()
{
	_hudLayer->status_hpbar->setRotation(0);
}

void GameLayer::setCoin(const char *value)
{
	_hudLayer->setCoin(value);
}

void GameLayer::removeOugisMark(int type)
{
	if (type == 1)
	{
		if (_hudLayer->skill4Button)
		{
			if (_hudLayer->skill4Button->lockLabel1)
			{
				_hudLayer->skill4Button->lockLabel1->removeFromParent();
				_hudLayer->skill4Button->lockLabel1 = nullptr;
			}
		}
	}
	else
	{
		if (_hudLayer->skill5Button)
		{
			if (_hudLayer->skill5Button->lockLabel1)
			{
				_hudLayer->skill5Button->lockLabel1->removeFromParent();
				_hudLayer->skill5Button->lockLabel1 = nullptr;
			}
		}
	}
}

void GameLayer::checkTower()
{
	if (getGameMode() == GameMode::OneVsOne)
		return;

	int konohaTowerCount = 0;
	int akatsukiTowerCount = 0;

	for (auto tower : _TowerArray)
	{
		if (tower->isKonohaGroup())
			konohaTowerCount++;
		else
			akatsukiTowerCount++;
	}

	if (konohaTowerCount == 2)
	{
		aName = FlogEnum::PainFlog;
		kEXPBound = 50;
	}
	else if (konohaTowerCount == 1)
	{
		aName = FlogEnum::ObitoFlog;
		kEXPBound = 100;
	}

	if (akatsukiTowerCount == 2)
	{
		kName = FlogEnum::IzumoFlog;
		aEXPBound = 50;
	}
	else if (akatsukiTowerCount == 1)
	{
		kName = FlogEnum::KakashiFlog;
		aEXPBound = 100;
	}

	for (auto hero : getGameLayer()->_CharacterArray)
	{
		if (hero->isNotCom())
			continue;

		if (hero->isKonohaGroup())
		{
			hero->battleCondiction = konohaTowerCount - akatsukiTowerCount;
			if (konohaTowerCount == 1)
			{
				hero->isBaseDanger = true;
			}
		}
		else
		{
			hero->battleCondiction = akatsukiTowerCount - konohaTowerCount;
			if (_isHardCoreGame)
			{
				if (akatsukiTowerCount == 1)
				{
					hero->isBaseDanger = true;
				}
			}
		}
	}

	if (konohaTowerCount == 0 || akatsukiTowerCount == 0)
	{
		if (playerGroup == Group::Konoha)
			onGameOver(konohaTowerCount != 0);
		else
			onGameOver(akatsukiTowerCount != 0);
	}
}

void GameLayer::clearDoubleClick()
{
	if (_hudLayer->skill1Button->getDoubleSkill() &&
		_hudLayer->skill1Button->_clickNum >= 1)
	{
		_hudLayer->skill1Button->setFreezeAction(nullptr);
		_hudLayer->skill1Button->beganAnimation();
	}
}

void GameLayer::JoyStickRelease()
{
	if (currentPlayer->getState() == State::WALK)
	{
		currentPlayer->idle();
	}
}

void GameLayer::JoyStickUpdate(Vec2 direction)
{
	if (!ougisChar)
	{
		if (_recallActive && ((direction.x * direction.x + direction.y * direction.y) > 0.0025f))
			cancelRecall();
		currentPlayer->walk(direction);
	}
}

void GameLayer::beginRecall()
{
	if (!currentPlayer || currentPlayer->getState() == State::DEAD || _isGameOver || _isExiting)
		return;
	// A second press restarts the five-second channel instead of applying cooldown.
	_recallActive = true;
	_recallElapsed = 0.0f;
	_isAttackButtonRelease = true;
	currentPlayer->stopAllActions();
	currentPlayer->idle();
	if (_hudLayer && _hudLayer->recallCountdownLabel)
	{
		_hudLayer->recallCountdownLabel->setString("5");
		_hudLayer->recallCountdownLabel->setVisible(true);
		if (_hudLayer->recallButton)
			_hudLayer->recallCountdownLabel->setPosition(_hudLayer->recallButton->getPosition() + Vec2(_hudLayer->recallButton->getContentSize().width * 0.5f, _hudLayer->recallButton->getContentSize().height + 5.0f));
	}
	unschedule(schedule_selector(GameLayer::updateRecall));
	schedule(schedule_selector(GameLayer::updateRecall), 0.05f);
}

void GameLayer::cancelRecall()
{
	if (!_recallActive) return;
	_recallActive = false;
	unschedule(schedule_selector(GameLayer::updateRecall));
	if (_hudLayer && _hudLayer->recallCountdownLabel)
		_hudLayer->recallCountdownLabel->setVisible(false);
}

void GameLayer::updateRecall(float dt)
{
	if (!_recallActive || !currentPlayer || currentPlayer->getState() == State::DEAD)
	{ cancelRecall(); return; }
	_recallElapsed += dt;
	const int remaining = MAX(0, 5 - static_cast<int>(_recallElapsed));
	if (_hudLayer && _hudLayer->recallCountdownLabel)
		_hudLayer->recallCountdownLabel->setString(format("{}", remaining).c_str());
	if (_recallElapsed >= 5.0f)
	{
		_recallActive = false;
		unschedule(schedule_selector(GameLayer::updateRecall));
		currentPlayer->stopAllActions();
		currentPlayer->setPosition(currentPlayer->getSpawnPoint());
		reorderChild(currentPlayer, -static_cast<int>(currentPlayer->getPositionY()));
		currentPlayer->idle();
		if (_hudLayer && _hudLayer->recallCountdownLabel)
			_hudLayer->recallCountdownLabel->setVisible(false);
	}
}

void GameLayer::attackButtonClick(ABType type)
{
	if (type == Recall)
	{
		beginRecall();
		return;
	}
	if (_recallActive) cancelRecall();
	if (type == NAttack)
	{
		_isAttackButtonRelease = false;
	}

	if (type == Item1)
	{
		currentPlayer->setItem(type);
	}
	else
	{
		currentPlayer->attack(type);
	}
}

void GameLayer::gearButtonClick(GearType type)
{
	currentPlayer->useGear(type);
}

void GameLayer::attackButtonRelease()
{
	_isAttackButtonRelease = true;
}

void GameLayer::onPause()
{
	if (_isPause)
		return;

	_isPause = true;
	RenderTexture *snapshoot = RenderTexture::create(winSize.width, winSize.height);
	Scene *f = Director::sharedDirector()->getRunningScene();
	Ref *pObject = f->getChildren()->objectAtIndex(0);
	BGLayer *bg = (BGLayer *)pObject;
	snapshoot->begin();
	bg->visit();

	visit();
	snapshoot->end();

	Scene *pscene = Scene::create();
	PauseLayer *layer = PauseLayer::create(snapshoot);
	pscene->addChild(layer);
	Director::sharedDirector()->pushScene(pscene);
}

void GameLayer::resumeFromPause()
{
	if (!_isPause)
		return;

	if (UserDefault::sharedUserDefault()->getBoolForKey("isBGM"))
	{
		SimpleAudioEngine::sharedEngine()->resumeBackgroundMusic();
	}
	if (UserDefault::sharedUserDefault()->getBoolForKey("isVoice"))
	{
		SimpleAudioEngine::sharedEngine()->resumeAllEffects();
	}

	Director::sharedDirector()->popScene();
	_isPause = false;
}

void GameLayer::onGear()
{
	if (!_enableGear)
		return;
	if (_isGear)
		return;
	_isGear = true;

	RenderTexture *snapshoot = RenderTexture::create(winSize.width, winSize.height);
	Scene *f = Director::sharedDirector()->getRunningScene();
	Ref *pObject = f->getChildren()->objectAtIndex(0);
	BGLayer *bg = (BGLayer *)pObject;
	snapshoot->begin();
	bg->visit();

	visit();
	snapshoot->end();

	Scene *pscene = Scene::create();
	GearLayer *layer = GearLayer::create(snapshoot);
	_gearLayer = layer;
	layer->updatePlayerGear();
	pscene->addChild(layer);
	Director::sharedDirector()->pushScene(pscene);
}

void GameLayer::onGameOver(bool isWin)
{
	if (_isGameOver)
		return;
	_isGameOver = true;

	// Stop match-level repeating callbacks immediately. In particular, the
	// 15-second lane-minion wave must not spawn behind the result screen.
	unschedule(schedule_selector(GameLayer::addFlog));
	unschedule(schedule_selector(GameLayer::updateGameTime));
	unschedule(schedule_selector(GameLayer::checkBackgroundMusic));
	unschedule(schedule_selector(GameLayer::updateViewPoint));

	// Stop per-character AI callbacks as soon as this match ends. These
	// callbacks belong to child characters, not to GameLayer, so unscheduling
	// only GameLayer callbacks leaves old AI running behind the result scene.
	// Clear retained target references as well, so the outgoing match cannot
	// keep references to characters that will be removed during cleanup.
	for (auto hero : _CharacterArray)
	{
		if (hero)
		{
			hero->unschedule(schedule_selector(CharacterBase::setAI));
			hero->_mainTarget = nullptr;
		}
	}

	removeKeyEventHandler();

	if (_isPause)
	{
		_isPause = false;
		Director::sharedDirector()->popScene();
	}
	if (_isGear)
	{
		_isGear = false;
		Director::sharedDirector()->popScene();
	}

	RenderTexture *snapshoot = RenderTexture::create(winSize.width, winSize.height);
	Scene *f = Director::sharedDirector()->getRunningScene();
	Ref *pObject = f->getChildren()->objectAtIndex(0);
	BGLayer *bg = (BGLayer *)pObject;
	snapshoot->begin();
	bg->visit();
	visit();
	snapshoot->end();

	getGameModeHandler()->Internal_GameOver();

	Scene *pscene = Scene::create();
	GameOver *layer = GameOver::create(snapshoot);
	layer->setWin(isWin);
	pscene->addChild(layer);
	Director::sharedDirector()->pushScene(pscene);
}

void GameLayer::cleanupAfterReturn(float dt)
{
	if (!_isExiting)
		return;

	_isExiting = false;
	onLeft();
}

void GameLayer::onLeft()
{
	// Do not release sprite frames while the outgoing gameplay scene is still
	// being rendered by TransitionFade. Cocos2d calls cleanup() on the outgoing
	// scene only after the transition has finished; resources are released there.
	removeKeyEventHandler();
	SimpleAudioEngine::sharedEngine()->stopAllEffects();
	SimpleAudioEngine::sharedEngine()->stopBackgroundMusic(true);
	lua_call_func(UiFlowKeys::kOnGameOver);
}

void GameLayer::cleanup()
{
	// Combat observers live in the process-wide CCNotificationCenter, not in
	// this GameLayer. Layer::cleanup() stops child actions but does not remove
	// those observers. If they survive this match, the next match's
	// "acceptAttack" notification can call CharacterBase::acceptAttack() on
	// a character from the previous match (use-after-free / stale target).
	// Detach every combat observer while the unit pointers are still valid.
	auto notificationCenter = CCNotificationCenter::sharedNotificationCenter();
	auto detachCombatObserver = [&](auto &&self, CharacterBase *unit) -> void {
		if (!unit)
			return;

		notificationCenter->removeObserver(unit, "acceptAttack");
		for (auto summon : unit->getMonsterArray())
			self(self, summon);
	};

	for (auto hero : _CharacterArray)
		detachCombatObserver(detachCombatObserver, hero);
	for (auto tower : _TowerArray)
		detachCombatObserver(detachCombatObserver, tower);
	for (auto flog : _KonohaFlogArray)
		detachCombatObserver(detachCombatObserver, flog);
	for (auto flog : _AkatsukiFlogArray)
		detachCombatObserver(detachCombatObserver, flog);

	// First stop every child action/selector. Then release the frame-cache
	// entries, so no character animation can still request a frame being freed.
	Layer::cleanup();

	if (_didCleanupAssets)
		return;
	_didCleanupAssets = true;

	// Character atlases are retained in SpriteFrameCache and loaded only once
	// by LoadLayer::perloadCharIMG(). The previous unloadAllCharsIMG() path
	// called removeSpriteFramesFromFile() for every selected character during
	// result-scene cleanup; tombstones show SIGSEGV inside that cache removal.
	// Keep these frames cached instead of releasing them during match teardown.
	removeSprites(format("Unit/Tower/Tower{}.plist", mapId));

	// Keep the shared match atlases cached. Their loaders use add*SpritesOnce(),
	// so removing them here would make the next match skip reloading missing frames.

	if (_isHardCoreGame)
	{
		KTools::prepareFileOGG(GuardianEnum::Han, true);
		KTools::prepareFileOGG(GuardianEnum::Roshi, true);
	}

	KTools::prepareFileOGG("Effect", true);
	KTools::prepareFileOGG("Ougis", true);

	_CharacterArray.clear();
	_TowerArray.clear();
	_KonohaFlogArray.clear();
	_AkatsukiFlogArray.clear();

	// UI.plist and Map.plist are shared by the menu, character select and
	// gameplay HUD. Keep these shared atlases cached after the match ends.
	// The next scene may already have loaded and started using them while
	// this outgoing GameLayer receives cleanup() after the fade transition.
}

void GameLayer::checkBackgroundMusic(float dt)
{
	if (UserDefault::sharedUserDefault()->getBoolForKey("isBGM"))
	{
		if (!SimpleAudioEngine::sharedEngine()->isBackgroundMusicPlaying())
		{
			if (!_isHardCoreGame)
			{
				SimpleAudioEngine::sharedEngine()->playBackgroundMusic(BATTLE_MUSIC);
			}
			else
			{
				int id = (mapId - 1) > 4 ? 4 : (mapId - 1);
				if (_playNum == 0)
				{
					SimpleAudioEngine::sharedEngine()->playBackgroundMusic(format("Audio/Music/Battle{}.ogg", 2 + id * 3).c_str(), false);
					_playNum++;
				}
				else if (_playNum == 1)
				{
					SimpleAudioEngine::sharedEngine()->playBackgroundMusic(format("Audio/Music/Battle{}.ogg", 3 + id * 3).c_str(), false);
					_playNum++;
				}
				else if (_playNum == 2)
				{
					SimpleAudioEngine::sharedEngine()->playBackgroundMusic(format("Audio/Music/Battle{}.ogg", 1 + id * 3).c_str(), false);
					_playNum = 0;
				}
			}
		}
	}
}

void GameLayer::setOugis(CharacterBase *sender)
{
	if (!_hudLayer->ougisLayer)
	{
		ougisChar = sender;

		CCArray *childArray = getChildren();
		Ref *pObject;
		CCARRAY_FOREACH(childArray, pObject)
		{
			auto object = (Node *)pObject;
			object->pauseSchedulerAndActions();
		}
		pauseSchedulerAndActions();

		updateViewPoint(0.01f);

		blend = LayerColor::create(ccc4(0, 0, 0, 200), winSize.width, winSize.height);
		blend->setPosition(Vec2(-getPositionX(), 0));
		addChild(blend, 1000);
		sender->setZOrder(2000);

		if (UserDefault::sharedUserDefault()->getBoolForKey("isVoice"))
		{
			SimpleAudioEngine::sharedEngine()->playEffect(format("Audio/Ougis/{}_ougis.ogg", ougisChar->getName()).c_str());
		}

		_hudLayer->setOugis(ougisChar->getName(), ougisChar->getGroup());
	}
}

void GameLayer::removeOugis()
{
	ougisChar->setZOrder(-ougisChar->getPositionY());
	CCArray *childArray = getChildren();
	Ref *pObject;
	CCARRAY_FOREACH(childArray, pObject)
	{
		auto object = (Node *)pObject;
		object->resumeSchedulerAndActions();
	}
	resumeSchedulerAndActions();

	blend->removeFromParent();
	ougisChar = nullptr;
}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
extern "C" void MacKeyboard_register();
extern "C" void MacKeyboard_unregister();
#endif

void GameLayer::setKeyEventHandler()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	Director::sharedDirector()->getOpenGLView()->setAccelerometerKeyHook((GLView::LPFN_ACCELEROMETER_KEYHOOK)(&GameLayer::LPFN_ACCELEROMETER_KEYHOOK));
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
	glfwSetKeyCallback(_window, keyEventHandle);
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
	MacKeyboard_register();
#endif
}

void GameLayer::removeKeyEventHandler()
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	Director::sharedDirector()->getOpenGLView()->setAccelerometerKeyHook(nullptr);
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
	glfwSetKeyCallback(_window, nullptr);
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
	MacKeyboard_unregister();
#endif
}

int GameLayer::getMapCount()
{
	int index = 1;
	int mapCount = 0;
	auto fileUtils = FileUtils::sharedFileUtils();
	while (fileUtils->isFileExist(format("Maps/{}.tmx", index++).c_str()))
		mapCount++;
	CCLOG("===== Found %d maps =====", mapCount);
	return mapCount;
}

void GameLayer::invokeAllCallbacks()
{
	isHUDInitialized = true;
	if (callbackssList.size() > 0)
	{
		for (auto &callback : callbackssList)
			callback();
		callbackssList.clear();
	}
}

Vec2 GameLayer::getCustomSpawnPoint(HeroData &data)
{
	data.isInit = true;
	return data.group == Group::Konoha ? Vec2(432, 80) : Vec2(2608, 80);
}

void GameLayer::clearAllFlogsMainTarget(CharacterBase *target)
{
	UnitEx::clearMainTarget(target, _KonohaFlogArray);
	UnitEx::clearMainTarget(target, _AkatsukiFlogArray);
}

void GameLayer::clearAllUnitsMainTarget(CharacterBase *target)
{
	clearAllFlogsMainTarget(target);
	UnitEx::clearMainTarget(target, _AkatsukiFlogArray);
}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#define isPressed(__KEY__) _isPressed(__KEY__)
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
#if __has_include("glfw3.h")
#include "glfw3.h"
#elif __has_include(<GLFW/glfw3.h>)
#include <GLFW/glfw3.h>
#elif __has_include("glfw3/include/mac/glfw3.h")
#include "glfw3/include/mac/glfw3.h"
#else
#error "GLFW header not found. Check include paths."
#endif
#define isPressed(__KEY__) glfwGetKey(_window, __KEY__)
#endif

/**
 * Use __W __S __D __A control when to force move
 */
#define MOVE(__W, __S, __D, __A, name, keyState)                                    \
	{                                                                               \
		if (keyState)                                                               \
			_gLayer->_lastPressedMovementKey = name;                                \
		else if (_gLayer->_lastPressedMovementKey == name)                          \
			_gLayer->_lastPressedMovementKey = -100;                                \
		int horizontal;                                                             \
		int vertical;                                                               \
		if (__W)                                                                    \
		{                                                                           \
			vertical = (isPressed(KEY_W) ? 1 : -1);                                 \
		}                                                                           \
		else if (__S)                                                               \
		{                                                                           \
			vertical = (isPressed(KEY_S) ? -1 : 1);                                 \
		}                                                                           \
		else                                                                        \
		{                                                                           \
			vertical = (isPressed(KEY_W) ? 1 : -1) + (isPressed(KEY_S) ? -1 : 1);   \
			vertical = abs(vertical) > 1 ? vertical / 2 : vertical;                 \
		}                                                                           \
		if (__D)                                                                    \
		{                                                                           \
			horizontal = (isPressed(KEY_D) ? 1 : -1);                               \
		}                                                                           \
		else if (__A)                                                               \
		{                                                                           \
			horizontal = (isPressed(KEY_A) ? -1 : 1);                               \
		}                                                                           \
		else                                                                        \
		{                                                                           \
			horizontal = (isPressed(KEY_D) ? 1 : -1) + (isPressed(KEY_A) ? -1 : 1); \
			horizontal = abs(horizontal) > 1 ? horizontal / 2 : horizontal;         \
		}                                                                           \
		if (horizontal != 0 || vertical != 0)                                       \
		{                                                                           \
			if (!_gLayer->ougisChar)                                                \
				_gLayer->currentPlayer->walk(Vec2(horizontal, vertical));           \
		}                                                                           \
		else if (_gLayer->currentPlayer->getState() == State::WALK)                 \
		{                                                                           \
			_gLayer->_lastPressedMovementKey = -100;                                \
			_gLayer->currentPlayer->idle();                                         \
		}                                                                           \
		break;                                                                      \
	}

#define ON_GEAR_BY(__ID__, __KEY_STATE__)                                     \
	if (_gLayer->_isGear && __KEY_STATE__)                                    \
	{                                                                         \
		auto &gearBtns = _gLayer->_gearLayer->_screwLayer->getGearBtnArray(); \
		if (gearBtns.size() >= __ID__ - 1)                                    \
		{                                                                     \
			auto gear_btn = gearBtns.at(__ID__ - 1);                          \
			if (gear_btn)                                                     \
				gear_btn->click();                                            \
		}                                                                     \
	}                                                                         \
	break;

bool GameLayer::checkHasAnyMovement()
{
	if (_gLayer)
	{
		if (_gLayer->_lastPressedMovementKey != -100)
		{
			keyEventHandle(_window, _gLayer->_lastPressedMovementKey, 0, 1, 0);
			return true;
		}
	}
	return false;
}

/** NOTE: Impl key listener */
void GameLayer::keyEventHandle(GLFWwindow *window, int key, int scancode, int keyState, int mods)
{
	// NOTE: only attack button can hold
	//  Other keys is only click
	if (keyState == 2 && key != KEY_J)
		return;
	switch (key)
	{
	case KEY_W:
		// case KEY_UP:
		MOVE(keyState, 0, 0, 0, KEY_W, keyState);
	case KEY_S:
		// case KEY_DOWN:
		MOVE(0, keyState, 0, 0, KEY_S, keyState);
	case KEY_A:
		// case KEY_LEFT:
		MOVE(0, 0, keyState, 0, KEY_A, keyState);
	case KEY_D:
		// case KEY_RIGHT:
		MOVE(0, 0, 0, keyState, KEY_D, keyState);
	case KEY_J:
		if (keyState)
			_gLayer->_hudLayer->nAttackButton->click();
		else
			_gLayer->_isAttackButtonRelease = true;
		break;
	case KEY_L: // Ramen button
		if (keyState)
			_gLayer->_hudLayer->item1Button->click();
		break;
	case KEY_H: // Ougis 2 buttons
		if (keyState)
			_gLayer->_hudLayer->skill5Button->click();
		break;
	case KEY_K: // Ougis 1 buttons
		if (keyState)
			_gLayer->_hudLayer->skill4Button->click();
		break;
	case KEY_U: // skill 1
		if (keyState)
			_gLayer->_hudLayer->skill1Button->click();
		break;
	case KEY_I: // skill 2
		if (keyState)
			_gLayer->_hudLayer->skill2Button->click();
		break;
	case KEY_O: // skill 3
		if (keyState)
			_gLayer->_hudLayer->skill3Button->click();
		break;
		// Gear buttons
	case KEY_1:
	case KEY_KP_1:
		ON_GEAR_BY(1, keyState);
	case KEY_2:
	case KEY_KP_2:
		ON_GEAR_BY(2, keyState);
	case KEY_3:
	case KEY_KP_3:
		ON_GEAR_BY(3, keyState);
	case KEY_4:
	case KEY_KP_4:
		ON_GEAR_BY(4, keyState);
	case KEY_5:
	case KEY_KP_5:
		ON_GEAR_BY(5, keyState);
	case KEY_6:
	case KEY_KP_6:
		ON_GEAR_BY(6, keyState);
	case KEY_7:
	case KEY_KP_7:
		ON_GEAR_BY(7, keyState);
	case KEY_8:
	case KEY_KP_8:
		ON_GEAR_BY(8, keyState);
	case KEY_9:
	case KEY_KP_9:
		ON_GEAR_BY(9, keyState);
	case KEY_0:
	case KEY_KP_0:
		break;
	/* Item buttons */
	// Item 1 & Purchase
	case KEY_B:
		if (keyState)
		{
			if (_gLayer->_isGear)
				_gLayer->_gearLayer->confirmPurchase();
			else
				_gLayer->_hudLayer->getItem3Button()->click();
		}
		break;
	// Item 2
	case KEY_N:
		if (keyState)
			_gLayer->_hudLayer->getItem4Button()->click();
		break;
	// Item 3
	case KEY_M:
		if (keyState)
			_gLayer->_hudLayer->getItem2Button()->click();
		break;
	case KEY_ESCAPE:
	case KEY_ENTER:
		if (keyState && _gLayer->_isStarted == true)
		{
			if (_gLayer->_isPause)
			{
				_gLayer->resumeFromPause();
			}
			else if (_gLayer->_isGear)
			{
				Director::sharedDirector()->popScene();
				_gLayer->_isGear = false;
			}
			else
			{
				_gLayer->onPause(); // enter pause menu
			}
		}
		break;
	case KEY_SPACE:
		if (_gLayer->_enableGear && _gLayer->_isStarted && keyState && !_gLayer->_isPause)
		{
			if (_gLayer->_isGear)
			{
				Director::sharedDirector()->popScene();
				_gLayer->_isGear = false;
			}
			else
			{
				_gLayer->onGear(); // enter gear shop
			}
		}
		break;
	case KEY_F11:
		// if (keyState)
		// {
		// 	// SET_FULL_SCREEN_MODE(_window, _isFullScreen);
		// 	GLFWmonitor *monitor = glfwGetPrimaryMonitor();
		// 	if (nullptr == monitor)
		// 	{
		// 		return;
		// 	}
		// 	const GLFWvidmode *videoMode = glfwGetVideoMode(monitor);
		// 	int width, height;
		// 	glfwGetWindowSize(_window, &width, &height);
		// 	if (_isFullScreen)
		// 	{
		// 		glfwSetWindowMonitor(_window, nullptr, videoMode->width / 2, videoMode->height / 2, WIDTH, HEIGHT, videoMode->refreshRate);
		// 		glfwSetWindowPos(_window,
		// 						 (videoMode->width - WIDTH) / 2,
		// 						 (videoMode->height - HEIGHT) * 0.35f);
		// 	}
		// 	else
		// 	{
		// 		glfwSetWindowMonitor(_window, nullptr, 0, 0, videoMode->width, videoMode->height, videoMode->refreshRate);
		// 		Director::sharedDirector()->getOpenGLView()->updateFrameSize(videoMode->width,videoMode->height);
		// 	}
		// 	_isFullScreen = !_isFullScreen;
		// }
		break;
	}
}

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)

void GameLayer::LPFN_ACCELEROMETER_KEYHOOK(UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_SYSKEYDOWN:
	case WM_KEYDOWN:
		keyEventHandle(nullptr, wParam, 0, 1, 0);
		break;
	case WM_SYSKEYUP:
	case WM_KEYUP:
		keyEventHandle(nullptr, wParam, 0, 0, 0);
		break;
	}
}

#endif

#endif

#if (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)

static bool s_macKeyState[256] = {};

#define isPressed(__KEY__) ((__KEY__) < 256 && s_macKeyState[__KEY__])

#define MOVE_MAC(__W, __S, __D, __A, name, keyState)                                    \
	{                                                                               \
		if (keyState)                                                               \
			_gLayer->_lastPressedMovementKey = name;                                \
		else if (_gLayer->_lastPressedMovementKey == name)                          \
			_gLayer->_lastPressedMovementKey = -100;                                \
		int horizontal;                                                             \
		int vertical;                                                               \
		if (__W)                                                                    \
		{                                                                           \
			vertical = (isPressed(KEY_W) ? 1 : -1);                                \
		}                                                                           \
		else if (__S)                                                               \
		{                                                                           \
			vertical = (isPressed(KEY_S) ? -1 : 1);                                \
		}                                                                           \
		else                                                                        \
		{                                                                           \
			vertical = (isPressed(KEY_W) ? 1 : -1) + (isPressed(KEY_S) ? -1 : 1);  \
			vertical = abs(vertical) > 1 ? vertical / 2 : vertical;                \
		}                                                                           \
		if (__D)                                                                    \
		{                                                                           \
			horizontal = (isPressed(KEY_D) ? 1 : -1);                              \
		}                                                                           \
		else if (__A)                                                               \
		{                                                                           \
			horizontal = (isPressed(KEY_A) ? -1 : 1);                              \
		}                                                                           \
		else                                                                        \
		{                                                                           \
			horizontal = (isPressed(KEY_D) ? 1 : -1) + (isPressed(KEY_A) ? -1 : 1); \
			horizontal = abs(horizontal) > 1 ? horizontal / 2 : horizontal;        \
		}                                                                           \
		if (horizontal != 0 || vertical != 0)                                       \
		{                                                                           \
			if (!_gLayer->ougisChar)                                                \
				_gLayer->currentPlayer->walk(Vec2(horizontal, vertical));           \
		}                                                                           \
		else if (_gLayer->currentPlayer->getState() == State::WALK)                 \
		{                                                                           \
			_gLayer->_lastPressedMovementKey = -100;                                \
			_gLayer->currentPlayer->idle();                                         \
		}                                                                           \
		break;                                                                      \
	}

void GameLayer::keyEventHandle(int key, int keyState)
{
	if (!_gLayer || !_gLayer->currentPlayer)
		return;

	if (key >= 0 && key < 256)
		s_macKeyState[key] = (keyState != 0);

	switch (key)
	{
	case KEY_W:
		MOVE_MAC(keyState, 0, 0, 0, KEY_W, keyState);
	case KEY_S:
		MOVE_MAC(0, keyState, 0, 0, KEY_S, keyState);
	case KEY_A:
		MOVE_MAC(0, 0, keyState, 0, KEY_A, keyState);
	case KEY_D:
		MOVE_MAC(0, 0, 0, keyState, KEY_D, keyState);
	case KEY_J:
		if (keyState)
			_gLayer->_hudLayer->nAttackButton->click();
		else
			_gLayer->_isAttackButtonRelease = true;
		break;
	case KEY_L:
		if (keyState)
			_gLayer->_hudLayer->item1Button->click();
		break;
	case KEY_H:
		if (keyState)
			_gLayer->_hudLayer->skill5Button->click();
		break;
	case KEY_K:
		if (keyState)
			_gLayer->_hudLayer->skill4Button->click();
		break;
	case KEY_U:
		if (keyState)
			_gLayer->_hudLayer->skill1Button->click();
		break;
	case KEY_I:
		if (keyState)
			_gLayer->_hudLayer->skill2Button->click();
		break;
	case KEY_O:
		if (keyState)
			_gLayer->_hudLayer->skill3Button->click();
		break;
	case KEY_1: case KEY_KP_1:
		if (_gLayer->_isGear && keyState) { auto &gb = _gLayer->_gearLayer->_screwLayer->getGearBtnArray(); if (gb.size()>=1 && gb.at(0)) gb.at(0)->click(); } break;
	case KEY_2: case KEY_KP_2:
		if (_gLayer->_isGear && keyState) { auto &gb = _gLayer->_gearLayer->_screwLayer->getGearBtnArray(); if (gb.size()>=2 && gb.at(1)) gb.at(1)->click(); } break;
	case KEY_3: case KEY_KP_3:
		if (_gLayer->_isGear && keyState) { auto &gb = _gLayer->_gearLayer->_screwLayer->getGearBtnArray(); if (gb.size()>=3 && gb.at(2)) gb.at(2)->click(); } break;
	case KEY_B:
		if (keyState) { if (_gLayer->_isGear) _gLayer->_gearLayer->confirmPurchase(); else _gLayer->_hudLayer->getItem3Button()->click(); } break;
	case KEY_N:
		if (keyState) _gLayer->_hudLayer->getItem4Button()->click(); break;
	case KEY_M:
		if (keyState) _gLayer->_hudLayer->getItem2Button()->click(); break;
	case KEY_SPACE:
		if (_gLayer->_enableGear && _gLayer->_isStarted && keyState && !_gLayer->_isPause)
		{
			if (_gLayer->_isGear)
			{
				Director::sharedDirector()->popScene();
				_gLayer->_isGear = false;
			}
			else
			{
				_gLayer->onGear();
			}
		}
		break;
	case KEY_ESCAPE: case KEY_ENTER:
		if (keyState && _gLayer->_isStarted)
		{
			if (_gLayer->_isPause) { _gLayer->resumeFromPause(); }
			else if (_gLayer->_isGear) { Director::sharedDirector()->popScene(); _gLayer->_isGear = false; }
			else { _gLayer->onPause(); }
		}
		break;
	}
}

bool GameLayer::checkHasAnyMovement()
{
	if (_gLayer && _gLayer->_lastPressedMovementKey != -100)
	{
		keyEventHandle(_gLayer->_lastPressedMovementKey, 1);
		return true;
	}
	return false;
}

#elif !(CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
bool GameLayer::checkHasAnyMovement()
{
	return false;
}
#endif
