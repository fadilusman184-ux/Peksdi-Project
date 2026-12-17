#pragma once
#include "GameMode/IGameModeHandler.hpp"

// Mushou (Musou / Survival) mode:
// one level-6 player survives against recurring lane-minion waves.
// There are no allied or enemy hero COMs and the player has no rebirth.
class ModeRandomDeathmatch : public IGameModeHandler
{
public:
	void init()
	{
		CCLOG("Enter Mushou Mode (Survival).");

		gd.isHardCore = true;

		// Keep the normal map selection and full-length map.
		// Towers are disabled; lane minions from both sides remain enabled.
		setTower(false, false);
		setFlog(true, true, 5.0f);
		setHero(false);
	}

	void onInitHeros()
	{
		// Exactly one selectable player character; no COMs or enemy heroes.
		initHeros(1, 0);
	}

	void onGameStart() {}
	void onGameOver() {}
	void onCharacterInit(CharacterBase *c) {}

	void onCharacterDead(CharacterBase *c)
	{
		if (!c || !c->isPlayer())
			return;

		auto layer = getGameLayer();
		if (layer && !layer->_isGameOver)
			layer->onGameOver(false);
	}

	void onCharacterReborn(CharacterBase *c) {}
};
