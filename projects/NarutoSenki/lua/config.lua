--
-- Config
--

-- design resoluation configuration
CONFIG_SCREEN_WIDTH     = 570
CONFIG_SCREEN_HEIGHT    = 320
CONFIG_SCREEN_AUTOSCALE = 'FIXED_HEIGHT'

-- Game Mode image layout (editable without changing C++).
-- Coordinates use the design resolution 570x320; origin is bottom-left.
-- Change x/y to move each image, and scaleX/scaleY to resize it.
-- Array order: 1 VS 1, Classic, 5 VS 5, Hardcore, Boss, Clone, Deathmatch, Random Deathmatch.
MODE_IMAGE_LAYOUT = {
    { x = 105, y = 252.5, scaleX = 1.0, scaleY = 1.0 }, -- 1.png
    { x = 105, y = 190.0, scaleX = 1.0, scaleY = 1.0 }, -- 2.png
    { x = 105, y = 127.5, scaleX = 1.0, scaleY = 1.0 }, -- 3.png
    { x = 200, y = 190.0, scaleX = 1.0, scaleY = 1.0 }, -- 4.png
    { x = 285, y = 190.0, scaleX = 1.0, scaleY = 1.0 }, -- 5.png
    { x = 370, y = 190.0, scaleX = 1.0, scaleY = 1.0 }, -- 6.png
    { x = 465, y = 237.0, scaleX = 1.0, scaleY = 1.0 }, -- 7.png
    { x = 465, y = 143.0, scaleX = 1.0, scaleY = 1.0 }, -- 8.png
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
