#pragma once
#include "GameMode/IGameModeHandler.hpp"

// Training is a one-on-one practice arena. The opposing COM is configured
// as a stationary target; CharacterBase returns it to its spawn after knockback.
class ModeTraining : public IGameModeHandler
{
public:
    void init()
    {
        CCLOG("Enter Training mode.");
        gd.isHardCore = true;
        setMap(1); // Default only; Map Select can replace this choice.
        setTower(false, false);
        setFlog(false, false);
        setHero(false);
    }

    void onInitHeros()
    {
        initHeros(1, 1, nullptr, kDefaultGroup, nullptr, nullptr, nullptr,
            selectLayer ? selectLayer->_enemySelect : nullptr);
    }

    void onGameStart() {}
    void onGameOver() {}
    void onCharacterInit(CharacterBase *c) {}
    void onCharacterDead(CharacterBase *c) {}
    void onCharacterReborn(CharacterBase *c) {}
};
