#pragma once
#include "SelectLayer.h"
#include "CreditsLayer.h"
#include "UI/GameModeLayer.h"
#include "MyUtils/KTools.h"
#include "MyUtils/CCStrokeLabel.h"
#include "MyUtils/CCScrewLayer.h"

// declare menuButton
enum class MenuButtonType
{
	Custom,
	Training,
	Exit,
	Credits,
	HardCore
};

class StartMenu;

class MenuButton : public Sprite, public CCTouchDelegate
{
public:
	bool _isTop;
	bool _isBottom;
	float prePosY;
	float _baseScale;
	MenuButtonType _type;
	PROP(StartMenu *, _startMenu, Delegate);

	bool init(const char *szImage);
	CCRect getRect();
	void setBtnType(MenuButtonType type);
	MenuButtonType getBtnType();
	void playSound();

	static MenuButton *create(const char *szImage);

protected:
	void onEnter();
	void onExit();
	bool ccTouchBegan(Touch *touch, Event *event);
	void ccTouchMoved(Touch *touch, Event *event);
	void ccTouchEnded(Touch *touch, Event *event);

	inline bool containsTouchLocation(Touch *touch);
};

class StartMenu : public Layer
{
public:
	StartMenu();

	bool init();

	void onTrainingCallBack();
	void onMenuButtonClicked(MenuButton *button);
	void openOptionsLayer();
	void showOptionsLayer();
	void updateCameraPreview();
	void onCameraSetting(Ref *sender);
	void onOptionsStart(Ref *sender);
	void onOptionsReturn(Ref *sender);
	void onOpenCustomHud(Ref *sender);
	void openCustomHudEditor();
	void closeCustomHudEditor(bool saveChanges);
	void onHardCoreOn(Ref *sender);
	void onHardCoreOff(Ref *sender);
	void onHardLayerCallBack();

	void enterCustomMode();
	void enterTrainingMode();
	void enterSelectLayer();

	void onCreditsCallBack();
	void onExitCallBack();

	void onNewsBtn(Ref *sender);
	void onLoginBtn(Ref *sender);

	Sprite *menuText;

	Layer *hardCoreLayer;


	MenuItem *login_btn;
	void setNotice();

	Layer *notice_layer;
	void update(float dt);
	CCLabelTTF *noticeLabel;

	void keyBackClicked();

	void setCheats(int cheats);


	CREATE_FUNC(StartMenu);

private:
	void onEnter();
	void onExit();

	vector<MenuButton *> _menuArray;
	MenuButton *_selectedMenuButton;
	Layer *optionsLayer;
	LayerColor *optionsFadeLayer;
	Layer *customHudLayer;
	CCLabelTTF *cameraPreviewLabel;
	int cameraSize;
};
