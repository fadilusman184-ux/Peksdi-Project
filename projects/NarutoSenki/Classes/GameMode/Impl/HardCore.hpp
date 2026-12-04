#pragma once
#include "GameMode/IGameModeHandler.hpp"

class ModeHardCore : public IGameModeHandler
{
public:
	void init()
	{
		CCLOG("Enter HardCore mode.");

		Cheats = 7; // Use 5 vs 5 map position
		gd.enableGear = false;
		gd.isHardCore = true;
		gd.use5v5SpawnLayout = true;
	}

	void onInitHeros()
	{
		initHeros(5, 5);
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
