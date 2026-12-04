#pragma once
#include "GameMode/IGameModeHandler.hpp"

class Mode4v4 : public IGameModeHandler
{
public:
	void init()
	{
		CCLOG("Enter 5 VS 5 mode.");

		Cheats = 7;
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
