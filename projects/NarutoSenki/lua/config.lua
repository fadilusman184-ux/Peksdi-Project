--
-- Config
--

-- design resoluation configuration
CONFIG_SCREEN_WIDTH     = 570
CONFIG_SCREEN_HEIGHT    = 320
CONFIG_SCREEN_AUTOSCALE = 'FIXED_HEIGHT'

-- Dedicated background for StartMenu only.
-- image: asset path relative to the game's Resources directory.
-- scale: uniform size multiplier after the normal full-screen fit (1.0 = normal).
MENU_BACKGROUND = {
    image = 'menu_bg.png',
    scale = 1.0,
}

-- Dedicated background for GameModeLayer only.
-- image: asset path relative to the game's Resources directory.
-- scale: uniform size multiplier on top of the normal full-screen fit (1.0 = normal).
GAME_MODE_BACKGROUND = {
    image = 'mode_bg.png',
    scale = 1.0,
}

-- Dedicated background for CreditsLayer only.
-- image: asset path relative to the game's Resources directory.
-- scale: uniform size multiplier on top of the normal full-screen fit (1.0 = normal).
CREDIT_BACKGROUND = {
    image = 'credit_bg.png',
    scale = 1.0,
}

-- Game Mode image layout (editable without changing C++).
-- Coordinates use the design resolution 570x320; origin is bottom-left.
-- Change x/y to move each image. One 'scale' value resizes width and height together (X and Y).
-- scale = 1.0 normal, 1.5 larger, 0.5 smaller. The same scale is applied to X and Y.
-- Array order: 1 VS 1, Classic, 5 VS 5, Hardcore, Boss, Clone, Deathmatch, Random Deathmatch.
MODE_IMAGE_LAYOUT = {
    { image = 'GameMode/1.png', x = 105, y = 252.5, scale = 1.0 }, -- 1 VS 1
    { image = 'GameMode/2.png', x = 105, y = 190.0, scale = 1.0 }, -- Classic
    { image = 'GameMode/3.png', x = 105, y = 127.5, scale = 1.0 }, -- 5 VS 5
    { image = 'GameMode/4.png', x = 200, y = 190.0, scale = 1.0 }, -- Hardcore
    { image = 'GameMode/5.png', x = 285, y = 190.0, scale = 1.0 }, -- Boss
    { image = 'GameMode/6.png', x = 370, y = 190.0, scale = 1.0 }, -- Clone
    { image = 'GameMode/7.png', x = 465, y = 237.0, scale = 1.0 }, -- Deathmatch
    { image = 'GameMode/8.png', x = 465, y = 143.0, scale = 1.0}, -- Random Deathmatch
}



-- Main menu layout (design resolution 570x320, origin bottom-left).
-- Change x/y to move each button; scale resizes the existing sprite uniformly.
-- All four buttons stay visible and are clickable; no scroll animation is used.
MAIN_MENU_LAYOUT = {
    training = { x = 105, y = 245, scale = 0.5 },
    network  = { x = 105, y = 185, scale = 0.5 },
    credits  = { x = 105, y = 125, scale = 0.5 },
    exit     = { x = 105, y = 65,  scale = 0.5 },
}

require 'framework.init'

-- if DEBUG == 0 then
log = function(...) print(string.format(...)) end

-- for CCLuaEngine traceback
function __G__TRACKBACK__(msg)
    print('----------------------------------------')
    print('LUA ERROR: ' .. tostring(msg) .. '\n')
    print(debug.traceback())
    print('----------------------------------------')
end

ns = {}

-- Load utils
require 'utils.hook'
require 'utils.event'
require 'utils.utils'
require 'utils.save'
require 'utils.math'

require 'core.init'

-- UI Module
require 'ui.init'

-- Character Module
require 'class.basic'
