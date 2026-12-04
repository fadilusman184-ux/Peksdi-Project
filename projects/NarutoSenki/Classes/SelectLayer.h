#pragma once
#include "LoadLayer.h"

class SelectLayer : public Layer
{
public:
	~SelectLayer();

	const char *_selectHero = nullptr;
	const char *_playerSelect = nullptr;
	const char *_enemySelect = nullptr;
	const char *_com1Select = nullptr;
	const char *_com2Select = nullptr;
	const char *_com3Select = nullptr;
	const char *_com4Select = nullptr;
	CCArray *_selectList = nullptr;

	void setSelectHero(const char *var) { _playerSelect = var; }
	void setEnemySelect(const char *var) { _enemySelect = var; }
	void setCom1Select(const char *var) { _com1Select = var; }
	void setCom2Select(const char *var) { _com2Select = var; }
	void setCom3Select(const char *var) { _com3Select = var; }
	void setCom4Select(const char *var) { _com4Select = var; }
	void setSelectList(CCArray *var) { _selectList = var; }

	void onGameStart();
	void setSelectedMap(int mapId);
	void setPlayerSelected(const char *charName) {}

	CREATE_FUNC(SelectLayer);

private:
	void onExitTransitionDidStart();
	void onEnterTransitionDidFinish();
	void keyBackClicked();

	bool isStart = false;
};
