#include "StartMenu.h"
#include "UI/GameModeLayer.h"
#include "UI/ModeMenuButton.hpp"
#include "Constants/UiFlowKeys.hpp"

extern const GameData kDefaultGameData;

// Read one mode's visual layout from lua/config.lua.
// Lua coordinates use the project's 570x320 design resolution.
static bool getModeImageLayoutFromLua(int modeIndex, string &imagePath, float &x, float &y, float &scale)
{
    auto pStack = get_luastack;
    auto state = pStack->getLuaState();

    lua_getglobal(state, "MODE_IMAGE_LAYOUT");
    if (!lua_istable(state, -1))
    {
        lua_pop(state, 1);
        return false;
    }

    lua_rawgeti(state, -1, modeIndex + 1);
    if (!lua_istable(state, -1))
    {
        lua_pop(state, 2);
        return false;
    }

    lua_getfield(state, -1, "image");
    if (lua_isstring(state, -1))
        imagePath = lua_tostring(state, -1);
    lua_pop(state, 1);

    const auto readNumber = [state](const char *key, float &value)
    {
        lua_getfield(state, -1, key);
        if (lua_isnumber(state, -1))
            value = static_cast<float>(lua_tonumber(state, -1));
        lua_pop(state, 1);
    };

    readNumber("x", x);
    readNumber("y", y);
    readNumber("scale", scale);

    lua_pop(state, 2);
    return true;
}

// Read the Game Mode background path and scale multiplier from lua/config.lua.
// Scale 1.0 keeps the existing full-screen fit; values above/below 1.0 enlarge/shrink it.
static void getGameModeBackgroundSettingsFromLua(string &imagePath, float &scale)
{
	auto pStack = get_luastack;
	auto state = pStack->getLuaState();

	lua_getglobal(state, "GAME_MODE_BACKGROUND");
	if (!lua_istable(state, -1))
	{
		lua_pop(state, 1);
		return;
	}

	lua_getfield(state, -1, "image");
	if (lua_isstring(state, -1))
		imagePath = lua_tostring(state, -1);
	lua_pop(state, 1);

	lua_getfield(state, -1, "scale");
	if (lua_isnumber(state, -1))
		scale = static_cast<float>(lua_tonumber(state, -1));
	lua_pop(state, 1);
}

// const GameModeData &GameModeData::from(const char *path)
// {
//     GameModeData data = {}
//     return data;
// }

bool GameModeLayer::init()
{
	string backgroundPath = "mode_bg.png";
	float backgroundScale = 1.0f;
	getGameModeBackgroundSettingsFromLua(backgroundPath, backgroundScale);

	auto bgSprite = Sprite::create(backgroundPath.c_str());
	FULL_SCREEN_SPRITE(bgSprite);
	// Apply one uniform Lua scale multiplier on top of the normal full-screen fit.
	bgSprite->setScale(bgSprite->getScale() * backgroundScale);
	bgSprite->setAnchorPoint(Vec2(0, 0));
	bgSprite->setPosition(Vec2(0, 0));
	addChild(bgSprite, -100);

	// menu bars
	auto menu_bar_b = Sprite::create("menu_bar2.png");
	menu_bar_b->setAnchorPoint(Vec2(0, 0));
	FULL_SCREEN_SPRITE(menu_bar_b);
	addChild(menu_bar_b, 2);

	auto menu_bar_t = Sprite::create("menu_bar3.png");
	menu_bar_t->setAnchorPoint(Vec2(0, 0));
	menu_bar_t->setPosition(Vec2(0, winSize.height - menu_bar_t->getContentSize().height));
	FULL_SCREEN_SPRITE(menu_bar_t);
	addChild(menu_bar_t, 2);

	auto modemenu_title = Sprite::createWithSpriteFrameName("startmenu_title.png");
	modemenu_title->setAnchorPoint(Vec2(0, 0));
	modemenu_title->setPosition(Vec2(2, winSize.height - modemenu_title->getContentSize().height - 2));
	addChild(modemenu_title, 3);

	initModeData();

	// Init mode images. Defaults preserve the original layout if Lua settings are absent.
	const int offset = (winSize.width - 460) / 2 + 100 / 2;
	const float posY = (winSize.height / 2) + 30;
	for (size_t i = 0; i < GameMode::__Internal_Max_Length; i++)
	{
		string modeImagePath = format("GameMode/{}.png", i + 1);
		float luaX = 0.0f;
		float luaY = 0.0f;
		float modeScale = 1.0f;
		// Read the optional Lua image path before creating the button.
		getModeImageLayoutFromLua(static_cast<int>(i), modeImagePath, luaX, luaY, modeScale);
		auto mode_btn = ModeMenuButton::create(modeImagePath);
		mode_btn->mode = (GameMode)i;
		mode_btn->setDelegate(this);

		float x = 0.0f;
		float y = 0.0f;
		if (i < 3)
		{
			x = static_cast<float>(offset);
			y = (posY + 55 + 7.5f) - static_cast<float>(i) * (55 + 7.5f);
		}
		else if (i < 6)
		{
			x = static_cast<float>(offset + 10 + (static_cast<int>(i) - 2) * (80 + 5));
			y = posY;
		}
		else
		{
			x = static_cast<float>(offset + 20 + (80 + 5) * 4);
			y = (posY + 47) - static_cast<float>(i - 6) * (86 + 8.0f);
		}

		float luaLayoutX = x * 570.0f / static_cast<float>(winSize.width);
		float luaLayoutY = y * 320.0f / static_cast<float>(winSize.height);
		// Read layout values; path was already applied before button creation.
		getModeImageLayoutFromLua(static_cast<int>(i), modeImagePath, luaLayoutX, luaLayoutY, modeScale);
		x = luaLayoutX * static_cast<float>(winSize.width) / 570.0f;
		y = luaLayoutY * static_cast<float>(winSize.height) / 320.0f;

		mode_btn->setPosition(Vec2(x, y));
		mode_btn->setScale(modeScale);
		menuButtons[i] = mode_btn;
		addChild(mode_btn);
	}

	for (size_t i = 0; i < menuButtons.size(); i++)
	{
		if (modes[i].isLocked)
		{
			menuButtons.at(i)->useMask2 = modes.at(i).useMask2;
			menuButtons.at(i)->lock();
		}
	}

	menuLabel = CCLabelTTF::create();
	menuLabel->setAnchorPoint(Vec2(0, 0));
	menuLabel->setPosition(Vec2(10, 2));
	addChild(menuLabel, 5);

	// init return button
	auto return_img = MenuItemSprite::create(Sprite::create("UI/return_btn.png"), nullptr, nullptr, this, menu_selector(GameModeLayer::backToMenu));
	Menu *return_btn = Menu::create(return_img, nullptr);
	return_btn->setAnchorPoint(Vec2(1, 0.5f));
	return_btn->setPosition(winSize.width - 38, 65);
	addChild(return_btn, 5);

	return Layer::init();
}

void GameModeLayer::backToMenu(Ref *sender)
{
	SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/cancel.ogg");

	auto menuScene = Scene::create();
	auto menuLayer = StartMenu::create();
	menuScene->addChild(menuLayer);
	Director::sharedDirector()->replaceScene(TransitionFade::create(1.0f, menuScene));
}

void GameModeLayer::initModeData()
{
	// init mode text data
	auto lang = Application::sharedApplication()->getCurrentLanguage();
	if (lang == LanguageType::kLanguageChinese)
	{
		modes[GameMode::OneVsOne] = {"1 VS 1", ""};
		modes[GameMode::Classic] = {"3 VS 3", "经典模式"};
		modes[GameMode::FourVsFour] = {"5 VS 5", ""};
		modes[GameMode::HardCore_4Vs4] = {"硬核模式 (4 VS 4)", "禁用装备"};
		modes[GameMode::Boss] = {"Boss模式 (1 VS 1)", "选择守护者"};
		modes[GameMode::Clone] = {"克隆模式 (3 VS 3)", ""};
		modes[GameMode::Deathmatch] = {"死亡竞赛 (3 VS 3)", ""};
		modes[GameMode::RandomDeathmatch] = {"随机死亡竞赛 (3 VS 3)", ""};
	}
	else // English
	{
		modes[GameMode::OneVsOne] = {"1 VS 1", ""};
		modes[GameMode::Classic] = {"3 VS 3", "Classic Mode"};
		modes[GameMode::FourVsFour] = {"5 VS 5", ""};
		modes[GameMode::HardCore_4Vs4] = {"HardCore (4 VS 4)", "Disabled gear"};
		modes[GameMode::Boss] = {"Boss (1 VS 1)", "Choose Han or Roshi"};
		modes[GameMode::Clone] = {"Clone (3 VS 3)", ""};
		modes[GameMode::Deathmatch] = {"Deathmatch (3 VS 3)", ""};
		modes[GameMode::RandomDeathmatch] = {"Random Deathmatch (3 VS 3)", ""};
	}

	// Boss mode is playable; Deathmatch remains under development.
	modes[GameMode::Boss].isLocked = false;
	modes[GameMode::Deathmatch].isLocked = true;
	modes[GameMode::Deathmatch].useMask2 = true;

	// init mode handlers
	for (size_t i = 0; i < GameMode::__Internal_Max_Length; i++)
	{
		auto &data = modes.at(i);
		if (data.isLocked)
			data.description += " (In developtment)";
		// data.handler = s_ModeHandlers[i];
	}
}

bool GameModeLayer::pushMode(const GameModeData &data)
{
	return true;
}

void GameModeLayer::removeMode(const GameModeData &data)
{
}

void GameModeLayer::selectMode(GameMode mode)
{
	auto data = modes[(size_t)mode];
	string label = data.title;
	if (data.description.size() > 0)
	{
		label += " | ";
		label += data.description;
	}
	menuLabel->setString(label.c_str());

	if (setSelect(mode))
	{
		for (size_t i = 0; i < modes.size(); i++)
			modes.at(i).isLocked = true;
		CCLOG("Selected %s mode", data.title.c_str());

		s_GameMode = mode;
		bool enableCustomSelect = false;
		if (Cheats < kMaxCheats && (mode == GameMode::FourVsFour || mode == GameMode::HardCore_4Vs4))
		{
			enableCustomSelect = false;
		}
		else if (mode != GameMode::RandomDeathmatch && mode != GameMode::Clone)
		{
			enableCustomSelect = Cheats >= kMaxCheats;
		}

		// call lua global function StartMenu.enterSelectLayer
		auto pStack = get_luastack;
		auto state = pStack->getLuaState();
		lua_getglobal(state, UiFlowKeys::kEnterSelectLayer);
		pStack->pushInt(mode);
		pStack->pushBoolean(enableCustomSelect);
		pStack->executeFunction(2);

		auto handler = getGameModeHandler();
		handler->setOldCheats(Cheats);
		handler->init();
	}
}

bool GameModeLayer::setSelect(GameMode mode)
{
	auto &data = modes.at(mode);
	if (!data.isLocked && data.hasSelected)
		return true;

	for (size_t i = 0; i < modes.size(); i++)
		modes.at(i).hasSelected = false;
	data.hasSelected = true;
	return false;
}
