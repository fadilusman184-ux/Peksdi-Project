#pragma once
#include "GameMode/IGameModeHandler.hpp"

class ModeHardCore : public IGameModeHandler
{
public:
	void init()
	{
		CCLOG("Enter HardCore mode.");

		// Training keeps the original Hardcore mode identity and map-select flow,
		// but uses the same compact duel setup as 1 VS 1.
		Cheats = 7;
		gd.enableGear = false;
		gd.isHardCore = true;
		gd.isTrainingMode = true;
		gd.use4v4SpawnLayout = false;
		gd.use5v5SpawnLayout = false;

		// Map 1 is the safe default compact arena. SelectLayer can override it
		// with the map chosen by the player before GameLayer is created.
		setMap(1);
		setTower(false, false);
		setFlog(false, false);
		setHero(false);
	}

	void onInitHeros()
	{
		initHeros(1, 1);
	}

	void onGameStart()
	{
	}

	void onGameOver()
	{
	}

	void onCharacterInit(CharacterBase *c)
	{
	}

	void onCharacterDead(CharacterBase *c)
	{
	}

	void onCharacterReborn(CharacterBase *c)
	{
	}
};
