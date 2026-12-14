#include "StartMenu.h"
#include "CCLuaEngine.h"
#include <functional>
#include <cmath>

GameMode s_GameMode = GameMode::Classic;
std::array<std::unique_ptr<IGameModeHandler>, GameMode::__Internal_Max_Length> s_ModeHandlers = {
	std::make_unique<Mode1v1>(),
	std::make_unique<Mode3v3>(),
	std::make_unique<Mode4v4>(),
	std::make_unique<ModeHardCore>(),
	std::make_unique<ModeBoss>(),
	std::make_unique<ModeClone>(false),
	std::make_unique<ModeDeathmatch>(),
	std::make_unique<ModeRandomDeathmatch>(),
};
int Cheats = 0;
bool enableCustomSelect = false;

/*----------------------
init MenuButton ;
----------------------*/

bool MenuButton::init(const char *szImage)
{
	RETURN_FALSE_IF(!Sprite::init());

	initWithSpriteFrameName(szImage);
	setAnchorPoint(Vec2(0.5, 0));

	return true;
}

void MenuButton::onEnter()
{
	Sprite::onEnter();
	Director::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, 10, true);

#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID

	// JniMethodInfo minfo;

	// bool isHave = JniHelper::getStaticMethodInfo(minfo, "net/zakume/game/NarutoSenki", "showBanner", "()V");
	// if (isHave)
	// {
	// 	minfo.env->CallStaticVoidMethod(minfo.classID, minfo.methodID);
	// }

#endif
}

void MenuButton::onExit()
{
	Sprite::onExit();
	Director::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
}

CCRect MenuButton::getRect()
{
	CCSize size = getContentSize();
	return CCRect(0, 0, size.width, size.height);
}

bool MenuButton::containsTouchLocation(Touch *touch)
{
	return getRect().containsPoint(convertTouchToNodeSpace(touch));
}

void MenuButton::setBtnType(MenuButtonType type)
{
	_type = type;
}

MenuButtonType MenuButton::getBtnType()
{
	return _type;
}

bool MenuButton::ccTouchBegan(Touch *touch, Event *event)
{
	// touch area
	if (!containsTouchLocation(touch))
		return false;

	// click();

	prePosY = 0;

	return true;
}

void MenuButton::ccTouchMoved(Touch *touch, Event *event)
{
    // Main-menu buttons are fixed: dragging no longer rotates or scrolls them.
}

void MenuButton::ccTouchEnded(Touch *touch, Event *event)
{
    // Ignore a touch that began on this button but ended outside it.
    if (!containsTouchLocation(touch))
        return;

    // First tap selects the item; tapping the selected item again confirms it.
    if (_startMenu)
        _startMenu->onMenuButtonClicked(this);
}

void MenuButton::playSound()
{
	SimpleAudioEngine::sharedEngine()->stopAllEffects();

	switch (_type)
	{
	case MenuButtonType::Training:
		SimpleAudioEngine::sharedEngine()->playEffect(TRAINING_SOUND);
		break;
	case MenuButtonType::Custom:
		SimpleAudioEngine::sharedEngine()->playEffect(NETWORK_SOUND);
		break;
	case MenuButtonType::Credits:
		SimpleAudioEngine::sharedEngine()->playEffect(CREDITS_SOUND);
		break;
	case MenuButtonType::Exit:
		SimpleAudioEngine::sharedEngine()->playEffect(EXIT_SOUND);
		break;
	default:
		break;
	}
}

MenuButton *MenuButton::create(const char *szImage)
{
	auto mb = new MenuButton();
	if (mb && mb->init(szImage))
	{
		mb->autorelease();
		return mb;
	}
	else
	{
		delete mb;
		return nullptr;
	}
}

/*----------------------
init StartMenu layer;
----------------------*/

StartMenu::StartMenu()
{
	_selectedMenuButton = nullptr;
	optionsLayer = nullptr;
	optionsFadeLayer = nullptr;
	customHudLayer = nullptr;
	cameraPreviewLabel = nullptr;
	cameraSize = UserDefault::sharedUserDefault()->getIntegerForKey("cameraSize", 1);
	if (cameraSize < 1 || cameraSize > 3) cameraSize = 1;
	menuText = nullptr;
	hardCoreLayer = nullptr;
	notice_layer = nullptr;
	noticeLabel = nullptr;
	login_btn = nullptr;
}

bool StartMenu::init()
{
	RETURN_FALSE_IF(!Layer::init());

	addSprites("Menu.plist");
	addSprites("Result.plist");
	addSprites("NamePlate.plist");

	// Vec2 origin = Director::sharedDirector()->getVisibleOrigin();

	// Sprite* bgSprite = Sprite::create("red_bg.png");
	////pSprite->setPosition(Vec2(winSize.width/2 + origin.x, winSize.height/2 + origin.y));
	// FULL_SCREEN_SPRITE(bgSprite);
	// bgSprite->setAnchorPoint(Vec2(0,0));
	// bgSprite->setPosition(Vec2(0,0));
	// addChild(bgSprite, -5);

	// produce groud
	Sprite *gold_left = Sprite::createWithSpriteFrameName("gold_left.png");
	gold_left->setAnchorPoint(Vec2(0, 0));
	gold_left->setPosition(Vec2(0, 20));
	addChild(gold_left, 1);

	Sprite *gold_right = Sprite::createWithSpriteFrameName("gold_right.png");
	gold_right->setAnchorPoint(Vec2(0, 1));
	gold_right->setPosition(Vec2(winSize.width - gold_right->getContentSize().width - 20, winSize.height - 20));
	addChild(gold_right, 1);

	// produce the cloud
	Sprite *cloud_left = Sprite::createWithSpriteFrameName("cloud.png");
	cloud_left->setPosition(Vec2(0, 15));
	cloud_left->setFlipX(true);
	cloud_left->setFlipY(true);
	cloud_left->setAnchorPoint(Vec2(0, 0));
	addChild(cloud_left, 1);

	auto cmv1 = MoveBy::create(1, Vec2(-15, 0));
	auto cseq1 = RepeatForever::create(newSequence(cmv1, cmv1->reverse()));
	cloud_left->runAction(cseq1);

	Sprite *cloud_right = Sprite::createWithSpriteFrameName("cloud.png");
	cloud_right->setPosition(Vec2(winSize.width - cloud_right->getContentSize().width,
								  winSize.height - (cloud_right->getContentSize().height + 15)));
	cloud_right->setAnchorPoint(Vec2(0, 0));
	addChild(cloud_right, 1);

	auto cmv2 = MoveBy::create(1, Vec2(15, 0));
	auto cseq2 = RepeatForever::create(newSequence(cmv2, cmv2->reverse()));
	cloud_right->runAction(cseq2);

	// produce the menu_bar
	Sprite *menu_bar_b = Sprite::create("menu_bar2.png");
	menu_bar_b->setAnchorPoint(Vec2(0, 0));
	FULL_SCREEN_SPRITE(menu_bar_b);
	addChild(menu_bar_b, 2);

	Sprite *menu_bar_t = Sprite::create("menu_bar3.png");
	menu_bar_t->setAnchorPoint(Vec2(0, 0));
	menu_bar_t->setPosition(Vec2(0, winSize.height - menu_bar_t->getContentSize().height));
	FULL_SCREEN_SPRITE(menu_bar_t);
	addChild(menu_bar_t, 2);

	Sprite *startmenu_title = Sprite::createWithSpriteFrameName("startmenu_title.png");
	startmenu_title->setAnchorPoint(Vec2(0, 0));
	startmenu_title->setPosition(Vec2(2, winSize.height - startmenu_title->getContentSize().height - 2));
	addChild(startmenu_title, 3);

	// Main-menu layout is read from lua/config.lua (MAIN_MENU_LAYOUT).
    // Defaults keep the four items in a fixed vertical column if a config entry is absent.
    struct MainMenuItemLayout { float x; float y; float scale; };
    auto readMenuLayout = [](const char *name, float defaultX, float defaultY, float defaultScale) {
        MainMenuItemLayout result = { defaultX, defaultY, defaultScale };
        lua_State *L = LuaEngine::defaultEngine()->getLuaStack()->getLuaState();
        if (!L) return result;
        lua_getglobal(L, "MAIN_MENU_LAYOUT");
        if (lua_istable(L, -1))
        {
            lua_getfield(L, -1, name);
            if (lua_istable(L, -1))
            {
                lua_getfield(L, -1, "x");
                if (lua_isnumber(L, -1)) result.x = (float)lua_tonumber(L, -1);
                lua_pop(L, 1);
                lua_getfield(L, -1, "y");
                if (lua_isnumber(L, -1)) result.y = (float)lua_tonumber(L, -1);
                lua_pop(L, 1);
                lua_getfield(L, -1, "scale");
                if (lua_isnumber(L, -1)) result.scale = (float)lua_tonumber(L, -1);
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        return result;
    };
    auto createFixedMenuButton = [&](const char *frame, MenuButtonType type, const char *configName,
                                     float defaultX, float defaultY, float defaultScale) {
        auto button = MenuButton::create(frame);
        button->setDelegate(this);
        button->setBtnType(type);
        const MainMenuItemLayout layout = readMenuLayout(configName, defaultX, defaultY, defaultScale);
        button->_baseScale = layout.scale;
        button->setScale(layout.scale);
        button->setPosition(Vec2(layout.x, layout.y));
        button->_isTop = true;
        button->_isBottom = false;
        button->setVisible(true);
        _menuArray.push_back(button);
        addChild(button, 2);
        return button;
    };

    // Order and positions: Training, Network, Credit, Exit.
    createFixedMenuButton("menu02.png", MenuButtonType::Training, "training", 105, 245, 0.5f);
    createFixedMenuButton("menu01.png", MenuButtonType::Custom, "network", 105, 185, 0.5f);
    createFixedMenuButton("menu04.png", MenuButtonType::Credits, "credits", 105, 125, 0.5f);
    createFixedMenuButton("menu03.png", MenuButtonType::Exit, "exit", 105, 65, 0.5f);

	menuText = Sprite::createWithSpriteFrameName("menu02_text.png");
	menuText->setAnchorPoint(Vec2(0, 0));
	menuText->setPosition(Vec2(10, 2));
	addChild(menuText, 5);

	auto versionLabel = CCLabelBMFont::create(VERSION_CODE, Fonts::Default);
	versionLabel->setScale(0.3f);
	versionLabel->setPosition(winSize.width - 25, 10);
	addChild(versionLabel, 5);

	Sprite *avator = Sprite::createWithSpriteFrameName("avator1.png");
	avator->setAnchorPoint(Vec2(0, 0));
	avator->setOpacity(0);
	avator->setPosition(Vec2(winSize.width - avator->getContentSize().width, 19));
	addChild(avator, 1);

	Vector<SpriteFrame *> frames;
	Vector<FiniteTimeAction *> list;
	int i = 0;
	while (++i < 5)
	{
		auto frame = getSpriteFrame("avator{}.png", i);
		frames.pushBack(frame);
		auto tempAnimation = Animation::createWithSpriteFrames(frames, 0.1f);
		auto tempAction = Animate::create(tempAnimation);
		list.pushBack(tempAction);
		auto fadeIn = FadeIn::create(0.8f);
		auto delay = DelayTime::create(1.0f);
		auto fadeOut = FadeOut::create(0.5f);
		list.pushBack(fadeIn);
		list.pushBack(delay);
		list.pushBack(fadeOut);
	}

	avator->runAction(RepeatForever::create(Sequence::create(list)));
	MenuItem *news_btn = MenuItemSprite::create(Sprite::createWithSpriteFrameName("news_btn.png"), nullptr, this, menu_selector(StartMenu::onNewsBtn));
	Menu *menu = Menu::create(news_btn, nullptr);
	news_btn->setAnchorPoint(Vec2(0, 0.5f));
	menu->setPosition(15, winSize.height - 50);
	addChild(menu, 5);

	setNotice();

	login_btn = MenuItemSprite::create(Sprite::createWithSpriteFrameName("login_btn.png"), nullptr, this, menu_selector(StartMenu::onLoginBtn));
	Menu *menu2 = Menu::create(login_btn, nullptr);
	login_btn->setAnchorPoint(Vec2(1, 0.5f));
	menu2->setPosition(winSize.width - 15, winSize.height - 50);
	addChild(menu2, 5);

	scheduleUpdate();

	return true;
}

void StartMenu::onEnter()
{
	Layer::onEnter();
	// SimpleAudioEngine::sharedEngine()->end();
	SimpleAudioEngine::sharedEngine()->stopBackgroundMusic(true);

	if (UserDefault::sharedUserDefault()->getBoolForKey("isBGM"))
	{
		SimpleAudioEngine::sharedEngine()->playBackgroundMusic(MENU_MUSIC, true);
	}
}

void StartMenu::onExit()
{
	Layer::onExit();
	// Keep audio engine alive across scene transitions (e.g. Credits),
	// otherwise newly started BGM can be cut off when StartMenu exits.
}

void StartMenu::onLoginBtn(Ref *sender)
{
	auto tip = CCTips::create("ServerMainten");
	addChild(tip, 5000);
	return;
}

void StartMenu::update(float dt)
{
	if(!noticeLabel){
		return;
	}

	float currentX = noticeLabel->getPositionX();
	//float contentX = getContentSize().width;
	float lableX = noticeLabel->getContentSize().width;


	if(noticeLabel->getPositionX()>=-lableX){
		noticeLabel->setPositionX(noticeLabel->getPositionX()-0.6f);
	}	
	else{
		noticeLabel->setPositionX(190);
	}
}

void StartMenu::setNotice()
{
	if (!notice_layer)
	{
		notice_layer = Layer::create();
		Sprite *notice_bg = Sprite::createWithSpriteFrameName("notice_bg.png");
		notice_bg->setAnchorPoint(Vec2(0, 0));
		notice_bg->setPosition(Vec2(15, 228));
		notice_layer->addChild(notice_bg);

		ClippingNode *clipper = ClippingNode::create();
		Node *stencil = Sprite::createWithSpriteFrameName("notice_mask.png");
		stencil->setAnchorPoint(Vec2(0, 0));
		clipper->setStencil(stencil);

		auto strings = CCDictionary::createWithContentsOfFile("Config/strings.xml");
		auto reply = ((CCString *)strings->objectForKey("Notice"))->m_sString.c_str();

		noticeLabel = CCLabelTTF::create(reply, FONT_NAME, 12);
		noticeLabel->setAnchorPoint(Vec2(0, 0));
		clipper->addChild(noticeLabel);
		clipper->setPosition(Vec2(35, 228));

		notice_layer->addChild(clipper);

		addChild(notice_layer);
	}
}

void StartMenu::onNewsBtn(Ref *sender)
{
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID

	// JniMethodInfo minfo;

	// bool isHave = JniHelper::getStaticMethodInfo(minfo, "net/zakume/game/NarutoSenki", "getInstance", "()Lnet/zakume/game/NarutoSenki;");
	// jobject jobj;
	// if (isHave)
	// {
	// 	jobj = minfo.env->CallStaticObjectMethod(minfo.classID, minfo.methodID);

	// 	isHave = JniHelper::getMethodInfo(minfo, "net/zakume/game/NarutoSenki", "openWebview", "()V");
	// 	if (isHave)
	// 	{
	// 		minfo.env->CallVoidMethod(jobj, minfo.methodID);
	// 	}
	// }

#endif
}

void StartMenu::onHardCoreOn(Ref *sender)
{
	SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/confirm.ogg");
	if (hardCoreLayer)
	{
		hardCoreLayer->removeAllChildren();
		hardCoreLayer->removeFromParent();
		hardCoreLayer = nullptr;
	}
}

void StartMenu::onHardCoreOff(Ref *sender)
{
	SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/cancel.ogg");
	if (hardCoreLayer)
	{
		hardCoreLayer->removeAllChildren();
		hardCoreLayer->removeFromParent();
		hardCoreLayer = nullptr;
	}
}

void StartMenu::onHardLayerCallBack()
{
	if (UserDefault::sharedUserDefault()->getBoolForKey("isHardCore") == false)
	{
		if (!hardCoreLayer)
		{
			hardCoreLayer = Layer::create();

			Sprite *confirm_bg = Sprite::createWithSpriteFrameName("confirm_bg.png");
			confirm_bg->setPosition(Vec2(winSize.width / 2, winSize.height / 2));

			Sprite *hardcore_title = Sprite::createWithSpriteFrameName("hardcore_title.png");
			hardcore_title->setPosition(Vec2(winSize.width / 2, winSize.height / 2 + 38));

			Sprite *hardcore_text = Sprite::createWithSpriteFrameName("hardcore_text.png");
			hardcore_text->setPosition(Vec2(winSize.width / 2, winSize.height / 2 + 8));

			MenuItem *yes_btn = MenuItemSprite::create(Sprite::createWithSpriteFrameName("yes_btn1.png"), Sprite::createWithSpriteFrameName("yes_btn2.png"), this, menu_selector(StartMenu::onHardCoreOn));
			MenuItem *no_btn = MenuItemSprite::create(Sprite::createWithSpriteFrameName("no_btn1.png"), Sprite::createWithSpriteFrameName("no_btn2.png"), this, menu_selector(StartMenu::onHardCoreOff));

			Menu *confirm_menu = Menu::create(yes_btn, no_btn, nullptr);
			confirm_menu->alignItemsHorizontallyWithPadding(24);
			confirm_menu->setPosition(Vec2(winSize.width / 2, winSize.height / 2 - 30));

			hardCoreLayer->addChild(confirm_bg, 600);
			hardCoreLayer->addChild(confirm_menu, 650);
			hardCoreLayer->addChild(hardcore_title, 650);
			hardCoreLayer->addChild(hardcore_text, 650);
			addChild(hardCoreLayer, 700);
		}
	}
}

void StartMenu::onMenuButtonClicked(MenuButton *button)
{
    if (!button)
        return;

    // Every one of the four menu items gets the same short enlarge-then-return effect.
    button->stopActionByTag(7101);
    const float normalScale = button->_baseScale;
    auto pulse = Sequence::create(
        ScaleTo::create(0.09f, normalScale * 1.16f),
        ScaleTo::create(0.13f, normalScale),
        nullptr);
    pulse->setTag(7101);
    button->runAction(pulse);

    // First click only changes the current selection.
    if (_selectedMenuButton != button)
    {
        _selectedMenuButton = button;
        button->playSound();
        return;
    }

    // Second click on the already selected item confirms the choice.
    SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/confirm.ogg");
    switch (button->getBtnType())
    {
    case MenuButtonType::Training:
        onTrainingCallBack();
        break;
    case MenuButtonType::Credits:
        onCreditsCallBack();
        break;
    case MenuButtonType::Exit:
        onExitCallBack();
        break;
    case MenuButtonType::Custom:
        openOptionsLayer();
        break;
    case MenuButtonType::HardCore:
        menuText->setDisplayFrame(getSpriteFrame("menu05_text.png"));
        onHardLayerCallBack();
        break;
    }
}


// Lightweight HUD preview/editor used from the Network options panel.
class CustomHudEditor : public Layer
{
public:
    std::function<void(bool)> onClose;
    bool gearMode = false;
    float skillScale = 1.0f;
    float gearScale = 1.0f;
    CCLabelTTF *scaleLabel = nullptr;
    vector<Sprite *> previewNodes;

    bool init()
    {
        if (!Layer::init()) return false;
        addSprites("UI.plist");
        auto shade = LayerColor::create(ccc4(0, 0, 0, 220), winSize.width, winSize.height);
        addChild(shade, 0);
        auto title = CCLabelTTF::create("CUSTOM HUDR", FONT_NAME, 26);
        title->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.90f));
        addChild(title, 2);
        auto subtitle = CCLabelTTF::create("NARUTO SKILL / GEAR PREVIEW", FONT_NAME, 14);
        subtitle->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.83f));
        addChild(subtitle, 2);

        // Representative Naruto skill buttons and gear controls in the preview.
        const char *skillFrames[] = {"Naruto_skill1.png", "Naruto_skill2.png", "Naruto_skill3.png", "Naruto_skill4.png", "Naruto_skill5.png"};
        for (int i = 0; i < 5; ++i)
        {
            auto sprite = Sprite::createWithSpriteFrameName(skillFrames[i]);
            if (!sprite) sprite = Sprite::createWithSpriteFrameName("item1.png");
            if (sprite)
            {
                sprite->setPosition(Vec2(winSize.width * 0.62f + i * (winSize.width * 0.065f), winSize.height * 0.28f));
                addChild(sprite, 2);
                previewNodes.push_back(sprite);
            }
        }
        for (int i = 0; i < 3; ++i)
        {
            auto sprite = Sprite::createWithSpriteFrameName("gearbg.png");
            if (sprite)
            {
                sprite->setPosition(Vec2(winSize.width * 0.25f + i * (winSize.width * 0.09f), winSize.height * 0.28f));
                addChild(sprite, 2);
                previewNodes.push_back(sprite);
            }
        }

        auto skillLabel = CCLabelTTF::create("SKILL", FONT_NAME, 18);
        auto skillItem = CCMenuItemLabel::create(skillLabel, this, menu_selector(CustomHudEditor::onSkillMode));
        auto gearLabel = CCLabelTTF::create("GEAR", FONT_NAME, 18);
        auto gearItem = CCMenuItemLabel::create(gearLabel, this, menu_selector(CustomHudEditor::onGearMode));
        auto modeMenu = Menu::create(skillItem, gearItem, nullptr);
        modeMenu->alignItemsHorizontallyWithPadding(35.0f);
        modeMenu->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.68f));
        addChild(modeMenu, 4);

        auto minusLabel = CCLabelTTF::create("-", FONT_NAME, 34);
        auto minusItem = CCMenuItemLabel::create(minusLabel, this, menu_selector(CustomHudEditor::onMinus));
        auto plusLabel = CCLabelTTF::create("+", FONT_NAME, 34);
        auto plusItem = CCMenuItemLabel::create(plusLabel, this, menu_selector(CustomHudEditor::onPlus));
        scaleLabel = CCLabelTTF::create("Skill 100%", FONT_NAME, 18);
        auto valueItem = CCMenuItemLabel::create(scaleLabel);
        auto scaleMenu = Menu::create(minusItem, valueItem, plusItem, nullptr);
        scaleMenu->alignItemsHorizontallyWithPadding(30.0f);
        scaleMenu->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.55f));
        addChild(scaleMenu, 4);

        auto save = CCMenuItemLabel::create(CCLabelTTF::create("SAVE", FONT_NAME, 20), this, menu_selector(CustomHudEditor::onSave));
        auto reset = CCMenuItemLabel::create(CCLabelTTF::create("RESET HUD", FONT_NAME, 20), this, menu_selector(CustomHudEditor::onReset));
        auto cancel = CCMenuItemLabel::create(CCLabelTTF::create("CANCEL", FONT_NAME, 20), this, menu_selector(CustomHudEditor::onCancel));
        auto bottom = Menu::create(save, reset, cancel, nullptr);
        bottom->alignItemsHorizontallyWithPadding(30.0f);
        bottom->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.12f));
        addChild(bottom, 4);

        skillScale = UserDefault::sharedUserDefault()->getFloatForKey("hudSkillScale", 1.0f);
        gearScale = UserDefault::sharedUserDefault()->getFloatForKey("hudGearScale", 1.0f);
        skillScale = MIN(10.0f, MAX(0.1f, skillScale));
        gearScale = MIN(10.0f, MAX(0.1f, gearScale));
        updatePreview();
        return true;
    }

    void onSkillMode(Ref *) { gearMode = false; updatePreview(); }
    void onGearMode(Ref *) { gearMode = true; updatePreview(); }
    void onMinus(Ref *) { changeScale(-0.1f); }
    void onPlus(Ref *) { changeScale(0.1f); }
    void onSave(Ref *) { if (onClose) onClose(true); }
    void onCancel(Ref *) { if (onClose) onClose(false); }
    void onReset(Ref *)
    {
        skillScale = 1.0f;
        gearScale = 1.0f;
        updatePreview();
        UserDefault::sharedUserDefault()->setFloatForKey("hudSkillScale", skillScale);
        UserDefault::sharedUserDefault()->setFloatForKey("hudGearScale", gearScale);
        UserDefault::sharedUserDefault()->flush();
    }

    void changeScale(float delta)
    {
        float &scale = gearMode ? gearScale : skillScale;
        scale = MIN(10.0f, MAX(0.1f, scale + delta)); // range 10% to 1000%
        updatePreview();
    }

    void updatePreview()
    {
        if (scaleLabel) scaleLabel->setString(format("{} {}%", gearMode ? "Gear" : "Skill", (int)roundf((gearMode ? gearScale : skillScale) * 100.0f)).c_str());
        for (size_t i = 0; i < previewNodes.size(); ++i)
        {
            const bool isGear = i >= 5;
            previewNodes[i]->setScale(isGear ? gearScale : skillScale);
        }
    }

    CREATE_FUNC(CustomHudEditor);
};

// Network opens the Options page without replacing the main-menu scene.
void StartMenu::openOptionsLayer()
{
    if (optionsLayer || optionsFadeLayer) return;
    optionsFadeLayer = LayerColor::create(ccc4(0, 0, 0, 0), winSize.width, winSize.height);
    optionsFadeLayer->setPosition(ccp(0, 0));
    addChild(optionsFadeLayer, 900);
    optionsFadeLayer->runAction(Sequence::create(
        CCFadeTo::create(0.22f, 235),
        CallFunc::create(std::bind(&StartMenu::showOptionsLayer, this)), nullptr));
}

void StartMenu::showOptionsLayer()
{
    if (optionsLayer) return;
    optionsLayer = Layer::create();

    // Reuse the existing Menu.plist confirmation panel resource.
    Sprite *panel = Sprite::createWithSpriteFrameName("confirm_bg.png");
    if (panel)
    {
        panel->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.5f));
        panel->setScaleX(winSize.width / panel->getContentSize().width * 0.94f);
        panel->setScaleY(winSize.height / panel->getContentSize().height * 0.90f);
        optionsLayer->addChild(panel, 0);
    }

    auto title = CCLabelTTF::create("OPTIONS", FONT_NAME, 27);
    title->setPosition(Vec2(winSize.width * 0.5f, winSize.height * 0.91f));
    optionsLayer->addChild(title, 2);

    auto cameraButtonLabel = CCLabelTTF::create("CAMERA SIZE", FONT_NAME, 18);
    auto cameraButton = CCMenuItemLabel::create(cameraButtonLabel, this, menu_selector(StartMenu::onCameraSetting));
    cameraButton->setPosition(Vec2(winSize.width * 0.25f, winSize.height * 0.78f));
    auto cameraMenu = Menu::create(cameraButton, nullptr);
    cameraMenu->setPosition(ccp(0, 0));
    optionsLayer->addChild(cameraMenu, 5);

    auto customHudLabel = CCLabelTTF::create("CUSTOM HUDR", FONT_NAME, 18);
    auto customHudItem = CCMenuItemLabel::create(customHudLabel, this, menu_selector(StartMenu::onOpenCustomHud));
    customHudItem->setPosition(Vec2(winSize.width * 0.25f, winSize.height * 0.68f));
    auto customHudMenu = Menu::create(customHudItem, nullptr);
    customHudMenu->setPosition(Vec2::ZERO);
    optionsLayer->addChild(customHudMenu, 5);

    auto previewTitle = CCLabelTTF::create("PREVIEW SETTING", FONT_NAME, 28);
    previewTitle->setPosition(Vec2(winSize.width * 0.70f, winSize.height * 0.55f));
    optionsLayer->addChild(previewTitle, 3);

    cameraPreviewLabel = CCLabelTTF::create("", FONT_NAME, 24);
    cameraPreviewLabel->setPosition(Vec2(winSize.width * 0.70f, winSize.height * 0.15f));
    optionsLayer->addChild(cameraPreviewLabel, 3);

    auto startLabel = CCLabelTTF::create("START", FONT_NAME, 20);
    auto startItem = CCMenuItemLabel::create(startLabel, this, menu_selector(StartMenu::onOptionsStart));
    auto returnLabel = CCLabelTTF::create("RETURN", FONT_NAME, 20);
    auto returnItem = CCMenuItemLabel::create(returnLabel, this, menu_selector(StartMenu::onOptionsReturn));
    auto bottomMenu = Menu::create(startItem, returnItem, nullptr);
    bottomMenu->alignItemsHorizontallyWithPadding(55.0f);
    bottomMenu->setPosition(Vec2(winSize.width * 0.70f, winSize.height * 0.07f));
    optionsLayer->addChild(bottomMenu, 5);

    addChild(optionsLayer, 901);
    updateCameraPreview();

    if (optionsFadeLayer)
    {
        auto fade = optionsFadeLayer;
        fade->runAction(Sequence::create(CCFadeTo::create(0.18f, 0), CallFunc::create([this, fade]() {
            if (fade && fade->getParent()) fade->removeFromParent();
            if (optionsFadeLayer == fade) optionsFadeLayer = nullptr;
        }), nullptr));
    }
}

void StartMenu::updateCameraPreview()
{
    if (cameraPreviewLabel)
    {
        const char *sizeLabel = cameraSize == 1 ? "Preview 1" : (cameraSize == 2 ? "Preview 2" : "Preview 3");
        cameraPreviewLabel->setString(sizeLabel);
    }
}

void StartMenu::onCameraSetting(Ref *sender)
{
    cameraSize = (cameraSize % 3) + 1;
    updateCameraPreview();
    SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/select.ogg");
}

void StartMenu::onOpenCustomHud(Ref *sender)
{
	openCustomHudEditor();
}

void StartMenu::openCustomHudEditor()
{
    if (customHudLayer || !optionsLayer) return;
    auto editor = CustomHudEditor::create();
    if (!editor) return;
    customHudLayer = editor;
    editor->onClose = [this](bool saveChanges) { closeCustomHudEditor(saveChanges); };
    addChild(customHudLayer, 950);
}

void StartMenu::closeCustomHudEditor(bool saveChanges)
{
    if (!customHudLayer) return;
    auto editor = static_cast<CustomHudEditor *>(customHudLayer);
    if (saveChanges)
    {
        UserDefault::sharedUserDefault()->setFloatForKey("hudSkillScale", editor->skillScale);
        UserDefault::sharedUserDefault()->setFloatForKey("hudGearScale", editor->gearScale);
        UserDefault::sharedUserDefault()->flush();
    }
    customHudLayer->removeFromParent();
    customHudLayer = nullptr;
}

void StartMenu::onOptionsStart(Ref *sender)
{
    UserDefault::sharedUserDefault()->setIntegerForKey("cameraSize", cameraSize);
    UserDefault::sharedUserDefault()->flush();
    SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/confirm.ogg");
    if (optionsLayer) { optionsLayer->removeFromParent(); optionsLayer = nullptr; }
    cameraPreviewLabel = nullptr;
    if (optionsFadeLayer) { optionsFadeLayer->removeFromParent(); optionsFadeLayer = nullptr; }
}

void StartMenu::onOptionsReturn(Ref *sender)
{
    SimpleAudioEngine::sharedEngine()->playEffect("Audio/Menu/cancel.ogg");
    if (optionsLayer) { optionsLayer->removeFromParent(); optionsLayer = nullptr; }
    cameraPreviewLabel = nullptr;
    if (optionsFadeLayer) { optionsFadeLayer->removeFromParent(); optionsFadeLayer = nullptr; }
}

void StartMenu::onTrainingCallBack()
{
	// Enter game mode scene
	auto modeScene = Scene::create();
	auto gameModeLayer = GameModeLayer::create();
	modeScene->addChild(gameModeLayer);

	Director::sharedDirector()->replaceScene(TransitionFade::create(1.25f, modeScene));
}

void StartMenu::onCreditsCallBack()
{
	SimpleAudioEngine::sharedEngine()->stopBackgroundMusic();
	Scene *creditsScene = Scene::create();
	CreditsLayer *creditsLayer = CreditsLayer::create();
	creditsScene->addChild(creditsLayer);
	Director::sharedDirector()->replaceScene(TransitionFade::create(1.25f, creditsScene));
}


void StartMenu::keyBackClicked()
{
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID

	// JniMethodInfo minfo;
	// bool isHave = JniHelper::getStaticMethodInfo(minfo, "net/zakume/game/DialogUtils", "showTipDialog", "(Ljava/lang/String;Ljava/lang/String;)V");

	// if (isHave)
	// {
	// 	jstring jTitle = minfo.env->NewStringUTF("Exit Game");
	// 	jstring jMsg = minfo.env->NewStringUTF("Do you really want to exit?");
	// 	minfo.env->CallStaticVoidMethod(minfo.classID, minfo.methodID, jTitle, jMsg);
	// 	minfo.env->DeleteLocalRef(jTitle);
	// 	minfo.env->DeleteLocalRef(jMsg);
	// }
#else
	Director::sharedDirector()->end();
	exit(0);
#endif
}

void StartMenu::setCheats(int cheats)
{
	Cheats = cheats;
}

void StartMenu::onExitCallBack()
{
	keyBackClicked();
}
